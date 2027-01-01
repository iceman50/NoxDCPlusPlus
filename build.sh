#!/bin/sh
# Copyright (C) 2026 iceman50
# The menu that builds NoxDC++ (build.py); with a command (check, build, test, ...) that is done instead.
if ! command -v python3 > /dev/null; then
    echo "Python 3 is needed: installer/linux/install-build-tools.sh installs it, and the rest of what a build needs" >&2
    exit 1
fi
exec python3 -B "$(dirname "$0")/build.py" "$@"
