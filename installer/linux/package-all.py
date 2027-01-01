#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Makes the Linux packages of NoxDC++ on Windows, all of one version: the one for Debian (.deb), the one for Fedora (.rpm) and
the one for Arch Linux (.pkg.tar.zst), each in the WSL system of its family, and puts them in dist/<version>/.

    python installer/linux/package-all.py                 all three
    python installer/linux/package-all.py deb rpm         some of them
    python installer/linux/package-all.py --list          which WSL system would make which package
    python installer/linux/package-all.py --distro rpm=FedoraLinux-44

A WSL system is known by its /etc/os-release; when there are several of a family the first one is taken, unless --distro names
one. What a system needs for it is installed by installer/linux/install-build-tools.sh, run in that system.
On Linux, run installer/linux/package-deb.sh, package-rpm.sh or package-arch.sh instead: a package is made on what it is for."""
import argparse
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# The families: the script that makes the package, and the names in /etc/os-release that tell the family.
KINDS = {"deb": ("package-deb.sh", ("debian", "ubuntu")), "rpm": ("package-rpm.sh", ("fedora",)), "arch": ("package-arch.sh", ("arch",))}


def wsl(*args, **options):
    return subprocess.run(["wsl.exe", *args], env={**os.environ, "WSL_UTF8": "1"}, **options)


def systems():
    """The WSL systems, as (name, family) in the order WSL lists them."""
    listed = wsl("--list", "--quiet", capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    found = []
    for name in filter(None, (line.strip() for line in listed.splitlines())):
        release = wsl("-d", name, "--", "cat", "/etc/os-release", capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
        ids = " ".join(re.findall(r'^(?:ID|ID_LIKE)="?([^"\n]*)"?$', release, re.MULTILINE)).split()
        family = next((kind for kind, (_, names) in KINDS.items() if any(each in names for each in ids)), None)
        if family:
            found.append((name, family))
    return found


def next_number():
    """Takes the next build number, for all of the packages."""
    with tempfile.TemporaryDirectory() as scratch:
        output = Path(scratch) / "version-build.inc"
        subprocess.run([sys.executable, "-B", str(ROOT / "cmake" / "generate.py"), "build-number", str(ROOT), str(output)], check=True)
        text = output.read_text(encoding="ascii")
    return re.search(r"DCPP_BUILD_NUMBER (\d+)", text)[1], re.search(r'DCPP_VERSION "(.*)"', text)[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("kinds", nargs="*", metavar="deb|rpm|arch", help="the packages to make (all of them when none is named)")
    parser.add_argument("--distro", action="append", default=[], metavar="KIND=NAME", help="the WSL system that makes a package")
    parser.add_argument("--list", action="store_true", help="only tell which system would make which package")
    args = parser.parse_args()
    if os.name != "nt":
        parser.error("this runs on Windows; on Linux run the script of the package: " + ", ".join(script for script, _ in KINDS.values()))
    for kind in args.kinds:
        if kind not in KINDS:
            parser.error("unknown package: " + kind)
    kinds = args.kinds or list(KINDS)

    chosen = {}
    for name, family in systems():
        chosen.setdefault(family, name)
    for each in args.distro:
        kind, _, name = each.partition("=")
        if kind not in KINDS or not name:
            parser.error("--distro takes KIND=NAME, as in rpm=FedoraLinux-44")
        chosen[kind] = name
    if args.list:
        for kind in kinds:
            print("%-5s %s" % (kind, chosen.get(kind, "no WSL system of this family (wsl --list --online shows what can be installed)")))
        return 0
    missing = [kind for kind in kinds if kind not in chosen]
    if missing:
        parser.error("no WSL system for: %s (wsl --list --online shows what can be installed)" % ", ".join(missing))

    number, version = next_number()
    print("NoxDC++ %s: %s" % (version, ", ".join("%s in %s" % (kind, chosen[kind]) for kind in kinds)), flush=True)
    logs = ROOT / "dist" / version
    results = {}
    for kind in kinds:
        # One after the other: each build uses all processors.
        started = time.monotonic()
        log = Path(tempfile.gettempdir()) / ("nox-package-%s.log" % kind)
        with open(log, "wb") as output:
            done = wsl("-d", chosen[kind], "--cd", str(ROOT), "--", "env", "NOX_BUILD_NUMBER=" + number, "bash", "installer/linux/" + KINDS[kind][0],
                       stdout=output, stderr=subprocess.STDOUT)
        lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
        results[kind] = done.returncode == 0
        if results[kind]:
            log.unlink()
            print("%-5s done in %d s: %s" % (kind, time.monotonic() - started, lines[-1].split("/")[-1]), flush=True)
        else:
            errors = [line for line in lines if re.search(r"error:|FAILED|^package-|CMake Error|not found", line)]
            print("%-5s failed (%s):\n    %s" % (kind, log, "\n    ".join((errors or lines)[-15:])), flush=True)
    if any(results.values()):
        print("The packages are in %s" % logs)
    return 0 if all(results.values()) else 1


if __name__ == "__main__":
    sys.exit(main())
