# Copyright (C) 2026 iceman50
#
# The Debian package of NoxDC++: nox-qt, noxdcppd, their data folders, the desktop entry, the icon and the systemd user unit.
# linux/tools/package-deb.sh runs it. The version of the package is the one the programs were built with, so the script
# gives it to cpack (-R) after the build; the number here is only what a plain `cpack` run would use.
file(READ "${NOX_ROOT}/dcpp/core/version-number.h" package_version_numbers)
string(REGEX MATCH "#define VERSION_MAJOR ([0-9]+)" package_version_line "${package_version_numbers}")
set(package_major "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define VERSION_MINOR ([0-9]+)" package_version_line "${package_version_numbers}")
set(package_minor "${CMAKE_MATCH_1}")

set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME "noxdcpp")
set(CPACK_PACKAGE_VERSION "${package_major}.${package_minor}.0")
set(CPACK_PACKAGE_VENDOR "NoxDC++")
set(CPACK_PACKAGE_CONTACT "iceman50 <iceman50@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Direct Connect client with a Qt interface and a headless daemon")
# CPack puts the summary first and this under it, a space in front of every line.
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "NoxDC++ is a client for Direct Connect networks (ADC and NMDC hubs), based on DC++.
nox-qt is the desktop interface, with the windows and settings of the Windows program:
hubs, private chats, search, the download queue, file lists, favorites and themes.
noxdcppd runs the same core without windows, with a web interface.")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_STRIP_FILES ON)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_RELEASE 1)
set(CPACK_DEBIAN_PACKAGE_SECTION "net")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/iceman50/NoxDCPlusPlus")
# The libraries the programs are linked with (Qt 6, OpenSSL 3, ICU, ...), with the versions they were built against, are
# what dpkg-shlibdeps says; package-deb.sh runs it and gives the result in NOX_DEB_DEPENDS (CPack's own SHLIBDEPS needs the
# `file` program, which a build machine may not have).
set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/packaging-depends.cmake")
# qt6-wayland: the Wayland platform plugin of Qt; xdg-utils: opening links in the browser.
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, xdg-utils")
include(CPack)
