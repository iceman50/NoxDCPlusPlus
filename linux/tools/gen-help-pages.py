# Copyright (C) 2026 iceman50
"""Makes the help pages of nox-qt: the pages of help/*.html with their includes done, the style sheets and the
images they use, as C++ data, and the table that says which page goes with which id (help/NoxDCPlusPlus.hhp, [ALIAS]).

    gen-help-pages.py OUTPUT.cpp HELP_FOLDER RES_FOLDER
"""

import re
import sys
from pathlib import Path

INCLUDE = re.compile(r'<!--#include\s+virtual="([^"]+)"\s*-->')
SOURCE = re.compile(r'(?:src|href)="([^"#:]+\.(?:png|gif|jpg|ico))"', re.IGNORECASE)


def process(folder, name, depth=0):
    """The text of a page with the files it includes put in."""
    text = (folder / name).read_text(encoding="utf-8")
    if depth > 8:
        return text

    def include(match):
        path = folder / match.group(1)
        return process(folder, match.group(1), depth + 1) if path.is_file() else ""

    return INCLUDE.sub(include, text)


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

    files = {}
    images = set()
    for path in sorted(folder.glob("*.html")):
        text = process(folder, path.name)
        files[path.name] = text.encode("utf-8")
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
