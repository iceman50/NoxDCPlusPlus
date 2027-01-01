# Copyright (C) 2026 iceman50
"""Fetches what the build of NoxDC++ for Windows needs into one folder: the compiler, Ninja, the sources of Qt and of
OpenSSL, and, for the checks, Qt as it comes ready made. Every file is checked against the SHA-256 written here before it is
unpacked, so a changed file on a mirror stops the script.

    python scripts/get-toolchain.py FOLDER [--checks]

FOLDER is made when it does not exist. What is there already stays, and what this script put there in an earlier version is replaced.
--checks adds the Clang toolchain with its Qt, for the builds with AddressSanitizer (GCC has none for Windows). Nothing is installed
into the system, and removing FOLDER removes all of it. scripts/build-libraries.py makes the libraries from the sources then.

The menu of build.py runs both."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import ssl
import stat
import subprocess
import sys
import urllib.request

QT = "https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/"
QT_BUILD = "6.12.1-0-202611180427"

# name: (address, SHA-256, folder it is unpacked into, what is there afterwards, only for the checks)
FILES = {
    # The variant with the threads of Windows. The one that Qt offers has threads of its own (winpthreads):
    # when a std::thread ends there, the memory of its thread_local objects is freed before their destructors run.
    "MinGW-w64 GCC 15.2.0": (
        "https://github.com/niXman/mingw-builds-binaries/releases/download/15.2.0-rt_v13-rev1/x86_64-15.2.0-release-win32-seh-msvcrt-rt_v13-rev1.7z",
        "70b153eb861bfacfee07d2901c9c2382ffdfa0bd2a027a8c00d78db40fae4d7f", "mingw", "bin/g++.exe", False),
    "Ninja 1.12.1": (
        QT + "tools_ninja/qt.tools.ninja/1.12.1-202502251256ninja_win64.7z",
        "f85026ed07850918109f80d82039f1ae3af8e74d26d806bbeb6501c994102a04", "ninja", "ninja.exe", False),
    "Qt 6.12.1 (source)": (
        "https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qtbase-everywhere-src-6.12.1.tar.xz",
        "cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53", "src/qtbase", "configure.bat", False),
    "Qt 6.12.1 translations": (
        QT + "qt6_6121/qt6_6121_mingw/qt.qt6.6121.win64_mingw/" + QT_BUILD
        + "qttranslations-Windows-Windows_11_24H2-Mingw-Windows-Windows_11_24H2-X86_64.7z",
        "e3cf771153cd020c6f4289b5109fe9ae340e23fc80b4117465471eddbf345f1c", "qt-translations", "qtbase_de.qm", False),
    "OpenSSL 4.1.1 (source)": (
        "https://github.com/openssl/openssl/releases/download/openssl-4.1.1/openssl-4.1.1.tar.gz",
        "cb6a1080edd2f71fd0cf785d57df479fe67998aa166151f407cb50e50db8fc62", "src/openssl", "Configure", False),
    "LLVM-MinGW 22.1.7": (
        QT + "tools_llvm_mingw2217/qt.tools.win64_llvm_mingw2217/22.1.7-202608200704llvm_mingw2217.7z",
        "4a38f6ec4c491f6763bc058d41a0a72bcbb3c1f86c88d78e5a46b43f6fa880a0", "llvm-mingw", "bin/clang++.exe", True),
    "Qt 6.12.1 for LLVM-MinGW": (
        QT + "qt6_6121/qt6_6121_llvm_mingw/qt.qt6.6121.win64_llvm_mingw/" + QT_BUILD
        + "qtbase-Windows-Windows_11_24H2-Clang-Windows-Windows_11_24H2-X86_64.7z",
        "8739227d324c4df3d8c3dcbe9c12fd22123ff16979e0e375050c7c2a4402482a", "qt-llvm-mingw", "bin/Qt6Core.dll", True),
}

# Each folder says in this file what was put there, so that a new version of this script knows what to replace.
MADE_OF = ".noxdcpp"


def made_of(folder):
    """What this script or build-libraries.py put into a folder, "" when nothing says so."""
    note = folder / MADE_OF
    return note.read_text(encoding="utf-8").strip() if note.is_file() else ""


def download(address, digest, target):
    """Gets a file, and gives it its name only when the hash is right."""
    part = target.with_name(target.name + ".part")
    seen = hashlib.sha256()
    request = urllib.request.Request(address, headers={"User-Agent": "Mozilla/5.0"})
    with urllib.request.urlopen(request, timeout=60, context=ssl.create_default_context()) as source, open(part, "wb") as file:
        while block := source.read(1 << 20):
            seen.update(block)
            file.write(block)
    if seen.hexdigest() != digest:
        part.unlink()
        sys.exit("%s has the SHA-256 %s instead of %s: not used" % (address, seen.hexdigest(), digest))
    part.replace(target)


def remove(folder):
    """Removes a folder that this script made, with the read-only files in it."""
    def again(function, path, _):
        os.chmod(path, stat.S_IWRITE)
        function(path)

    shutil.rmtree(folder, onerror=again)


def unpack(archive, folder):
    """Unpacks an archive into an empty folder with the tar of Windows, which reads .7z too."""
    tar = Path(os.environ["SystemRoot"]) / "System32" / "tar.exe"
    folder.mkdir(parents=True)
    subprocess.run([str(tar), "-xf", str(archive), "-C", str(folder)], check=True)


def lift(folder, marker):
    """Moves what is in the folders an archive starts with (6.12.1/mingw_64/) up to where it is looked for."""
    if (folder / marker).exists():
        return
    found = sorted((path for path in folder.rglob(Path(marker).name) if path.as_posix().endswith("/" + marker)),
                   key=lambda path: len(path.parts))
    if not found:
        sys.exit("%s is not in what was unpacked into %s" % (marker, folder))
    inner = found[0]
    for _ in Path(marker).parts:
        inner = inner.parent
    moved = folder.with_name(folder.name + ".inner")
    inner.rename(moved)
    remove(folder)
    moved.rename(folder)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--checks", action="store_true", help="also what the builds with the sanitizers need")
    options = parser.parse_args()
    root = options.folder.resolve()
    root.mkdir(parents=True, exist_ok=True)
    for name, (address, digest, folder, marker, checks) in FILES.items():
        if checks and not options.checks:
            continue
        target = root / folder
        there = made_of(target)
        if there == name and (target / marker).exists():
            print("%-26s is there" % name, flush=True)
            continue
        if target.exists() and not there:
            sys.exit("%s is there, and does not say what it is (%s): look at it, and remove it to have it made again" % (target, MADE_OF))
        archive = root / address.rsplit("/", 1)[1]
        print("%-26s ..." % name, flush=True)
        download(address, digest, archive)
        if target.exists():
            print("  in place of %s" % there, flush=True)
            remove(target)
        unpack(archive, target)
        lift(target, marker)
        (target / MADE_OF).write_text(name + "\n", encoding="utf-8")
        archive.unlink()
    print("done:", root)


if __name__ == "__main__":
    main()
