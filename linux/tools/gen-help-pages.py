# Copyright (C) 2026 iceman50
"""Makes the help pages of nox-qt: the pages of help/*.html with their includes done, the style sheets and the
images they use, as C++ data, and the table that says which page goes with which id (help/NoxDCPlusPlus.hhp, [ALIAS]).
The change log and the page on compiling are made from changelog.txt and Compile.txt, which are in the folder above the
help: the ones that help/SConscript leaves in the folder of the help may be old, and are not there in a new checkout.

    gen-help-pages.py OUTPUT.cpp HELP_FOLDER RES_FOLDER
"""

import html
import re
import sys
import tempfile
from pathlib import Path

INCLUDE = re.compile(r'<!--#include\s+virtual="([^"]+)"\s*-->')
SOURCE = re.compile(r'(?:src|href)="([^"#:]+\.(?:png|gif|jpg|ico))"', re.IGNORECASE)


def process(folder, text, depth=0):
    """The text of a page with the files it includes put in."""
    if depth > 8:
        return text

    def include(match):
        path = folder / match.group(1)
        return process(folder, path.read_text(encoding="utf-8"), depth + 1) if path.is_file() else ""

    return INCLUDE.sub(include, text)


def change_log(folder):
    """The page of the change log, as the help of the Windows program has it."""
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(folder))
    from gen_changelog import gen_changelog
    with tempfile.TemporaryDirectory() as made:
        page = Path(made) / "changelog.html"
        gen_changelog([page], [folder.parent / "changelog.txt", folder / "template.html"], None)
        return page.read_text(encoding="utf-8")


def compiling(folder):
    """The page on compiling: the text as it is, with links. (The Windows help makes it with asciidoc, which may not be there.)"""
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

    pages = {path.name: path.read_text(encoding="utf-8") for path in sorted(folder.glob("*.html"))}
    pages["changelog.html"] = change_log(folder)
    pages["compile.html"] = compiling(folder)

    files = {}
    images = set()
    for name, page in pages.items():
        text = process(folder, page)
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
    in_alias = False
    for line in (folder / "NoxDCPlusPlus.hhp").read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if line.startswith("["):
            in_alias = line == "[ALIAS]"
        elif in_alias and "=" in line:
            key, value = line.split("=", 1)
            topics.append((key.strip(), value.strip()))

    lines = [
        "// Made by linux/tools/gen-help-pages.py from help/: do not edit.",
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
