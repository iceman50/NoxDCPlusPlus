# Copyright (C) 2026 iceman50
"""Makes the translations of the programs from ui/po (the windows, with the translations of the older interface for Windows,
which had most of these texts; the domain has its name from there) and dcpp/po (the messages of the core), as catalogs of gettext (.mo):

    gen-catalogs.py OUTPUT_FOLDER ROOT_FOLDER

OUTPUT_FOLDER gets <language>/LC_MESSAGES/<domain>.mo. A translation that is marked as fuzzy is left out, as msgfmt does it, and
so is one that does not have the places for values (%1%) of its text."""
import re
import shutil
import struct
import sys
from pathlib import Path

LINE = re.compile(r'(msgctxt|msgid_plural|msgid|msgstr(?:\[(\d+)\])?)\s+"(.*)"$')
ESCAPE = re.compile(r'\\([0-7]{1,3}|.)')
PLACE = re.compile(r'%\d+%')
ESCAPES = {"n": "\n", "t": "\t", "r": "\r", "a": "\a", "b": "\b", "f": "\f", "v": "\v"}


def plain(text):
    """What a text between quotation marks stands for."""
    return ESCAPE.sub(lambda found: ESCAPES.get(found[1]) or (chr(int(found[1], 8)) if found[1].isdigit() else found[1]), text)


def entries(path):
    """The entries of a .po file, as (fuzzy, {keyword: text})."""
    entry, keyword, fuzzy, next_fuzzy = {}, None, False, False
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if line.startswith("#"):
            next_fuzzy = next_fuzzy or (line.startswith("#,") and "fuzzy" in line)
            continue
        found = LINE.match(line)
        if found:
            keyword = found[1]
            if keyword in ("msgctxt", "msgid") and any(each.startswith("msgstr") for each in entry):
                yield fuzzy, entry
                entry = {}
            if keyword == "msgid":
                fuzzy, next_fuzzy = next_fuzzy, False
            entry[keyword] = plain(found[3])
        elif line.startswith('"') and line.endswith('"') and keyword:
            entry[keyword] += plain(line[1:-1])
        elif line:
            raise ValueError("%s: not understood: %s" % (path, line))
    if entry:
        yield fuzzy, entry


def catalog(path):
    """The texts of a .po file with their translations, and how many were left out for their places."""
    texts, wrong = {}, 0
    for fuzzy, entry in entries(path):
        source = entry.get("msgid", "")
        forms = [entry[each] for each in sorted((each for each in entry if each.startswith("msgstr")), key=lambda each: int(LINE.match(each + ' ""')[2] or 0))]
        if not source:
            if "charset=utf-8" not in forms[0].lower():
                raise ValueError("%s is not in UTF-8" % path)
            texts[""] = forms[0]
            continue
        if fuzzy or not all(forms):
            continue
        # (The form for one thing may do without the number.)
        whole = entry.get("msgid_plural", source)
        if set(PLACE.findall(forms[-1])) != set(PLACE.findall(whole)):
            wrong += 1
            continue
        key = source + ("\0" + entry["msgid_plural"] if "msgid_plural" in entry else "")
        texts[entry["msgctxt"] + "\4" + key if "msgctxt" in entry else key] = "\0".join(forms)
    return texts, wrong


def write(path, texts):
    """The format is in the manual of gettext (The Format of GNU MO Files)."""
    pairs = sorted((key.encode("utf-8"), value.encode("utf-8")) for key, value in texts.items())
    start = 28 + 16 * len(pairs)
    tables, strings = [b"", b""], b""
    for column in (0, 1):
        for pair in pairs:
            tables[column] += struct.pack("<II", len(pair[column]), start + len(strings))
            strings += pair[column] + b"\0"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(struct.pack("<7I", 0x950412DE, 0, len(pairs), 28, 28 + 8 * len(pairs), 0, 0) + tables[0] + tables[1] + strings)


def main():
    output, root = Path(sys.argv[1]), Path(sys.argv[2])
    shutil.rmtree(output, ignore_errors=True)
    for folder, domain in ((root / "ui" / "po", "dcpp-win32"), (root / "dcpp" / "po", "libdcpp")):
        left_out = 0
        for path in sorted(folder.glob("*.po")):
            texts, wrong = catalog(path)
            left_out += wrong
            write(output / path.stem / "LC_MESSAGES" / (domain + ".mo"), texts)
        print("%s: %d languages, %d translations left out" % (domain, len(list(output.glob("*/LC_MESSAGES/%s.mo" % domain))), left_out))


if __name__ == "__main__":
    main()
