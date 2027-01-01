#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
#
# Makes ui/EmojiList.cpp, the emoji that the button beside the message box offers, with the names and the words they are found by.
# It is only needed when Unicode has a new version. Put these files in a folder, and give the folder to the script:
#
#   emoji-test.txt              https://www.unicode.org/Public/emoji/latest/emoji-test.txt
#   annotations-en.xml          common/annotations/en.xml of a release of https://github.com/unicode-org/cldr
#   annotationsDerived-en.xml   common/annotationsDerived/en.xml of the same release
#
# The license of this data is in License.txt (Unicode).

import argparse
import re
import sys
import unicodedata
import xml.etree.ElementTree as ElementTree
from pathlib import Path

# The groups of emoji-test.txt, in the order of the buttons of the picker (EmojiGroup in ui/EmojiList.h).
GROUPS = {
    "Smileys & Emotion": "Smileys",
    "People & Body": "People",
    "Animals & Nature": "Nature",
    "Food & Drink": "Food",
    "Travel & Places": "Travel",
    "Activities": "Activities",
    "Objects": "Objects",
    "Symbols": "Symbols",
    "Flags": "Flags",
}
SKIN_TONES = range(0x1F3FB, 0x1F400)


def literal(text):
    """A string of C++ in ASCII: what can't be seen in an editor (the joiners) can't be missed or lost that way."""
    out = []
    for character in text:
        code = ord(character)
        if character in '"\\':
            out.append("\\" + character)
        elif 0x20 <= code < 0x7F:
            out.append(character)
        elif code < 0x20 or code == 0x7F:
            sys.exit("A control character in %r" % text)
        else:
            out.append("\\u%04X" % code if code <= 0xFFFF else "\\U%08X" % code)
    return '"' + "".join(out) + '"'


def plain(text):
    """Without accents, for who types none: pinata finds the piñata."""
    text = text.replace("\u2019", "'").replace("\u2018", "'").replace("\u201c", '"').replace("\u201d", '"')
    return "".join(c for c in unicodedata.normalize("NFD", text) if not unicodedata.combining(c)).lower()


def words_of(text):
    return [word for word in re.split(r"[\s:,()|\"\u201c\u201d]+", text) if word]


def read_names(folder):
    names, words = {}, {}
    for file in ("annotations-en.xml", "annotationsDerived-en.xml"):
        for entry in ElementTree.parse(folder / file).getroot().iter("annotation"):
            if entry.get("type") == "tts":
                names.setdefault(entry.get("cp"), entry.text.strip())
            else:
                words.setdefault(entry.get("cp"), entry.text)
    return names, words


def main():
    parser = argparse.ArgumentParser(description="Makes ui/EmojiList.cpp from the files of Unicode.")
    parser.add_argument("folder", type=Path, help="the folder with the three files")
    parser.add_argument("--out", type=Path, default=Path(__file__).resolve().parent.parent / "ui" / "EmojiList.cpp")
    options = parser.parse_args()

    names, words = read_names(options.folder)
    version, group, entries, unnamed = "", "", [], []
    for line in (options.folder / "emoji-test.txt").read_text(encoding="utf-8").splitlines():
        if line.startswith("# Version:"):
            version = line.split(":")[1].strip()
        elif line.startswith("# group:"):
            group = line.split(":", 1)[1].strip()
        if not line or line.startswith("#"):
            continue
        codes, status = (part.strip() for part in line.split("#")[0].split(";"))
        codes = [int(code, 16) for code in codes.split()]
        if status != "fully-qualified" or any(code in SKIN_TONES for code in codes):
            continue
        text = "".join(map(chr, codes))
        key = text.replace("\uFE0F", "")
        name = names.get(key)
        if not name:
            # (The data of the languages may be a little older.) "# X E15.0 name"
            name = re.sub(r"^\s*\S+\s+E[\d.]+\s+", "", line.split("#", 1)[1])
            unnamed.append(name)
        shown = name.replace("\u2019", "'")
        known = words_of(plain(shown))
        # The name with its accents is searched too, so only what it does not have has to be added.
        more = [word for word in known if word not in words_of(shown.lower())]
        for word in words_of(plain(words.get(key, ""))):
            if word not in known and word not in more:
                more.append(word)
        entries.append((GROUPS[group], text, shown, " ".join(more)))

    if not version or len(entries) < 1800 or {entry[0] for entry in entries} != set(GROUPS.values()):
        sys.exit("These are not the files of Unicode")
    order = list(GROUPS.values())
    entries.sort(key=lambda entry: order.index(entry[0]))
    lines = [
        "/*",
        " * Copyright (C) 2026 iceman50",
        " *",
        " * This program is free software; you can redistribute it and/or modify",
        " * it under the terms of the GNU General Public License as published by",
        " * the Free Software Foundation, either version 3 of the License, or",
        " * (at your option) any later version.",
        " */",
        "",
        "// Made by scripts/make-emoji-list.py: not to be changed by hand. The emoji (version %s), their names and the words are data of" % version,
        "// Unicode, Inc.; its license is in License.txt.",
        "",
        '#include "EmojiList.h"',
        "",
        "namespace nox {",
        "",
        "namespace {",
        "",
        "using enum EmojiGroup;",
        "",
        "constexpr Emoji all[] = {",
    ]
    lines += ["\t{ %s, %s, %s, %s }," % (entry[0], *map(literal, entry[1:])) for entry in entries]
    lines += ["};", "", "} // namespace", "", "std::span<const Emoji> emojiList() {", "\treturn all;", "}", "", "} // namespace nox", ""]
    options.out.write_text("\n".join(lines), encoding="ascii", newline="\n")
    print("%d emoji of version %s in %s" % (len(entries), version, options.out))
    if unnamed:
        print("Without a name in the annotations: " + ", ".join(unnamed))


main()
