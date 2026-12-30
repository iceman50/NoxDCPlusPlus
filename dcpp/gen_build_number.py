# Copyright (C) 2026 iceman50
"""Allocate build numbers from the tracked build-number.txt, independently of the Git revision."""

import os
import re
import time
from pathlib import Path


def replace_file(source, target):
    """Put a file in the place of another. On Windows that is refused while a third program (a virus scanner, an
    editor) reads the old one, which it does for a moment only."""
    for wait in (0.05, 0.1, 0.2, 0.4, 0.8, 1.6):
        try:
            source.replace(target)
            return
        except PermissionError:
            time.sleep(wait)
    source.replace(target)


def next_build_number(counter):
    counter = Path(counter)
    # Separate build configurations can run concurrently. Keep the lock outside
    # build/ too, and replace the counter atomically while holding it.
    with counter.with_suffix(".lock").open("a+b") as lock:
        if os.name == "nt":
            import msvcrt

            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
        else:
            import fcntl

            fcntl.flock(lock.fileno(), fcntl.LOCK_EX)
        try:
            previous = int(counter.read_text(encoding="ascii").strip()) if counter.exists() else 0
            if previous < 0:
                raise ValueError("Local build number must not be negative")
            number = previous + 1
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


def version_string(header, number):
    """x.y.z: x and y from version-number.h, z the build number."""
    text = Path(header).read_text(encoding="utf-8")
    major, minor = (re.search(r"^#define %s (\d+)\s*$" % name, text, re.M).group(1)
                    for name in ("VERSION_MAJOR", "VERSION_MINOR"))
    return "%s.%s.%d" % (major, minor, number)


def gen_build_number(target, source, env):
    number = next_build_number(env.File("#/build-number.txt").abspath)
    Path(target[0].abspath).write_text(
        "// Generated locally by SCons; do not commit.\n"
        "#define DCPP_BUILD_NUMBER %d\n"
        '#define DCPP_VERSION "%s"\n' % (number, version_string(source[0].abspath, number)),
        encoding="ascii",
    )
