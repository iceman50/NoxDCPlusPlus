# Copyright (C) 2026 iceman50
"""Makes the help pages of noxdcpp: the pages of help/*.html with their includes done, the style sheets and the
images they use, as C++ data, and the table that says which page goes with which id (help/topics.txt). The change log and
the page on compiling are made from CHANGELOG.md and Compile.txt, which are in the folder above the help.

    gen-help-pages.py OUTPUT.cpp HELP_FOLDER RES_FOLDER
"""

import html
import re
import sys
from pathlib import Path

INCLUDE = re.compile(r'<!--#include\s+virtual="([^"]+)"\s*-->')
EXTERNAL = re.compile(r'(<a\b[^>]*\bclass="external"[^>]*>.*?</a>)', re.DOTALL)
ACRONYM = re.compile(r'<acronym\s+title="([^"]*)">(.*?)</acronym>', re.DOTALL)
LINK = re.compile(r'<a\b[^>]*\bhref="([^":]*)"')
ANCHOR = re.compile(r'\b(?:id|name)="([^"]+)"')
SOURCE = re.compile(r'(?:src|href)="([^"#:]+\.(?:png|gif|jpg|ico))"', re.IGNORECASE)


def process(folder, text, depth=0):
    """The text of a page with the files it includes put in."""
    if depth > 8:
        return text

    def include(match):
        path = folder / match.group(1)
        return process(folder, path.read_text(encoding="utf-8"), depth + 1) if path.is_file() else ""

    return INCLUDE.sub(include, text)


def for_the_window(text):
    """What the help window cannot do with a style sheet: the mark after a link to the web, and the full name of a short one, which
    is shown when the mouse is over it."""
    text = EXTERNAL.sub(r'\1&nbsp;<img src="external.png" alt=""/>', text)
    return ACRONYM.sub(r'<span title="\1">\2</span>', text)


def marked(text):
    """The marks of Markdown that a line of the change log can have, as HTML."""
    text = html.escape(text, False)
    text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<b>\1</b>", text)
    return re.sub(r"\[([^\]]+)\]\((https?://[^\s)]+)\)", r'<a href="\2" target="_blank" class="external">\1</a>', text)


def change_log(folder):
    """The page of the change log. CHANGELOG.md has headings, lists of one level and paragraphs, which go on in the lines below."""
    blocks = []
    for line in (folder.parent / "CHANGELOG.md").read_text(encoding="utf-8").splitlines():
        heading = re.match(r"(#{1,3}) (.+)", line)
        if heading:
            blocks.append(["h%d" % len(heading[1]), heading[2]])
        elif line.startswith("- "):
            blocks.append(["li", line[2:]])
        elif not line.strip():
            blocks.append(["", ""])
        elif blocks and blocks[-1][0] in ("li", "p"):
            blocks[-1][1] += " " + line.strip()
        else:
            blocks.append(["p", line.strip()])
    blocks = [block for block in blocks if block[0]]
    if not blocks or blocks[0][0] != "h1":
        sys.exit("CHANGELOG.md has no title")
    head, foot = (folder / "template.html").read_text(encoding="utf-8").split("<!-- contents -->", 1)
    page = [head]
    for before, (tag, text), after in zip([["", ""], *blocks], blocks, [*blocks[1:], ["", ""]]):
        if tag == "li" and before[0] != "li":
            page.append("<ul>\n")
        page.append("<%s>%s</%s>\n" % (tag, marked(text), tag))
        if tag == "li" and after[0] != "li":
            page.append("</ul>\n")
    return "".join(page) + foot


def compiling(folder):
    """The page on compiling: the text as it is, with links."""
    lines = (folder.parent / "Compile.txt").read_text(encoding="utf-8").splitlines()
    title = "Compiling NoxDC++"
    if lines and lines[0].startswith("= "):
        title = lines.pop(0)[2:]
    text = html.escape("\n".join(lines).strip("\n").expandtabs(4), False)
    text = re.sub(r"(?:&lt;)?(https?://[^\s\[\]<>&]+)(?:\[([^\]\n]*)\]|&gt;)?",
                  lambda m: '<a href="%s" target="_blank" class="external">%s</a>' % (m.group(1), m.group(2) or m.group(1)), text)
    head, foot = (folder / "template.html").read_text(encoding="utf-8").split("<!-- contents -->", 1)
    return head + "<h1>%s</h1>\n<pre>%s</pre>\n" % (html.escape(title, False), text) + foot


def c_string(data):
    """Bytes as the text of a C++ string literal."""
    out = []
    for byte in data:
        if 32 <= byte < 127 and byte not in (34, 92, 63):  # not " \ ?
            out.append(chr(byte))
        else:
            out.append("\\%03o" % byte)
    return '"' + "".join(out) + '"'


def main():
    output = Path(sys.argv[1])
    folder = Path(sys.argv[2])
    res = Path(sys.argv[3])

    pages = {path.name: path.read_text(encoding="utf-8") for path in sorted(folder.glob("*.html")) if path.name != "template.html"}
    pages["changelog.html"] = change_log(folder)
    pages["compile.html"] = compiling(folder)

    pages = {name: for_the_window(process(folder, page)) for name, page in pages.items()}
    anchors = {name: set(ANCHOR.findall(page)) for name, page in pages.items()}
    for name, page in pages.items():
        for link in LINK.findall(page):
            target, _, anchor = link.partition("#")
            if (target or name) not in pages or (anchor and anchor not in anchors[target or name]):
                sys.exit("%s has a link to %s, which is not there" % (name, link))

    files = {}
    images = set()
    for name, text in pages.items():
        files[name] = text.encode("utf-8")
        images.update(SOURCE.findall(text))
    for path in sorted(folder.glob("*.css")):
        files[path.name] = path.read_bytes()
    for name in sorted(images):
        for where in (folder, res):
            if (where / name).is_file():
                files[name] = (where / name).read_bytes()
                break
    for name in ("external.png",):
        if (folder / name).is_file():
            files[name] = (folder / name).read_bytes()

    topics = []
    for line in (folder / "topics.txt").read_text(encoding="utf-8").splitlines():
        if "=" in line and not line.startswith("#"):
            key, value = (part.strip() for part in line.split("=", 1))
            if value not in files:
                sys.exit("topics.txt: %s names %s, which is not there" % (key, value))
            topics.append((key, value))

    lines = [
        "// Made by cmake/gen-help-pages.py from help/: do not edit.",
        "",
        '#include "HelpPages.h"',
        "",
        "namespace nox {",
        "",
        "const HelpFile helpFiles[] = {",
    ]
    for name in sorted(files):
        data = files[name]
        # a string literal per file; the pieces are put together by the compiler
        pieces = [c_string(data[i:i + 4096]) for i in range(0, len(data), 4096)] or ['""']
        lines.append('\t{"%s", %d,' % (name, len(data)))
        lines += ["\t\t" + piece for piece in pieces]
        lines.append("\t},")
    lines += ["};", "", "const int helpFileCount = %d;" % len(files), "", "const HelpTopic helpTopics[] = {"]
    for key, value in topics:
        lines.append('\t{"%s", "%s"},' % (key, value))
    lines += ["};", "", "const int helpTopicCount = %d;" % len(topics), "", "}", ""]
    text = "\n".join(lines)
    if not output.exists() or output.read_text(encoding="utf-8") != text:
        output.write_text(text, encoding="utf-8", newline="\n")


main()
