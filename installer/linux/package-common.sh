# Copyright (C) 2026 iceman50
#
# What the scripts that make the packages (package-deb.sh, package-rpm.sh, package-arch.sh) have in common; they read it in.
#
# Each of them builds NoxDC++ on the distribution its package is for, in a build folder of its own, and puts the package in
# <output>/<version>/ with SHA256SUMS and BUILD-INFO.txt. The build takes the next build number of build-number.txt, as every
# build of a program does, and the package has it as its version (0.1.z). Several packages of one version are made with
# NOX_BUILD_NUMBER in the environment (package-all.py does that).
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
me=$(basename "$0" .sh)

die() {
    echo "$me: $*" >&2
    exit 1
}

# need <program>...: ends the script when one of them is not installed.
need() {
    local tool missing=()
    for tool in "$@"; do
        command -v "$tool" > /dev/null || missing+=("$tool")
    done
    [ ${#missing[@]} = 0 ] || die "not found: ${missing[*]} (installer/linux/install-build-tools.sh installs what is needed)"
}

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

# build_programs <build folder> [option of cmake]...: builds noxdcpp and noxdcppd as a package has them, and sets `version`.
build_programs() {
    local build=$1
    shift
    # (CMake takes a build folder for the sources it was set up with only.)
    if [ -f "$build/CMakeCache.txt" ] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$root" "$build/CMakeCache.txt"; then
        set -- --fresh "$@"
    fi
    cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DNOX_TESTS=OFF "$@"
    cmake --build "$build" ${NOX_JOBS:+--parallel "$NOX_JOBS"}
    version=$(sed -n 's/^#define DCPP_VERSION "\(.*\)"$/\1/p' "$build/generated/nox_version_app/version-build.inc")
    [ -n "$version" ] || die "the version of the build was not found"
    [ -x "$build/bin/noxdcpp" ] || die "noxdcpp was not built (is Qt 6 installed?)"
}

# libraries <build folder>: the shared libraries the programs are linked with.
libraries() {
    readelf -d "$1/bin/noxdcpp" "$1/bin/noxdcppd" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | sort -u
}

# deliver <package> <output folder> <title>: puts the package in the folder of its version. What it is for and how to install it
# comes from the standard input, for BUILD-INFO.txt.
deliver() {
    local package=$1 target=$2/$version title=$3 name commit text
    # (First of all: the Git of Windows takes what it finds on the standard input.)
    text=$(cat)
    name=$(basename "$package")
    mkdir -p "$target"
    cp "$package" "$target/"
    # (cd, not -C: the Git of Windows does not understand a Linux path as an argument, only as the folder it runs in.)
    commit=$(cd "$root" && "$git_cmd" rev-parse HEAD 2> /dev/null | tr -d '\r' || true)
    # (build-number.txt does not count: the build itself has just raised it.)
    if [ -n "$(cd "$root" && "$git_cmd" status --porcelain --untracked-files=no -- . ':(exclude)build-number.txt' 2> /dev/null | tr -d '\r' || true)" ]; then
        commit="${commit:-unknown} (uncommitted local review build)"
    fi
    python3 -B "$root/installer/linux/package-info.py" "$target" --version "$version" --commit "${commit:-unknown}" --package "$name" \
        --title "$title" --built "$(. /etc/os-release && echo "$PRETTY_NAME" | sed 's/ (WSL)$//'), $(c++ --version | head -1)" <<< "$text"
    echo "$me: $target/$name"
}
