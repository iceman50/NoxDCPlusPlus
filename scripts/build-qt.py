#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Builds nox-qt.exe, the interface in Qt for Windows.

    python scripts/build-qt.py [--toolchain FOLDER] [--build FOLDER] [--debug | --checks] [--configure] [--target NAME ...]

The compiler and the libraries are those that scripts/get-qt-toolchain.py and scripts/build-qt-libraries.py have put into a folder
("toolchain" next to the sources, unless another is named). What is built goes to "build/qt" next to the sources: the program, its
debug information and the files it comes with are in "bin" there.

The tests of the core are made on request (--target component_tests); "ctest --output-on-failure" in the build folder runs them. Those
of the program are in linux/tests/ui_smoke.py.

--checks makes a program that looks for faults in its use of memory, and ends at the first one with a report, and for what C++ leaves
undefined, which it reports (AddressSanitizer and UndefinedBehaviorSanitizer). It is several times slower and is for the tests only. It
goes to "build/qt-checks" and needs the tools that "get-qt-toolchain.py --checks" and "build-qt-libraries.py FOLDER openssl-checks" bring.
"""

import argparse
import os
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--toolchain', type=pathlib.Path, default=root.parent / 'toolchain', help='the folder with the compiler and the libraries')
    parser.add_argument('--build', type=pathlib.Path, help='the folder to build in')
    parser.add_argument('--debug', action='store_true', help='build without optimizing')
    parser.add_argument('--checks', action='store_true', help='build with AddressSanitizer and UndefinedBehaviorSanitizer')
    parser.add_argument('--configure', action='store_true', help='set the build up again first')
    parser.add_argument('--target', action='append', default=[], help='what to build (default: everything)')
    parser.add_argument('--jobs', type=int, default=0, help='how many compilers run at the same time')
    parser.add_argument('--keep-going', action='store_true', help='go on after an error, as far as possible')
    options = parser.parse_args()

    toolchain = options.toolchain.resolve()
    build = (options.build or root.parent / 'build' / ('qt-checks' if options.checks else 'qt')).resolve()
    if options.checks:
        compiler, names, qt, openssl = toolchain / 'llvm-mingw/bin', ('clang.exe', 'clang++.exe'), toolchain / 'qt-llvm-mingw', toolchain / 'openssl-checks'
    else:
        compiler, names, qt, openssl = toolchain / 'mingw/bin', ('gcc.exe', 'g++.exe'), toolchain / 'qt-static', toolchain / 'openssl'
    for needed in (compiler / names[1], toolchain / 'ninja/ninja.exe', qt / 'lib/cmake/Qt6/Qt6Config.cmake', openssl / 'include/openssl/ssl.h'):
        if not needed.is_file():
            sys.exit(f'{needed} is missing: run scripts/get-qt-toolchain.py and scripts/build-qt-libraries.py first')

    environment = dict(os.environ)
    environment['PATH'] = os.pathsep.join([str(compiler), str(toolchain / 'ninja'), environment.get('PATH', '')])
    # What another compiler of this computer may have set.
    for name in ('CC', 'CXX', 'CFLAGS', 'CXXFLAGS', 'LDFLAGS', 'CPATH', 'C_INCLUDE_PATH', 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH'):
        environment.pop(name, None)

    if options.configure or not (build / 'build.ninja').is_file():
        subprocess.run(['cmake', '-S', str(root / 'cmake'), '-B', str(build), '-G', 'Ninja',
            f'-DCMAKE_BUILD_TYPE={"Debug" if options.debug else "Release"}',
            f'-DCMAKE_C_COMPILER={(compiler / names[0]).as_posix()}',
            f'-DCMAKE_CXX_COMPILER={(compiler / names[1]).as_posix()}',
            f'-DCMAKE_RC_COMPILER={(compiler / "windres.exe").as_posix()}',
            '-DNOX_QT=ON', '-DDCPP_TEST_COMPONENTS=dcpp', '-DDCPP_TEST_EXTENDED=ON',
            f'-DNOX_CHECKS={"ON" if options.checks else "OFF"}',
            f'-DCMAKE_PREFIX_PATH={qt.as_posix()}',
            f'-DDCPP_OPENSSL_ROOT={openssl.as_posix()}',
            f'-DNOX_QT_TRANSLATIONS={(toolchain / "qt-translations").as_posix()}'], env=environment, check=True)

    command = ['cmake', '--build', str(build)]
    if options.jobs:
        command += ['--parallel', str(options.jobs)]
    for target in options.target:
        command += ['--target', target]
    if options.keep_going:
        command += ['--', '-k', '0']
    return subprocess.run(command, env=environment).returncode


if __name__ == '__main__':
    sys.exit(main())
