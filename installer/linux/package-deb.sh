#!/bin/bash
# Copyright (C) 2026 iceman50
#
# Builds the package of NoxDC++ (noxdcpp and noxdcppd) for Debian and the distributions based on it, on one of them, and puts it
# in <output>/<version>/ with SHA256SUMS and BUILD-INFO.txt.
#
#   installer/linux/package-deb.sh [build folder] [output folder]
#
# The build folder (default ~/nox-deb-build) must be outside the source tree; the output folder defaults to dist/ in it. The
# package fits the release it is built on and later ones. See package-common.sh for the version.
. "$(dirname "$0")/package-common.sh"
build=${1:-$HOME/nox-deb-build}
output=${2:-$root/dist}
need cmake ninja python3 c++ dpkg-shlibdeps fakeroot

build_programs "$build" -DNOX_LICENSEDIR=

# The libraries the programs need, with the versions they were built against. dpkg-shlibdeps wants a debian/control in the
# folder it runs in; the one here only has to be there.
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir "$scratch/debian"
printf 'Source: noxdcpp\n\nPackage: noxdcpp\nArchitecture: any\n' > "$scratch/debian/control"
depends=$(cd "$scratch" && dpkg-shlibdeps -O "$build/bin/noxdcpp" "$build/bin/noxdcppd" 2> /dev/null | sed -n 's/^shlibs:Depends=//p')
[ -n "$depends" ] || die "dpkg-shlibdeps found no dependencies"
echo "$me: depends on $depends"
export NOX_DEB_DEPENDS=$depends

rm -rf "$build/package"
(cd "$build" && cpack -G DEB -R "$version" -B "$build/package")
deb=$(ls "$build"/package/*.deb)

deliver "$deb" "$output" "Debian, Ubuntu and relatives" <<INFO
For this release and later ones, and for distributions with libraries at least as new; apt fetches what is missing:
    sudo apt install ./$(basename "$deb")
Remove it with: sudo apt remove noxdcpp
It needs: $depends
INFO
