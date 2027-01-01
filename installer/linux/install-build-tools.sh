#!/bin/bash
# Copyright (C) 2026 iceman50
#
# Installs what a build of NoxDC++ and its package need (compiler, CMake, Ninja, Python, Qt 6, OpenSSL, the packaging tools) on
# Debian, Fedora, Arch Linux or a distribution based on one of them. It asks for the password of sudo when that is needed.
set -euo pipefail
. /etc/os-release
sudo=()
[ "$(id -u)" = 0 ] || sudo=(sudo)
case " $ID ${ID_LIKE:-} " in
    *" debian "* | *" ubuntu "*)
        "${sudo[@]}" apt-get update
        "${sudo[@]}" apt-get install -y build-essential cmake ninja-build python3 libssl-dev qt6-base-dev dpkg-dev fakeroot
        ;;
    *" fedora "*)
        "${sudo[@]}" dnf install -y gcc-c++ cmake ninja-build python3 openssl-devel qt6-qtbase-devel rpm-build
        ;;
    *" arch "*)
        # (Arch has no releases: the libraries are updated with it, as a part of them would not fit the rest.)
        "${sudo[@]}" pacman -Syu --needed --noconfirm base-devel cmake ninja python openssl qt6-base
        ;;
    *)
        echo "install-build-tools: $PRETTY_NAME is not known here; docs/linux.md says what a build needs" >&2
        exit 1
        ;;
esac
