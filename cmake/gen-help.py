# Copyright (C) 2026 iceman50
"""Makes the help of the fields in the settings.

Every tag of the help pages (help/*.html) that has a cshelp="IDH_..." attribute is one help text: this makes a C++ table of
them, as Qt rich text (<b>, <i>, <u>, <br/>). A text of a later folder takes the place of the one an earlier folder has under
the same id: help/linux has the ones that are not the same on Linux.

    gen-help.py OUTPUT.cpp HELP_FOLDER...
"""

import html
import re
import sys
from html.parser import HTMLParser
from pathlib import Path

SPACES = re.compile(r"\s+")


class Collector(HTMLParser):
    """The content of a tag with cshelp is its text."""

    def __init__(self, found):
        super().__init__()
        self.found = found
        self.text = ""
        self.tag = ""
        self.depth = 0
        self.id = ""

    def handle_starttag(self, tag, attrs):
        if self.depth > 0:
            if tag == "a":
                self.text += "&quot;"
            elif tag in ("b", "i", "u"):
                self.text += "<" + tag + ">"
            elif tag in ("br", "p", "div"):
                self.text += "<br/>"
            if tag == self.tag:
                self.depth += 1
            return
        for name, value in attrs:
            if name == "cshelp":
                self.id = value
                self.tag = tag
                self.depth = 1
                self.text = ""

    def handle_data(self, data):
        if self.depth > 0:
            self.text += html.escape(data, quote=False)

    def handle_endtag(self, tag):
        if self.depth == 0:
            return
        if tag == "a":
            self.text += "&quot;"
        elif tag in ("b", "i", "u"):
            self.text += "</" + tag + ">"
        elif tag in ("br", "p", "div"):
            self.text += "<br/>"
        if tag == self.tag:
            self.depth -= 1
            if self.depth == 0:
                self.found[self.id] = tidy(SPACES.sub(" ", self.text).strip())
                self.text = ""
                self.tag = ""


def tidy(text):
    """One line break between lines, none at the ends."""
    text = re.sub(r"\s*<br ?/?>\s*", "<br/>", text)
    text = re.sub(r"(<br/>)+", "<br/>", text)
    text = re.sub(r"^(<br/>)+|(<br/>)+$", "", text)
    return text


def main():
    output = Path(sys.argv[1])
    found = {}
    for folder in sys.argv[2:]:
        for path in sorted(Path(folder).glob("*.html")):
            parser = Collector(found)
            parser.feed(path.read_text(encoding="utf-8"))
            parser.close()

    lines = [
        "// Made by cmake/gen-help.py from help/*.html: do not edit.",
        "",
        '#include "HelpTexts.h"',
        "",
        "namespace nox {",
        "",
        "const HelpText helpTexts[] = {",
    ]
    for key in sorted(found):
        # a raw string, so the text needs no escapes of its own
        lines.append('\t{"%s", R"HELP(%s)HELP"},' % (key, found[key]))
    lines += ["};", "", "const int helpTextCount = %d;" % len(found), "", "}", ""]
    text = "\n".join(lines)
    # write only when it changed, so a build doesn't redo what depends on it for nothing
    if not output.exists() or output.read_text(encoding="utf-8") != text:
        output.write_text(text, encoding="utf-8", newline="\n")


main()
