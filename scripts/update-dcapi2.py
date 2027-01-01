#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Brings the copies of DCAPI2 in this tree up to date.

DCAPI2, the plugin API, is a project of its own: https://github.com/iceman50/Plugin-DCAPI2. NoxDC++ offers it to plugins, and has copies of the files
that it needs for that, so that it can be built without the other repository. Change DCAPI2 there and not here, and take the change over with this:

    python scripts/update-dcapi2.py [FOLDER] [--check] [--force]

FOLDER is a working copy of Plugin-DCAPI2 (../Plugin-DCAPI2 when it is left out). A copy that was changed here and not committed is kept unless --force
is given. The result is 0 when all is well, 1 when --check found a difference, and 2 when a file was kept."""

import argparse
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
# Where a file is in Plugin-DCAPI2, and where its copy is here.
FILES = (
    ("include/dcapi2.h", "dcpp/plugins/dcapi2.h"),
    ("include/dcapi2.hpp", "sdk/dcapi2/include/dcapi2.hpp"),
    ("tools/dcext2-pack.py", "sdk/dcapi2/tools/dcext2-pack.py"),
    ("tools/make-plugin-list.py", "sdk/dcapi2/tools/make-plugin-list.py"),
    ("schemas/dcext2.xsd", "schemas/dcext2.xsd"),
)


def git(folder, *words):
    """What git says of a folder; nothing when it can't say."""
    try:
        done = subprocess.run(["git", "-C", str(folder), *words], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    except OSError:
        return ""
    return done.stdout.strip() if done.returncode == 0 else ""


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", nargs="?", type=Path, default=ROOT.parent / "Plugin-DCAPI2", metavar="FOLDER", help="a working copy of Plugin-DCAPI2")
    parser.add_argument("--check", action="store_true", help="change nothing, only say what differs")
    parser.add_argument("--force", action="store_true", help="also replace copies that were changed here and not committed")
    args = parser.parse_args()
    missing = [source for source, _ in FILES if not (args.folder / source).is_file()]
    if missing:
        sys.exit("%s is no working copy of Plugin-DCAPI2: it has no %s" % (args.folder, ", ".join(missing)))

    different, kept = 0, 0
    for source, copy in FILES:
        new, place = (args.folder / source).read_bytes(), ROOT / copy
        if place.is_file() and place.read_bytes() == new:
            state = "same"
        elif args.check:
            state, different = "differs", different + 1
        elif place.is_file() and not args.force and git(ROOT, "status", "--porcelain", "--", copy):
            state, kept = "kept", kept + 1
        else:
            state, different = "updated", different + 1
            place.parent.mkdir(parents=True, exist_ok=True)
            place.write_bytes(new)
        print("%-8s %s" % (state, copy))

    version = re.findall(r"#define\s+DCAPI2_M(?:AJOR|INOR)\s+(\d+)", (args.folder / "include" / "dcapi2.h").read_text(encoding="utf-8"))
    commit = git(args.folder, "rev-parse", "--short", "HEAD")
    changed = git(args.folder, "status", "--porcelain", "--", *[source for source, _ in FILES])
    print("DCAPI2 %s%s%s" % (".".join(version), ", commit " + commit if commit else "", " with changes that are not committed" if changed else ""))
    if kept:
        print("What was kept has changes that are not committed: commit or discard them, or use --force.")
    return 2 if kept else 1 if args.check and different else 0


if __name__ == "__main__":
    sys.exit(main())
