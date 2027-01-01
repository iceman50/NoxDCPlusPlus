#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Writes BUILD-INFO.txt and SHA256SUMS of a folder with packages, for the scripts that make them: the part on one package,
whose text comes from the standard input, is added or replaced, and the parts on the other packages there are kept."""
import argparse
import hashlib
import sys
from pathlib import Path

HEAD = """NoxDC++ {version} - Linux packages (x86_64), {state}
Source commit: {commit}

Start NoxDC++ from the menu of the desktop, or run noxdcpp. The settings and everything NoxDC++ keeps are in ~/.noxdc++/
(noxdcpp --config DIR uses another folder), and stay there when the package is removed.

Up to version 0.1.1125 the program was called nox-qt. Installing this package over an older one removes that program.

noxdcppd is the same core without windows; its user interface is the web server. Before the first start create
the web account (noxdcppd --add-admin NAME), then: systemctl --user enable --now noxdcppd

The packages have no personal configuration, queues or credentials, and no country database: set up the GeoLite2
license key in the settings if you want the country lookups.
"""
KINDS = ("*.deb", "*.rpm", "*.pkg.tar.*")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    for name in ("version", "commit", "package", "title", "built"):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args()
    info = args.folder / "BUILD-INFO.txt"
    packages = sorted((path for kind in KINDS for path in args.folder.glob(kind)), key=lambda path: path.name)

    # A part starts with a line "--- title: package ---".
    parts = {}
    if info.exists():
        name = None
        for line in info.read_text(encoding="utf-8").splitlines():
            if line.startswith("--- ") and line.endswith(" ---"):
                name = line[4:-4].rsplit(": ", 1)[-1]
                parts[name] = [line]
            elif name:
                parts[name].append(line)
    heading = "--- %s: %s ---" % (args.title, args.package)
    parts[args.package] = [heading, "Built on: " + args.built, *sys.stdin.read().rstrip().splitlines()]

    names = {path.name for path in packages}
    # (What is not committed is a build for testers, as in scripts/package-release.py.)
    state = "tester build" if "uncommitted" in args.commit else "release"
    text = HEAD.format(version=args.version, commit=args.commit, state=state)
    for name in sorted(name for name in parts if name in names):
        text += "\n" + "\n".join(parts[name]).rstrip() + "\n"
    info.write_text(text, encoding="utf-8", newline="\n")
    sums = ["%s  %s" % (hashlib.sha256(path.read_bytes()).hexdigest(), path.name) for path in packages]
    (args.folder / "SHA256SUMS").write_text("\n".join(sums) + "\n", encoding="ascii", newline="\n")


if __name__ == "__main__":
    main()
