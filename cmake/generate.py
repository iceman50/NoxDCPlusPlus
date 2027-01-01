# Copyright (C) 2026 iceman50
"""Writes what a build has to know of itself into the build folder, never into the sources.

    generate.py revision ROOT OUTPUT                 DCPP_REVISION, the commit
    generate.py build-number ROOT OUTPUT [--reuse]   DCPP_BUILD_NUMBER and DCPP_VERSION

All builds take their numbers from one counter (build-number.txt), the ones for Windows and the ones for Linux. A program takes the next
number; the tests take the one there is (--reuse), so building them does not renumber or relink anything. NOX_BUILD_NUMBER is for one
version in several builds (the packages of installer/linux/package-all.py): whoever runs them has taken the number.
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import time


def find_git():
    """Git, also where it is installed without being on the PATH."""
    found = os.environ.get("GIT") or shutil.which("git")
    if found:
        return found
    # (The last one is that of Windows as a WSL system sees it, for a system without one of its own.)
    for path in (r"C:\Program Files\Git\cmd\git.exe", r"C:\Program Files (x86)\Git\cmd\git.exe", "/mnt/c/Program Files/Git/cmd/git.exe"):
        if os.path.exists(path):
            return path
    return "git"


def revision(root):
    """The commit as "[short hash]", or "[unknown]" when Git does not say."""
    try:
        commit = subprocess.run([find_git(), "rev-parse", "--short", "HEAD"], cwd=root, check=True, capture_output=True, text=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        commit = ""
    return "[%s]" % commit if commit else "[unknown]"


def replace_file(source, target):
    """Puts a file in the place of another. On Windows that is refused while a third program (a virus scanner, an
    editor) reads the old one, which it does for a moment only."""
    for wait in (0.05, 0.1, 0.2, 0.4, 0.8, 1.6):
        try:
            source.replace(target)
            return
        except PermissionError:
            time.sleep(wait)
    source.replace(target)


def next_build_number(counter):
    # Several builds can run at the same time: the counter is replaced in one step while its lock is held.
    with counter.with_suffix(".lock").open("a+b") as lock:
        if os.name == "nt":
            import msvcrt

            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
        else:
            import fcntl

            fcntl.flock(lock.fileno(), fcntl.LOCK_EX)
        try:
            number = current_build_number(counter) + 1
            temporary = counter.with_suffix(".tmp")
            temporary.write_bytes(b"%d\n" % number)
            replace_file(temporary, counter)
            return number
        finally:
            if os.name == "nt":
                lock.seek(0)
                msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)
            else:
                fcntl.flock(lock.fileno(), fcntl.LOCK_UN)


def current_build_number(counter):
    number = int(counter.read_text(encoding="ascii").strip()) if counter.exists() else 0
    if number < 0:
        raise ValueError("%s must not be negative" % counter)
    return number


def version(root, number):
    """x.y.z: x and y from version-number.h, z the build number."""
    text = (root / "dcpp" / "core" / "version-number.h").read_text(encoding="utf-8")
    major, minor = (re.search(r"^#define %s (\d+)\s*$" % name, text, re.M).group(1) for name in ("VERSION_MAJOR", "VERSION_MINOR"))
    return "%s.%s.%d" % (major, minor, number)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("kind", choices=("revision", "build-number"))
    parser.add_argument("root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reuse", action="store_true", help="the number there is, without taking the next one")
    options = parser.parse_args()
    root, output = options.root.resolve(), options.output.resolve()
    if options.kind == "revision":
        text = '#define DCPP_REVISION "%s"\n' % revision(root)
    else:
        counter = root / "build-number.txt"
        given = os.environ.get("NOX_BUILD_NUMBER")
        if options.reuse:
            number = current_build_number(counter)
        else:
            number = int(given) if given else next_build_number(counter)
        text = '#define DCPP_BUILD_NUMBER %d\n#define DCPP_VERSION "%s"\n' % (number, version(root, number))
    output.parent.mkdir(parents=True, exist_ok=True)
    # (A file that is the same stays as it is, so nothing is built again for it.)
    if not output.exists() or output.read_text(encoding="utf-8") != text:
        output.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    main()
