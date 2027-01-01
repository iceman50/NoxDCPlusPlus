#!/bin/bash
# Copyright (C) 2026 iceman50
#
# Builds the package of NoxDC++ (noxdcpp and noxdcppd) for Fedora and the distributions based on it, on one of them, and puts it
# in <output>/<version>/ with SHA256SUMS and BUILD-INFO.txt.
#
#   installer/linux/package-rpm.sh [build folder] [output folder]
#
# The build folder (default ~/nox-rpm-build) must be outside the source tree; the output folder defaults to dist/ in it. The
# package fits the release it is built on and later ones, as long as those have the same OpenSSL. See package-common.sh for the
# version.
. "$(dirname "$0")/package-common.sh"
build=${1:-$HOME/nox-rpm-build}
output=${2:-$root/dist}
need cmake ninja python3 c++ rpmbuild

build_programs "$build" -DNOX_LICENSEDIR=share/licenses/noxdcpp

rm -rf "$build/package"
(cd "$build" && cpack -G RPM -R "$version" -B "$build/package")
rpm=$(ls "$build"/package/*.rpm)

deliver "$rpm" "$output" "Fedora and relatives" <<INFO
For this release and later ones; dnf fetches what is missing:
    sudo dnf install ./$(basename "$rpm")
Remove it with: sudo dnf remove noxdcpp
INFO
