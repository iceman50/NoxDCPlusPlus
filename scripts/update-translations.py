# Copyright (C) 2026 iceman50
"""Brings dcpp/po up to date with the texts in the core: makes libdcpp.pot from the sources and merges it into every language.

    python scripts/update-translations.py [--check]

--check says how many texts are new or gone, and changes nothing. It needs xgettext and msgmerge of gettext on the PATH.

ui/po is not made from sources: its texts are those of the older interface for Windows, which the program looks up its own by
(ui/Language.cpp)."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
OPTIONS = ["--from-code=UTF-8", "--foreign-user", "--package-name=libdcpp", "--copyright-holder=Jacek Sieka",
           "--msgid-bugs-address=https://github.com/iceman50/NoxDCPlusPlus/issues", "--no-wrap", "--keyword=_", "--keyword=F_",
           "--keyword=gettext_noop", "--keyword=N_", "--boost", "-s"]
# The time is all that differs when the texts are the same.
CREATED = re.compile(r'^"POT-Creation-Date: .*$', re.M)


def texts(path):
    """The texts of a .pot file, each one with the lines it goes on in."""
    return set(re.findall(r'^msgid ((?:".*"\n)+)', path.read_text(encoding="utf-8"), re.M))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="only say what would change")
    options = parser.parse_args()
    for tool in ("xgettext", "msgmerge"):
        if not shutil.which(tool):
            sys.exit(tool + " is not on the PATH: install gettext")
    folder = ROOT / "dcpp" / "po"
    template = folder / "libdcpp.pot"
    sources = sorted(path.relative_to(ROOT).as_posix() for path in (ROOT / "dcpp").rglob("*") if path.suffix in (".cpp", ".h"))
    with tempfile.TemporaryDirectory() as work:
        listing, made = Path(work) / "sources.txt", Path(work) / "libdcpp.pot"
        listing.write_text("\n".join(sources) + "\n", encoding="utf-8", newline="\n")
        subprocess.run(["xgettext", *OPTIONS, "--files-from=" + str(listing), "--output=" + str(made)], cwd=ROOT, check=True)
        before, after = texts(template), texts(made)
        print("%d texts, %d of them new; %d are gone" % (len(after), len(after - before), len(before - after)))
        if options.check:
            return
        text = made.read_text(encoding="utf-8")
        if CREATED.sub("", text) == CREATED.sub("", template.read_text(encoding="utf-8")):
            return
        template.write_text(text, encoding="utf-8", newline="\n")
        for path in sorted(folder.glob("*.po")):
            subprocess.run(["msgmerge", "-q", "--update", "--backup=none", str(path), str(template)], check=True)
            path.write_text(path.read_text(encoding="utf-8"), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
