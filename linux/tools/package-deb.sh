#!/bin/bash
# Copyright (C) 2026 iceman50
#
# Builds the Debian package of NoxDC++ (nox-qt and noxdcppd) on Debian or Ubuntu, in a build folder of its own, and puts it
# in <output>/<version>/ with SHA256SUMS and BUILD-INFO.txt.
#
#   linux/tools/package-deb.sh [build folder] [output folder]
#
# The build folder (default ~/nox-deb-build) must be outside the source tree; the output folder defaults to dist/ in it.
# The build takes the next build number of build-number.txt, as every build of a program does, and the package has it as
# its version (0.1.z-1).
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
build=${1:-$HOME/nox-deb-build}
output=${2:-$root/dist}

for tool in cmake ninja python3 dpkg-shlibdeps fakeroot; do
    command -v "$tool" > /dev/null || { echo "package-deb: $tool is needed (cmake, ninja-build, python3, dpkg-dev, fakeroot)" >&2; exit 1; }
done

# The Git commit of the build (the About box shows it). Under WSL the Git of Windows does when Linux has none.
if ! command -v git > /dev/null && [ -z "${GIT:-}" ]; then
    for candidate in "/mnt/c/Program Files/Git/cmd/git.exe" "/mnt/c/Program Files/Git/bin/git.exe"; do
        if [ -x "$candidate" ]; then
            export GIT=$candidate
            break
        fi
    done
fi
git_cmd=${GIT:-git}

cmake -S "$root/linux" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DNOX_TESTS=OFF
cmake --build "$build"

version=$(sed -n 's/^#define DCPP_VERSION "\(.*\)"$/\1/p' "$build/generated/dcpp/nox_version_app/version-build.inc")
[ -n "$version" ] || { echo "package-deb: the version of the build was not found" >&2; exit 1; }

# The libraries the programs need, with the versions they were built against. dpkg-shlibdeps wants a debian/control in the
# folder it runs in; the one here only has to be there.
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir "$scratch/debian"
printf 'Source: noxdcpp\n\nPackage: noxdcpp\nArchitecture: any\n' > "$scratch/debian/control"
depends=$(cd "$scratch" && dpkg-shlibdeps -O "$build/bin/nox-qt" "$build/bin/noxdcppd" 2> /dev/null | sed -n 's/^shlibs:Depends=//p')
[ -n "$depends" ] || { echo "package-deb: dpkg-shlibdeps found no dependencies" >&2; exit 1; }
echo "package-deb: depends on $depends"
export NOX_DEB_DEPENDS=$depends

rm -rf "$build/package"
(cd "$build" && cpack -G DEB -R "$version" -B "$build/package")
deb=$(ls "$build"/package/*.deb)

target=$output/$version
mkdir -p "$target"
cp "$deb" "$target/"
name=$(basename "$deb")

# (cd, not -C: the Git of Windows does not understand a Linux path as an argument, only as the folder it runs in.)
commit=$(cd "$root" && "$git_cmd" rev-parse HEAD 2> /dev/null | tr -d '\r' || true)
# (build-number.txt does not count: the build itself has just raised it.)
if [ -n "$(cd "$root" && "$git_cmd" status --porcelain --untracked-files=no -- . ':(exclude)build-number.txt' 2> /dev/null | tr -d '\r' || true)" ]; then
    commit="${commit:-unknown} (uncommitted local review build)"
fi
cat > "$target/BUILD-INFO.txt" <<INFO
NoxDC++ $version - Linux (amd64) Debian package, tester build
Source commit: ${commit:-unknown}
Compiler: $(c++ --version | head -1)

Install on Debian 13 (trixie), or a distribution with the same library versions (Qt 6.8.2, ICU 76, OpenSSL 3);
apt fetches what it needs:
    sudo apt install ./$name
Start NoxDC++ from the menu, or run nox-qt. The settings and everything NoxDC++ keeps are in ~/.noxdc++/
(nox-qt --config DIR uses another folder). Remove it with: sudo apt remove noxdcpp

noxdcppd is the same core without windows; its user interface is the web server. Before the first start create
the web account (noxdcppd --add-admin NAME), then: systemctl --user enable --now noxdcppd

The package has no personal configuration, queues or credentials, and no country database: set up the GeoLite2
license key in the settings if you want the country lookups.
INFO
(cd "$target" && sha256sum "$name" > SHA256SUMS)
echo "package-deb: $target/$name"
