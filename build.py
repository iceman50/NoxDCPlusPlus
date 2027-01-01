#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Builds NoxDC++ on Windows and Linux, tests it and makes the packages. Without a command it is a menu.

    python build.py                      the menu, with what a build needs and whether it is there
    python build.py check                only that list
    python build.py setup                gets what is missing (Windows: the compiler and the libraries, into a folder of their own;
                                         Linux: the packages of the distribution)
    python build.py build                the program
    python build.py run                  the program, and starts it with a profile of its own
    python build.py test [--extended]    the tests of the core
    python build.py selftest [--trials]  the tests of the program: it starts the program and looks at what it does
    python build.py package [KIND ...]   portable, installer (Windows), deb, rpm, arch (Linux; on Windows in WSL)
    python build.py clean                removes the build folder

"python build.py COMMAND --help" lists the options of a command. Windows builds in build/windows and Linux in ~/nox-build, unless --folder
names another one. The program is in bin/ there: NoxDCPlusPlus.exe or noxdcpp (and noxdcppd).
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import importlib.util
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent
WINDOWS = os.name == "nt"
# What the menu was told (Git ignores build/).
SETTINGS = ROOT / "build" / "settings.json"
OLDEST = {"python": (3, 9), "cmake": (3, 25), "mingw": (15, 2), "gcc": (12, 0), "clang": (16, 0), "qt": (6, 2), "openssl": (3, 0)}
NSIS = [Path(os.environ[name]) / "NSIS" / "makensis.exe" for name in ("ProgramFiles(x86)", "ProgramFiles") if name in os.environ]


class Problem(Exception):
    """Something the user has to know, without the lines of the script."""


# --- helpers ------------------------------------------------------------------------------------------------------------


def script(name):
    """One of the scripts as a module."""
    path = ROOT / "scripts" / (name + ".py")
    spec = importlib.util.spec_from_file_location(name.replace("-", "_"), path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def numbers(text):
    """The first version number in a text, as (15, 2, 0)."""
    found = re.search(r"\d+(?:\.\d+)+", text or "")
    return tuple(int(part) for part in found[0].split(".")) if found else ()


def dotted(version):
    return ".".join(str(part) for part in version)


def says(*command, **options):
    """What a program prints, "" when it cannot be started."""
    try:
        done = subprocess.run([str(part) for part in command], stdin=options.pop("stdin", subprocess.DEVNULL), stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=60, **options)
    except (OSError, subprocess.TimeoutExpired):
        return ""
    return done.stdout.decode("utf-8", "replace")


def run(command, **options):
    """Runs a program that the user watches; false when it fails."""
    sys.stdout.flush()
    return subprocess.run([str(part) for part in command], **options).returncode == 0


def load_settings():
    try:
        saved = json.loads(SETTINGS.read_text(encoding="utf-8"))
        return saved if isinstance(saved, dict) else {}
    except (OSError, ValueError):
        return {}


def save_settings(**values):
    saved = {name: value for name, value in {**load_settings(), **values}.items() if value is not None}
    SETTINGS.parent.mkdir(exist_ok=True)
    SETTINGS.write_text(json.dumps(saved, indent=2) + "\n", encoding="utf-8")


def build_folder(options):
    if options.folder:
        return Path(options.folder).expanduser().resolve()
    kind = "-checks" if options.checks else "-debug" if options.debug else ""
    return ROOT / "build" / ("windows" + kind) if WINDOWS else Path.home() / ("nox-build" + kind)


def toolchain_folder(options):
    """Windows: the folder with the compiler and the libraries (scripts/get-toolchain.py fills it)."""
    named = options.toolchain or os.environ.get("NOX_TOOLCHAIN") or load_settings().get("toolchain")
    if named:
        return Path(named).expanduser().resolve()
    return next((folder for folder in (ROOT / "toolchain", ROOT.parent / "toolchain") if folder.is_dir()), ROOT / "toolchain")


def program(options):
    return build_folder(options) / "bin" / ("NoxDCPlusPlus.exe" if WINDOWS else "noxdcpp")


# --- what a build needs -------------------------------------------------------------------------------------------------


class Need:
    """Something a build needs: what there is of it (""), whether that will do, and what to do when it does not."""

    def __init__(self, name, there, good, advice="", only=""):
        self.name, self.there, self.good, self.advice, self.only = name, there, good, advice, only


def need_python():
    version = sys.version_info[:3]
    return Need("Python", dotted(version), version >= OLDEST["python"], "%s or later" % dotted(OLDEST["python"]))


def need_cmake():
    version = numbers(says("cmake", "--version"))
    return Need("CMake", dotted(version), version >= OLDEST["cmake"], "%s or later: %s" % (dotted(OLDEST["cmake"]),
                "https://cmake.org/download/ or: winget install Kitware.CMake" if WINDOWS else "from the distribution"))


def need_git():
    version = numbers(says("git", "--version"))
    return Need("Git", dotted(version), bool(version), "https://git-scm.com/downloads/win or: winget install Git.Git" if WINDOWS else "from the distribution",
                "only for the commit in the About dialog" + (" and to build OpenSSL" if WINDOWS else ""))


def windows_needs(options):
    folder = toolchain_folder(options)
    fetch, libraries = script("get-toolchain"), script("build-libraries")
    setup = "\"python build.py setup\" gets it"
    needs = [need_python(), need_cmake(), need_git()]

    compiler = folder / ("llvm-mingw" if options.checks else "mingw") / "bin"
    if options.checks:
        version = numbers(says(compiler / "clang++.exe", "--version"))
        needs.append(Need("Clang (LLVM-MinGW)", dotted(version), version >= OLDEST["clang"], setup))
    else:
        version = numbers(says(compiler / "g++.exe", "-dumpfullversion"))
        threads = re.search(r"Thread model: (\w+)", says(compiler / "g++.exe", "-v")) if version else None
        # (With "posix" the memory of thread_local objects is gone before their destructors run: random crashes.)
        good = version >= OLDEST["mingw"] and threads is not None and threads[1] == "win32"
        needs.append(Need("MinGW-w64 GCC", dotted(version) + (", threads: %s" % threads[1] if threads else ""), good,
                          "%s or later, with the threads of Windows (win32): %s" % (dotted(OLDEST["mingw"]), setup)))

    # The other parts: what get-toolchain.py and build-libraries.py would put there, and what their notes say is there.
    for name, (_, _, part, marker, checks) in fetch.FILES.items():
        if part in ("mingw", "llvm-mingw") or part.startswith("src/") or (checks and not options.checks):
            continue
        there = fetch.made_of(folder / part)
        needs.append(Need(re.sub(r" [\d.]+", "", name, count=1), dotted(numbers(there)), there == name and (folder / part / marker).exists(), setup))
    for library in ("openssl-checks",) if options.checks else ("openssl", "qt"):
        _, part, sources = libraries.LIBRARIES[library]
        there = libraries.made_of(folder / part)
        wanted = ", ".join(next(name for name, entry in fetch.FILES.items() if entry[2] == source) for source in sources)
        needs.append(Need("OpenSSL" if library.startswith("openssl") else "Qt (static)", dotted(numbers(there)), there == wanted,
                          "%s: %s" % (wanted.split(" (")[0], setup)))
    if not all(need.good for need in needs):
        perl = next((Path(place) for place in os.environ["PATH"].split(os.pathsep)
                     if (Path(place) / "perl.exe").exists() and (Path(place).parent / "lib" / "ExtUtils" / "MakeMaker.pm").exists()), None)
        needs.append(Need("Perl for Windows", dotted(numbers(says(perl / "perl.exe", "-e", "printf '%vd', $^V"))) if perl else "", perl is not None,
                          "https://strawberryperl.com/ or: winget install StrawberryPerl.StrawberryPerl", "only to build OpenSSL"))
    nsis = next((path for path in NSIS if path.is_file()), None)
    needs.append(Need("NSIS", dotted(numbers(says(nsis, "/VERSION"))) if nsis else "", nsis is not None,
                      "https://nsis.sourceforge.io/Download or: winget install NSIS.NSIS", "only for the installer"))
    return needs


def linux_needs(options):
    setup = "\"python3 build.py setup\" installs it"
    needs = [need_python(), need_cmake(), need_git()]
    version = numbers(says("ninja", "--version"))
    needs.append(Need("Ninja", dotted(version), bool(version), setup))
    compiler = os.environ.get("CXX") or "c++"
    text = says(compiler, "--version")
    kind = "clang" if "clang" in text else "gcc"
    version = numbers(says(compiler, "-dumpversion" if kind == "clang" else "-dumpfullversion"))
    needs.append(Need("Clang" if kind == "clang" else "GCC", dotted(version), version >= OLDEST[kind],
                      "%s or later (made and tested with 14 and 16): %s" % (dotted(OLDEST[kind][:1]), setup)))
    # What the compiler finds is what the build gets.
    macros = says(compiler, "-E", "-dM", "-include", "openssl/opensslv.h", "-x", "c++", "/dev/null") if version else ""
    parts = [re.search(r"define OPENSSL_VERSION_%s +(\d+)" % part, macros) for part in ("MAJOR", "MINOR", "PATCH")]
    version = tuple(int(part[1]) for part in parts) if all(parts) else ()
    needs.append(Need("OpenSSL", dotted(version), version >= OLDEST["openssl"], "%s or later, with its headers: %s" % (dotted(OLDEST["openssl"]), setup)))
    version = ()
    for place in [*filter(None, os.environ.get("CMAKE_PREFIX_PATH", "").split(":")), "/usr", "/usr/local"]:
        for file in sorted(Path(place).glob("lib*/**/cmake/Qt6/Qt6ConfigVersion*.cmake") if place != "/usr" else
                           [*Path("/usr").glob("lib*/cmake/Qt6/Qt6ConfigVersion*.cmake"), *Path("/usr/lib").glob("*/cmake/Qt6/Qt6ConfigVersion*.cmake")]):
            found = re.search(r'set\(PACKAGE_VERSION "([\d.]+)"\)', file.read_text(encoding="utf-8", errors="replace"))
            version = version or (numbers(found[1]) if found else ())
    needs.append(Need("Qt 6", dotted(version), version >= OLDEST["qt"], "%s or later, with its headers: %s" % (dotted(OLDEST["qt"]), setup),
                      "only for the interface, not for the daemon"))
    return needs


def check(options, everything=True):
    """Prints what a build needs; false when something is missing that it cannot do without."""
    needs = windows_needs(options) if WINDOWS else linux_needs(options)
    width = max(len(need.name) for need in needs)
    for need in needs:
        if not everything and need.good:
            continue
        state = color("ok     ", 32) if need.good else color("missing" if not need.there else "too old" if need.there else "", 33 if need.only else 31)
        line = "  %s  %-*s  %s" % (state, width, need.name, need.there)
        if not need.good:
            line = line.rstrip() + ("  " if need.there else "") + "(%s)" % "; ".join(filter(None, (need.only, need.advice)))
        elif need.only:
            line += "  (%s)" % need.only
        print(line)
    return all(need.good or need.only for need in needs)


def setup(options):
    if not WINDOWS:
        return run(["bash", ROOT / "installer" / "linux" / "install-build-tools.sh"])
    folder = toolchain_folder(options)
    print("The compiler and the libraries go into %s. Nothing is installed into the system." % folder)
    fetch = [sys.executable, "-B", ROOT / "scripts" / "get-toolchain.py", folder]
    libraries = [sys.executable, "-B", ROOT / "scripts" / "build-libraries.py", folder]
    if options.jobs:
        libraries += ["--jobs", options.jobs]
    if options.checks:
        fetch.append("--checks")
        libraries.append("openssl-checks")
    return run(fetch) and run(libraries)


# --- building -----------------------------------------------------------------------------------------------------------


def environment(options):
    """The environment of a build: on Windows without what another compiler of this computer has set."""
    values = dict(os.environ)
    if WINDOWS:
        folder = toolchain_folder(options)
        compiler = folder / ("llvm-mingw" if options.checks else "mingw") / "bin"
        values["PATH"] = os.pathsep.join([str(compiler), str(folder / "ninja"), values.get("PATH", "")])
        for name in ("CC", "CXX", "CFLAGS", "CXXFLAGS", "LDFLAGS", "CPATH", "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH"):
            values.pop(name, None)
    return values


def configure(options, folder):
    command = ["cmake", "-S", ROOT, "-B", folder, "-G", "Ninja", "-DNOX_TESTS=ON", "-DCMAKE_BUILD_TYPE=" + ("Debug" if options.debug else "Release")]
    if set_up_with(folder, "CMAKE_HOME_DIRECTORY") not in (None, ROOT):
        command.append("--fresh")   # (CMake takes a build folder for the sources it was set up with only)
    if WINDOWS:
        tools = toolchain_folder(options)
        if options.checks:
            compiler, names, qt, openssl = tools / "llvm-mingw/bin", ("clang.exe", "clang++.exe"), tools / "qt-llvm-mingw", tools / "openssl-checks"
        else:
            compiler, names, qt, openssl = tools / "mingw/bin", ("gcc.exe", "g++.exe"), tools / "qt-static", tools / "openssl"
        command += ["-DCMAKE_C_COMPILER=" + (compiler / names[0]).as_posix(), "-DCMAKE_CXX_COMPILER=" + (compiler / names[1]).as_posix(),
                    "-DCMAKE_RC_COMPILER=" + (compiler / "windres.exe").as_posix(), "-DNOX_CHECKS=" + ("ON" if options.checks else "OFF"),
                    "-DCMAKE_PREFIX_PATH=" + qt.as_posix(), "-DNOX_OPENSSL_ROOT=" + openssl.as_posix(),
                    "-DNOX_QT_TRANSLATIONS=" + (tools / "qt-translations").as_posix()]
    elif options.checks:
        flags = "-fsanitize=address,undefined -fno-sanitize=alignment,vptr -fno-omit-frame-pointer -g1 -O1"
        command += ["-DCMAKE_C_FLAGS=" + flags, "-DCMAKE_CXX_FLAGS=" + flags, "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined"]
    return run(command, env=environment(options))


def set_up_with(folder, what="CMAKE_CXX_COMPILER"):
    """The compiler (or another path) a build folder was set up with."""
    cache = folder / "CMakeCache.txt"
    found = re.search(r"^%s:\w+=(.+)$" % what, cache.read_text(encoding="utf-8"), re.M) if cache.is_file() else None
    return Path(found[1]).resolve() if found else None


def build(options, *targets):
    folder = build_folder(options)
    fresh = not (folder / "build.ninja").is_file() or set_up_with(folder, "CMAKE_HOME_DIRECTORY") != ROOT
    if WINDOWS and not fresh and not set_up_with(folder).is_relative_to(toolchain_folder(options)):
        raise Problem("%s was set up with the compiler %s, and the toolchain is now in %s: clean first" % (folder, set_up_with(folder), toolchain_folder(options)))
    if fresh or options.configure:
        if not check(options, everything=False):
            raise Problem("What is listed above is missing: \"python build.py setup\" gets it.")
        if not configure(options, folder):
            return False
    command = ["cmake", "--build", folder]
    if options.jobs:
        command += ["--parallel", options.jobs]
    for target in [*targets, *getattr(options, "target", [])]:
        command += ["--target", target]
    if getattr(options, "keep_going", False):
        command += ["--", "-k", "0"]
    if not run(command, env=environment(options)):
        return False
    if not targets and not getattr(options, "target", []):
        print("The program is %s" % program(options))
    return True


def start(options):
    if not build(options):
        return False
    exe = program(options)
    if not exe.is_file():
        raise Problem("%s was not built (is Qt 6 there?)" % exe)
    # (On Windows the program in bin/ has its profile there, too. On Linux that would be the one in the home folder.)
    command = [str(exe)] if WINDOWS else [str(exe), "--config", str(build_folder(options) / "profile")]
    print("Starting %s" % " ".join(command))
    subprocess.Popen(command, cwd=exe.parent, stdin=subprocess.DEVNULL, start_new_session=not WINDOWS)
    return True


# --- testing ------------------------------------------------------------------------------------------------------------


def test(options):
    """The tests of the core, in parts that run at the same time, each with a folder of its own, which is removed afterwards."""
    ending = ".exe" if WINDOWS else ""
    names = ["core_tests"] + (["core_extended_tests"] if options.extended else [])
    if options.libraries:
        names += ["zlib_example", "zlib_minigzip"] + (["dwarf_tests"] if WINDOWS else [])
    if not options.no_build and not build(options, *names, *(["dwarf_test_symbols"] if "dwarf_tests" in names else [])):
        return False
    folder = build_folder(options) / "test"
    google = ["--gtest_brief=1", "--gtest_filter=" + options.filter]
    runs = []           # what to call it, the command, the part (which, of how many)
    for name in names:
        exe = str(folder / (name + ending))
        if name.startswith("zlib"):
            runs.append((name, [sys.executable, "-B", str(ROOT / "test/zlib/run.py"), name[5:], exe], (0, 1)))
        else:
            parts = options.parts if name == "core_tests" else 1
            runs += [(name + (", part %d of %d" % (part + 1, parts) if parts > 1 else ""), [exe, *google], (part, parts)) for part in range(parts)]

    def one(entry):
        name, command, (part, parts) = entry
        with tempfile.TemporaryDirectory(prefix="part-", dir=folder, ignore_cleanup_errors=True) as place:
            shutil.copytree(folder / "runtime", place, dirs_exist_ok=True)
            values = dict(os.environ, GTEST_TOTAL_SHARDS=str(parts), GTEST_SHARD_INDEX=str(part))
            if options.checks and WINDOWS:
                values["PATH"] = str(build_folder(options) / "bin") + os.pathsep + values.get("PATH", "")   # the libraries of that build
            try:
                done = subprocess.run(command, cwd=place, env=values, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=options.timeout)
                return name, done.returncode, done.stdout.decode("utf-8", "replace").strip()
            except subprocess.TimeoutExpired as late:
                return name, "still running after %d s" % options.timeout, (late.stdout or b"").decode("utf-8", "replace").strip()

    failed = 0
    with ThreadPoolExecutor(len(runs)) as pool:
        for name, code, said in pool.map(one, runs):
            failed += code != 0
            print("== %s: %s\n%s" % (name, "passed" if code == 0 else "FAILED (%s)" % code, said), flush=True)
    return not failed


def selftest(options):
    """The tests of the programs (test/programs), and with --trials the ones where hubs and users do what they should not."""
    if not options.no_build and not build(options):
        return False
    exe = program(options)
    logs = build_folder(options) / "test" / "logs"
    tests = ROOT / "test" / "programs"
    begin = [sys.executable, "-B"]
    good = True
    for system in (("offscreen", "windows") if WINDOWS else ("offscreen",)):
        place = logs / system
        place.mkdir(parents=True, exist_ok=True)
        print("== the self-test of the program, %s" % ("without a screen" if system == "offscreen" else "with real windows (which nobody sees)"), flush=True)
        command = [*begin, tests / "ui_smoke.py", "--ui", exe, "--logs", place, "--jobs", min(5, os.cpu_count() or 2)]
        good &= run(command + (["--platform", system] if system != "offscreen" else []), cwd=logs)
    if not WINDOWS:
        good &= run([*begin, tests / "daemon_smoke.py", "--daemon", exe.with_name("noxdcppd")], cwd=logs)
        good &= run([*begin, tests / "rtf_trial.py", "--ui", exe], cwd=logs)
    if options.trials:
        for name, more in (("hostile", []), ("hostile", ["--active"]), ("download", []), ("damaged", []), ("flood", []), ("update", [])):
            print("== trial: %s" % " ".join([name, *more]), flush=True)
            good &= run([*begin, tests / (name + "_trial.py"), "--ui", exe, *more], cwd=logs)
    return good


# --- packages -----------------------------------------------------------------------------------------------------------


def own_package():
    """The kind of package this Linux system makes."""
    text = Path("/etc/os-release").read_text(encoding="utf-8")
    names = " ".join(re.findall(r'^(?:ID|ID_LIKE)="?([^"\n]*)"?$', text, re.M)).split()
    return next((kind for kind, known in (("deb", ("debian", "ubuntu")), ("rpm", ("fedora",)), ("arch", ("arch",))) if any(name in names for name in known)), None)


def package(options):
    linux = [kind for kind in options.kinds if kind in ("deb", "rpm", "arch")]
    if not WINDOWS:
        kinds = options.kinds or [own_package()]
        if kinds != [own_package()]:
            raise Problem("A package is made on the system it is for, which is %s here" % (own_package() or "not known"))
        return run(["bash", ROOT / "installer" / "linux" / ("package-%s.sh" % kinds[0])])
    good = True
    kinds = options.kinds or ["portable", "installer"]
    if "portable" in kinds or "installer" in kinds:
        if not build(options):
            return False
        folder = build_folder(options)
        if "portable" in kinds:
            # (What is not committed makes it a package for testers.)
            changed = subprocess.run(["git", "status", "--porcelain", "--", ".", ":!build-number.txt"], cwd=ROOT, stdout=subprocess.PIPE).stdout.strip()
            good &= run([sys.executable, "-B", ROOT / "scripts" / "package-release.py", "--build", folder] + (["--allow-dirty"] if changed else []))
        if "installer" in kinds:
            version = re.search(r'#define DCPP_VERSION "([^"]+)"', (folder / "generated/nox_version_app/version-build.inc").read_text(encoding="ascii"))[1]
            good &= run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ROOT / "scripts" / "installer-build.ps1",
                         "-ReleaseDirectory", folder / "bin", "-OutputDirectory", ROOT / "dist" / version])
    if linux:
        good &= run([sys.executable, "-B", ROOT / "installer" / "linux" / "package-all.py", *linux])
    return good


def clean(options):
    folder = build_folder(options)
    if not folder.exists():
        print("%s is not there" % folder)
        return True
    if not (folder / "CMakeCache.txt").is_file():
        raise Problem("%s does not look like a build folder: nothing is removed" % folder)
    profiles = [path for path in (folder / "bin" / "NoxDCPlusPlus.xml", folder / "profile" / "NoxDCPlusPlus.xml") if path.is_file()]
    if profiles:
        print("The program was started from there: %s has its settings and what it downloaded." % profiles[0].parent)
    if (profiles or not options.yes) and not agreed("Remove %s?" % folder):
        return True
    shutil.rmtree(folder)
    print("%s is removed" % folder)
    return True


# --- the menu -----------------------------------------------------------------------------------------------------------


def color(text, number):
    return "\x1b[%dm%s\x1b[0m" % (number, text) if color.on else text


color.on = False


def ask(question, default=""):
    try:
        return input("%s%s " % (question, " [%s]" % default if default else "")).strip() or default
    except EOFError:
        return default


def agreed(question):
    return ask(question + " (y/N)").lower() in ("y", "yes")


def choose(title, choices):
    """Lets the user choose one of [(text, value)]; None for none of them."""
    print("\n%s" % title)
    for number, (text, _) in enumerate(choices, 1):
        print("  %d  %s" % (number, text))
    answer = ask("Number, or nothing to go back:")
    return choices[int(answer) - 1][1] if answer.isdigit() and 0 < int(answer) <= len(choices) else None


def menu_packages(options):
    if WINDOWS:
        kinds = choose("Which package?", [("Windows: portable ZIP", ["portable"]), ("Windows: installer", ["installer"]), ("Debian and Ubuntu (.deb), in WSL", ["deb"]),
                                          ("Fedora (.rpm), in WSL", ["rpm"]), ("Arch Linux (.pkg.tar.zst), in WSL", ["arch"]),
                                          ("All of them", ["portable", "installer", "deb", "rpm", "arch"])])
    else:
        kinds = [own_package()]
    return True if kinds is None else package(argparse.Namespace(**{**vars(options), "kinds": kinds}))


def menu_settings(options):
    choices = [("Build %s" % ("the usual program (Release)" if options.debug else "for a debugger (Debug)"), "debug"),
               ("Compilers at the same time: %s" % (options.jobs or "as many as the computer has processors"), "jobs")]
    if WINDOWS:
        choices.append(("Folder of the compiler and the libraries: %s" % toolchain_folder(options), "toolchain"))
    what = choose("Settings", choices)
    if what == "debug":
        options.debug = not options.debug
        save_settings(debug=options.debug or None)
    elif what == "jobs":
        answer = ask("How many (0: as many as processors)?", str(options.jobs))
        if answer.isdigit():
            options.jobs = int(answer)
            save_settings(jobs=options.jobs or None)
    elif what == "toolchain":
        answer = ask("Folder:", str(toolchain_folder(options)))
        options.toolchain = None
        save_settings(toolchain=str(Path(answer).expanduser().resolve()))
    return True


def menu(options):
    saved = load_settings()
    options.debug, options.jobs = bool(saved.get("debug")), int(saved.get("jobs", 0))
    quick = argparse.Namespace(**{**vars(options), "extended": False, "libraries": False, "filter": "*", "no_build": False, "parts": 2, "timeout": 900, "trials": False, "yes": False})
    actions = [("Build the program", build), ("Build it and start it, with a profile of its own", start), ("Test the core", test), ("Test the program", selftest),
               ("Make a package", menu_packages), ("Get what is missing", setup), ("Settings", menu_settings), ("Remove the build folder", clean)]
    while True:
        version = numbers((ROOT / "build-number.txt").read_text(encoding="ascii").strip() + ".0") if (ROOT / "build-number.txt").is_file() else (0,)
        print("\n%s   last build: 0.1.%d" % (color("NoxDC++", 1), version[0]))
        print("%s %s, %s, into %s\n" % (platform.system(), platform.machine(), "Debug" if quick.debug else "Release", build_folder(quick)))
        ready = check(quick)
        print()
        for number, (text, _) in enumerate(actions, 1):
            print("  %d  %s" % (number, text if ready or text != "Get what is missing" else color(text, 1)))
        print("  0  Quit")
        answer = ask("\nNumber:", "0")
        if answer == "0" or answer.lower() in ("q", "quit", "exit"):
            return True
        if not answer.isdigit() or int(answer) > len(actions):
            continue
        text, action = actions[int(answer) - 1]
        try:
            good = action(quick)
        except Problem as problem:
            print(problem)
            good = False
        except KeyboardInterrupt:
            print("\nstopped")
            good = False
        if action not in (menu_settings, clean):
            print("\n%s: %s" % (text, color("done", 32) if good else color("it did not work", 31)))
            ask("Enter goes back to the menu")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--folder", help="the folder to build in")
    common.add_argument("--toolchain", help="Windows: the folder with the compiler and the libraries (else NOX_TOOLCHAIN, the one of the menu, or toolchain/)")
    common.add_argument("--jobs", type=int, default=0, help="how many compilers run at the same time")
    common.add_argument("--debug", action="store_true", help="for a debugger, without optimizing")
    common.add_argument("--checks", action="store_true", help="with AddressSanitizer and UndefinedBehaviorSanitizer: for tests, several times slower")
    common.add_argument("--configure", action="store_true", help="set the build up again first")
    commands = parser.add_subparsers(dest="command", metavar="COMMAND")
    for name, action, text in (("check", check, "what a build needs, and what is there"), ("setup", setup, "get what is missing"), ("build", build, "build the program"),
                               ("run", start, "build the program and start it"), ("test", test, "test the core"), ("selftest", selftest, "test the program"),
                               ("package", package, "make packages"), ("clean", clean, "remove the build folder")):
        command = commands.add_parser(name, parents=[common], help=text, description=text)
        command.set_defaults(action=action)
        if name == "build":
            command.add_argument("--target", action="append", default=[], help="what to build (default: everything): noxdcpp, noxdcppd, tests, core_benchmarks, ...")
            command.add_argument("--keep-going", action="store_true", help="go on after an error, as far as possible")
        elif name == "test":
            command.add_argument("--extended", action="store_true", help="also the tests listed in test/dcpp/opt-in.txt")
            command.add_argument("--libraries", action="store_true", help="also the tests of two of the libraries")
            command.add_argument("--filter", default="*", help="the tests to run, in the way of GoogleTest")
            command.add_argument("--parts", type=int, default=2, help="into how many parts the tests of the core are split")
            command.add_argument("--timeout", type=int, default=900, help="how many seconds a test program may take")
        elif name == "selftest":
            command.add_argument("--trials", action="store_true", help="also the trials with hostile hubs and users and damaged files (about ten minutes)")
        elif name == "package":
            command.add_argument("kinds", nargs="*", choices=["portable", "installer", "deb", "rpm", "arch", []], metavar="KIND",
                                 help="portable, installer, deb, rpm, arch (default: portable and installer on Windows, the one of the distribution on Linux)")
        elif name == "clean":
            command.add_argument("--yes", action="store_true", help="without asking")
        if name in ("test", "selftest"):
            command.add_argument("--no-build", action="store_true", help="with what was built before")
    options = parser.parse_args()

    sys.stdout.reconfigure(errors="replace")
    color.on = sys.stdout.isatty() and "NO_COLOR" not in os.environ
    if color.on and WINDOWS:
        os.system("")       # (The console takes colors from then on.)
    try:
        if not options.command:
            return 0 if menu(common.parse_args([])) else 1
        return 0 if options.action(options) else 1
    except Problem as problem:
        print(problem, file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(main())
