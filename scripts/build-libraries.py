# Copyright (C) 2026 iceman50
"""Builds the two libraries that NoxDC++ for Windows is linked with, from the sources that scripts/get-toolchain.py
fetched into FOLDER, and with its compiler:

    python scripts/build-libraries.py FOLDER [openssl] [qt] [openssl-checks]

  FOLDER/openssl          OpenSSL, static
  FOLDER/qt-static        Qt (qtbase), static and with what the program uses of it
  FOLDER/openssl-checks   OpenSSL for the build with AddressSanitizer, made with the Clang toolchain (get-toolchain.py --checks);
                          Qt comes ready made for that one

The first two without a name after FOLDER. A library that was made from the same sources is left alone. It
needs CMake, Git for Windows (its shell and its Perl) and a Perl for Windows such as Strawberry Perl (for modules that the one
of Git lacks). Everything is written below FOLDER; the build folders (FOLDER/work) are removed when a library is done."""
import argparse
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys

# A library looks for its files in the folder that it was built for, which on the computer of a user can be one that anybody may
# write to. So both are told that this is their place: a folder that does not exist, where only administrators can make one. (Qt
# goes by the qt.conf in the program, and does not get there.)
PLACE = "C:/Windows/System32/noxdcpp"

# No settings file: openssl.cnf can name libraries to load. For the same reason nothing can be loaded by it. Without what the program
# does not use and others could reach: the addresses in certificates (RFC 3779), which are checked in every certificate that a hub or
# a user shows, and TLS over UDP.
OPENSSL_OPTIONS = ["mingw64", "no-shared", "no-module", "no-dso", "no-engine", "no-autoload-config", "no-apps", "no-tests",
                   "no-docs", "no-rfc3779", "no-dtls", "--prefix=" + PLACE, "--openssldir=" + PLACE, "-fstack-protector-strong", "-D_FORTIFY_SOURCE=2"]

# Static, so that the program is one file and Qt loads no plugins from a folder. What is left out is what noxdcpp does not use:
# fewer parts that can have a fault, and no libraries of the graphics driver in the program.
QT_OPTIONS = ["-static", "-static-runtime", "-release", "-opensource", "-confirm-license", "-nomake", "examples", "-nomake", "tests",
              "-no-sbom", "-no-dbus", "-no-opengl", "-no-openssl", "-no-icu", "-no-glib", "-no-feature-vulkan", "-no-feature-zstd",
              "-no-feature-brotli", "-no-feature-sql", "-no-feature-testlib", "-no-feature-concurrent", "-no-feature-xml",
              "-no-feature-printsupport", "-no-feature-tuiotouch", "-no-feature-qmake", "-no-feature-androiddeployqt",
              "-no-feature-harmonydeployqt", "-no-feature-macdeployqt", "-no-feature-wasmdeployqt", "-no-feature-windeployqt",
              "-qt-zlib", "-qt-libpng", "-qt-libjpeg", "-qt-freetype", "-qt-harfbuzz", "-qt-pcre", "-qt-doubleconversion",
              "-stack-protector", "-libstdcpp-assertions", "-trivial-auto-var-init-pattern",
              "-qpa", "windows;offscreen", "-default-qpa", "windows"]
# Just enough for a crash log to name the functions of Qt and their lines.
QT_FLAGS = ["-g1"]


def remove(folder):
    """Removes a folder that this script made, with the read-only files in it (OpenSSL makes some)."""
    def again(function, path, _):
        os.chmod(path, stat.S_IWRITE)
        function(path)

    shutil.rmtree(folder, onerror=again)


def run(command, folder, environment, log):
    """Runs a program, with what it says in a file; the end of that is shown when it fails."""
    print("  " + " ".join(str(part) for part in command)[:150], flush=True)
    with open(log, "ab") as output:
        code = subprocess.run([str(part) for part in command], cwd=folder, env=environment, stdin=subprocess.DEVNULL,
                              stdout=output, stderr=subprocess.STDOUT).returncode
    if code != 0:
        print(log.read_bytes().decode(errors="replace")[-6000:])
        sys.exit("It ended with %d; the whole output is in %s" % (code, log))


def git_tools():
    git = shutil.which("git")
    # (git.exe is in cmd, in bin or in mingw64/bin of its folder.)
    for parent in Path(git).resolve().parents if git else ():
        folder = parent / "usr" / "bin"
        if (folder / "perl.exe").exists() and (folder / "sh.exe").exists():
            return folder
    sys.exit("Git for Windows is needed: its sh.exe and perl.exe")


def windows_perl_library():
    """The folder of the modules of a Perl for Windows."""
    for folder in os.environ["PATH"].split(os.pathsep):
        library = Path(folder).parent / "lib"
        if (Path(folder) / "perl.exe").exists() and (library / "ExtUtils" / "MakeMaker.pm").exists():
            return library
    sys.exit("A Perl for Windows (such as Strawberry Perl) is needed on the PATH")


def system_path():
    root = Path(os.environ["SystemRoot"])
    return [root / "System32", root, root / "System32" / "Wbem"]


def environment(*folders, **values):
    """The environment without the other compilers and libraries of the computer."""
    kept = {name: value for name, value in os.environ.items()
            if name.upper() in ("SYSTEMROOT", "SYSTEMDRIVE", "WINDIR", "COMSPEC", "TEMP", "TMP", "USERPROFILE", "PATHEXT", "NUMBER_OF_PROCESSORS",
                                "PROCESSOR_ARCHITECTURE", "PROGRAMFILES", "PROGRAMDATA", "APPDATA", "LOCALAPPDATA")}
    kept["PATH"] = os.pathsep.join(str(folder) for folder in [*folders, *system_path()])
    kept.update({name: str(value) for name, value in values.items()})
    return kept


def build_openssl(root, target, work, jobs, compiler="mingw", flags=()):
    tools = git_tools()
    # The pure Perl modules that Configure uses and that the Perl of Git comes without.
    modules = work / "perl"
    source = windows_perl_library()
    for name in ("ExtUtils", "Locale", "Params", "Module", "IPC", "Pod"):
        shutil.copytree(source / name, modules / name)
    folder = work / "openssl"
    folder.mkdir()
    log = work / "openssl.log"
    variables = environment(root / compiler / "bin", tools, PERL5LIB=os.path.relpath(modules, folder).replace("\\", "/"), PERL="perl",
                            MSYS2_ARG_CONV_EXCL="*", LC_ALL="C")
    configure = os.path.relpath(root / "src" / "openssl" / "Configure", folder).replace("\\", "/")
    run([tools / "perl.exe", configure, *OPENSSL_OPTIONS, *flags], folder, variables, log)
    run([root / compiler / "bin" / "mingw32-make.exe", "-j%d" % jobs, "build_libs"], folder, variables, log)
    made = work / "made"
    (made / "lib" / "x64").mkdir(parents=True)
    for name in ("libssl.a", "libcrypto.a"):
        shutil.copy2(folder / name, made / "lib" / "x64" / name)
    shutil.copytree(root / "src" / "openssl" / "include" / "openssl", made / "include" / "openssl", ignore=shutil.ignore_patterns("*.in"))
    for header in (folder / "include" / "openssl").glob("*.h"):
        shutil.copy2(header, made / "include" / "openssl" / header.name)
    made.rename(target)


def build_qt(root, target, work, jobs):
    cmake = shutil.which("cmake")
    if not cmake:
        sys.exit("CMake is needed on the PATH")
    folder = work / "qt"
    folder.mkdir()
    log = work / "qt.log"
    # (The names of the sources go into the program with the texts of its checks: from the folder of Qt on, not all of the path here.)
    flags = " ".join([*QT_FLAGS, *("-ffile-prefix-map=%s/=%s" % (place.as_posix(), name) for place, name in
                                   ((root / "src", ""), (root / "mingw", "mingw/"), (work, "")))])
    variables = environment(root / "mingw" / "bin", root / "ninja", Path(cmake).parent, CFLAGS=flags, CXXFLAGS=flags)
    made = work / "qt-made"
    run([os.environ["COMSPEC"], "/d", "/c", root / "src" / "qtbase" / "configure.bat", "-prefix", PLACE, *QT_OPTIONS], folder, variables, log)
    run([cmake, "--build", ".", "--parallel", str(jobs)], folder, variables, log)
    run([cmake, "--install", ".", "--prefix", made], folder, variables, log)
    shutil.copy2(folder / "config.summary", made / "config.summary")
    made.rename(target)


def build_openssl_for_checks(root, target, work, jobs):
    if not (root / "llvm-mingw" / "bin" / "clang++.exe").exists():
        sys.exit("The Clang toolchain is not there: run get-toolchain.py with --checks")
    build_openssl(root, target, work, jobs, "llvm-mingw", ["-fsanitize=address", "-fno-omit-frame-pointer", "-g1", "-U_FORTIFY_SOURCE"])


# How it is built, the folder it goes to, and the folders that it is made of.
LIBRARIES = {"openssl": (build_openssl, "openssl", ("src/openssl", "mingw")), "qt": (build_qt, "qt-static", ("src/qtbase", "mingw")),
             "openssl-checks": (build_openssl_for_checks, "openssl-checks", ("src/openssl", "llvm-mingw"))}
# Each folder says in this file what was put there (see get-toolchain.py).
MADE_OF = ".noxdcpp"


def made_of(folder):
    note = folder / MADE_OF
    return note.read_text(encoding="utf-8").strip() if note.is_file() else ""


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("libraries", nargs="*", metavar="openssl|qt|openssl-checks")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    options = parser.parse_args()
    root = options.folder.resolve()
    if not (root / "mingw" / "bin" / "g++.exe").exists():
        parser.error("%s has no compiler: run get-toolchain.py first" % root)
    for name in options.libraries or ("openssl", "qt"):
        if name not in LIBRARIES:
            parser.error("there is no library named %s" % name)
        build, folder, parts = LIBRARIES[name]
        target = root / folder
        made = ", ".join(made_of(root / part) or part for part in parts)
        there = made_of(target)
        if there == made:
            print("%s is there: %s" % (target, made))
            continue
        if target.exists() and not there:
            sys.exit("%s is there, and does not say what it is (%s): look at it, and remove it to have it made again" % (target, MADE_OF))
        work = root / "work" / name
        if work.exists():
            remove(work)
        work.mkdir(parents=True)
        print("%s: %s" % (name, made), flush=True)
        new = work / "new"
        build(root, new, work, options.jobs)
        (new / MADE_OF).write_text(made + "\n", encoding="utf-8")
        # (The old one is there until the new one is complete.)
        if target.exists():
            remove(target)
        new.rename(target)
        remove(work)
        print("%s is done" % target, flush=True)
    if (root / "work").exists() and not any((root / "work").iterdir()):
        (root / "work").rmdir()


if __name__ == "__main__":
    main()
