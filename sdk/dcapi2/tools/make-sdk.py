#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
# SPDX-License-Identifier: GPL-3.0-or-later
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

"""Gather the DCAPI2 SDK into one folder (and, with --zip, one zip file) to hand to plugin authors.

    python sdk/dcapi2/tools/make-sdk.py -o dist/dcapi2-sdk [--zip] [--check-compile]

The folder holds the C header (from dcpp/plugins, where the program itself uses it), the C++ helpers, the example, the
pack tool, the schema of the manifest and the documents (from docs/). Every file the SDK promises must exist: the script
stops with a message when one does not. It writes SHA256SUMS, so that a copy can be checked.

--check-compile compiles the header as C99 and as C++17 with the strictest warnings, and the example plugin as a shared
library, with the compiler it finds (gcc, clang or MinGW), before anything is written.
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))

# (source relative to the repository, destination relative to the SDK folder)
FILES = [
    ("dcpp/plugins/dcapi2.h", "include/dcapi2.h"),
    ("sdk/dcapi2/include/dcapi2.hpp", "include/dcapi2.hpp"),
    ("sdk/dcapi2/examples/hello/hello.cpp", "examples/hello/hello.cpp"),
    ("sdk/dcapi2/examples/hello/info.xml", "examples/hello/info.xml"),
    ("sdk/dcapi2/examples/hello/CMakeLists.txt", "examples/hello/CMakeLists.txt"),
    ("sdk/dcapi2/tools/dcext2-pack.py", "tools/dcext2-pack.py"),
    ("sdk/dcapi2/tools/make-plugin-list.py", "tools/make-plugin-list.py"),
    ("schemas/dcext2.xsd", "schemas/dcext2.xsd"),
    ("docs/dcapi2-sdk.md", "README.md"),
    ("docs/dcapi2-guide.md", "docs/dcapi2-guide.md"),
    ("docs/dcapi2-migration.md", "docs/dcapi2-migration.md"),
    ("docs/Plugin format (dcext2).txt", "docs/Plugin format (dcext2).txt"),
]


def api_version():
    text = open(os.path.join(ROOT, "dcpp/plugins/dcapi2.h"), encoding="utf-8").read()
    major = re.search(r"#define\s+DCAPI2_MAJOR\s+(\d+)u?", text)
    minor = re.search(r"#define\s+DCAPI2_MINOR\s+(\d+)u?", text)
    if not major or not minor:
        sys.exit("make-sdk: DCAPI2_MAJOR and DCAPI2_MINOR are not in dcapi2.h")
    return "%s.%s" % (major.group(1), minor.group(1))


def find_compilers():
    found = {}
    for kind, names in (("c", ("gcc", "clang", "cc")), ("c++", ("g++", "clang++", "c++"))):
        for name in names:
            path = shutil.which(name)
            if path:
                found[kind] = path
                break
    return found


def run(command, what):
    done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit("make-sdk: %s failed:\n%s%s" % (what, done.stdout, done.stderr))


def check_compile():
    compilers = find_compilers()
    if "c" not in compilers or "c++" not in compilers:
        sys.exit("make-sdk: --check-compile needs a C and a C++ compiler on the PATH (gcc/g++ or clang/clang++)")
    header = os.path.join(ROOT, "dcpp/plugins")
    helpers = os.path.join(ROOT, "sdk/dcapi2/include")
    example = os.path.join(ROOT, "sdk/dcapi2/examples/hello/hello.cpp")
    warnings = ["-Wall", "-Wextra", "-Wpedantic", "-Werror"]
    with tempfile.TemporaryDirectory() as folder:
        c_source = os.path.join(folder, "header.c")
        cpp_source = os.path.join(folder, "header.cpp")
        for path in (c_source, cpp_source):
            with open(path, "w", encoding="utf-8") as f:
                f.write('#include "dcapi2.h"\nint main(void) { return 0; }\n')
        run([compilers["c"], "-std=c99", "-fsyntax-only", *warnings, "-I" + header, c_source], "the header as C99")
        run([compilers["c++"], "-std=c++17", "-fsyntax-only", *warnings, "-I" + header, cpp_source], "the header as C++17")
        suffix = ".dll" if sys.platform == "win32" else ".so"
        run([compilers["c++"], "-std=c++17", "-shared", "-fPIC" if sys.platform != "win32" else "-O1", "-fvisibility=hidden",
             *warnings, "-I" + header, "-I" + helpers, example, "-o", os.path.join(folder, "hello" + suffix)],
            "the example plugin")
    print("make-sdk: the header compiles as C99 and C++17, and the example builds, with -Wall -Wextra -Wpedantic -Werror")


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-o", "--output", default=os.path.join(ROOT, "dist", "dcapi2-sdk"), help="the folder to write (replaced if it exists)")
    parser.add_argument("--zip", action="store_true", help="also write <output>-<version>.zip next to the folder")
    parser.add_argument("--check-compile", action="store_true", help="compile the header and the example first")
    options = parser.parse_args()

    missing = [source for source, _ in FILES if not os.path.isfile(os.path.join(ROOT, source))]
    if missing:
        sys.exit("make-sdk: these files of the SDK do not exist: " + ", ".join(missing))
    version = api_version()
    if options.check_compile:
        check_compile()

    output = os.path.abspath(options.output)
    if os.path.exists(output):
        # Only replace a folder that looks like an earlier SDK (a stray -o must not remove something else).
        if not os.path.isfile(os.path.join(output, "include", "dcapi2.h")):
            sys.exit("make-sdk: %s exists and is not an SDK folder; give another -o or remove it" % output)
        # A folder with a repository of its own (a working copy of the SDK) would lose its history here.
        if os.path.exists(os.path.join(output, ".git")):
            sys.exit("make-sdk: %s has a .git of its own and would be deleted; give another -o "
                     "(such a folder is refreshed with its own tools/sync-from-nox.py)" % output)
        shutil.rmtree(output)
    for source, target in FILES:
        destination = os.path.join(output, *target.split("/"))
        os.makedirs(os.path.dirname(destination), exist_ok=True)
        with open(os.path.join(ROOT, source), "rb") as f:
            data = f.read()
        with open(destination, "wb") as f:
            f.write(data)

    sums = []
    for base, _, names in os.walk(output):
        for name in names:
            path = os.path.join(base, name)
            sums.append((os.path.relpath(path, output).replace(os.sep, "/"), sha256(path)))
    sums.sort()
    with open(os.path.join(output, "SHA256SUMS"), "w", encoding="utf-8", newline="\n") as f:
        for name, digest in sums:
            f.write("%s  %s\n" % (digest, name))
    print("make-sdk: DCAPI2 %s: %d files in %s" % (version, len(sums), output))

    if options.zip:
        archive = "%s-%s.zip" % (output, version)
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            for base, _, names in os.walk(output):
                for name in sorted(names):
                    path = os.path.join(base, name)
                    z.write(path, os.path.join(os.path.basename(output), os.path.relpath(path, output)).replace(os.sep, "/"))
        print("make-sdk: %s" % archive)


if __name__ == "__main__":
    main()
