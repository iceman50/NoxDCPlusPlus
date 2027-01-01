#!/bin/bash
# Copyright (C) 2026 iceman50
#
# Builds the package of NoxDC++ (noxdcpp and noxdcppd) for Arch Linux and the distributions based on it, on one of them, and puts
# it in <output>/<version>/ with SHA256SUMS and BUILD-INFO.txt.
#
#   installer/linux/package-arch.sh [build folder] [output folder]
#
# The build folder (default ~/nox-arch-build) must be outside the source tree; the output folder defaults to dist/ in it. Arch has
# no releases: the package fits a system that is up to date, until the libraries change their version (OpenSSL). See
# package-common.sh for the version. makepkg does not run as root, so this script does not either.
. "$(dirname "$0")/package-common.sh"
build=${1:-$HOME/nox-arch-build}
output=${2:-$root/dist}
need cmake ninja python3 c++ makepkg pacman readelf
[ "$(id -u)" != 0 ] || die "makepkg does not run as root: run this as another user"

build_programs "$build" -DNOX_LICENSEDIR=share/licenses/noxdcpp

# The packages that have the libraries the programs need: Qt at least as new as here, and the very version of OpenSSL (makepkg adds
# it to the name of a library).
depends=(hicolor-icon-theme)
for library in $(libraries "$build"); do
    owner=$(pacman -Qqo "/usr/lib/$library") || die "no package has $library"
    case $library in
        libssl.so.* | libcrypto.so.*) depends+=("${library%.so.*}.so") ;;
        libQt6*) depends+=("$owner>=$(pacman -Q "$owner" | sed 's/^[^ ]* \([0-9]*\.[0-9]*\).*/\1/')") ;;
        *) depends+=("$owner") ;;
    esac
done
mapfile -t depends < <(printf '%s\n' "${depends[@]}" | sort -u)
echo "$me: depends on ${depends[*]}"

# (In a folder of /tmp: the package says where it was made.)
work=/tmp/noxdcpp-package
rm -rf "$work"
mkdir "$work"
trap 'rm -rf "$work"' EXIT
sed -e "s/@version@/$version/" -e "s/@machine@/$(uname -m)/" -e "s/@depends@/$(printf "'%s' " "${depends[@]}" | sed 's/ $//')/" \
    "$root/installer/linux/PKGBUILD.in" > "$work/PKGBUILD"
(cd "$work" && NOX_BUILD=$build PKGDEST=$work SRCDEST=$work BUILDDIR=$work PKGEXT=.pkg.tar.zst \
    PACKAGER="iceman50 <iceman50@users.noreply.github.com>" makepkg --nodeps --force --noconfirm)
package=$(ls "$work"/*.pkg.tar.zst)

deliver "$package" "$output" "Arch Linux and relatives" <<INFO
For a system that is up to date; pacman fetches what is missing:
    sudo pacman -U ./$(basename "$package")
Remove it with: sudo pacman -R noxdcpp
INFO
