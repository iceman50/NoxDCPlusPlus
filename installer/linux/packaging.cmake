# Copyright (C) 2026 iceman50
#
# What an installation has besides the programs and their data (cmake/Data.cmake), and the packages that CPack makes: the one for Debian
# and its relatives (.deb) and the one for Fedora and its relatives (.rpm). The scripts package-deb.sh and package-rpm.sh run it; the
# package for Arch Linux is made by package-arch.sh with makepkg.

if(TARGET noxdcpp)
    # The entry of the menu of the desktop, which is also what the desktop opens magnet and hub links with.
    configure_file("${CMAKE_CURRENT_LIST_DIR}/noxdcpp.desktop.in" "${CMAKE_BINARY_DIR}/noxdcpp.desktop" @ONLY)
    install(FILES "${CMAKE_BINARY_DIR}/noxdcpp.desktop" DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    # What a .dcext2 file is, for the desktop.
    install(FILES "${CMAKE_CURRENT_LIST_DIR}/noxdcpp-mime.xml" DESTINATION "${CMAKE_INSTALL_DATADIR}/mime/packages" RENAME noxdcpp.xml)
    install(FILES "${NOX_ROOT}/res/DCPlusPlus.png" DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps" RENAME noxdcpp.png)
endif()

# What a package carries as documentation: the licenses, and the change log (compressed, as Debian wants it). Debian has the
# licenses with the documentation, under a name it prescribes; other distributions have a folder for them.
set(NOX_DOCDIR "${CMAKE_INSTALL_DATADIR}/doc/noxdcpp")
set(NOX_LICENSEDIR "" CACHE STRING "Where the licenses are installed (relative to the prefix); with the documentation when empty")
file(ARCHIVE_CREATE OUTPUT "${CMAKE_BINARY_DIR}/changelog.gz" PATHS "${NOX_ROOT}/CHANGELOG.md" FORMAT raw COMPRESSION GZip)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${NOX_ROOT}/CHANGELOG.md")
if(NOX_LICENSEDIR)
    install(FILES "${NOX_ROOT}/License.txt" DESTINATION "${NOX_LICENSEDIR}")
else()
    install(FILES "${NOX_ROOT}/License.txt" DESTINATION "${NOX_DOCDIR}" RENAME copyright)
endif()
install(FILES "${CMAKE_BINARY_DIR}/changelog.gz" DESTINATION "${NOX_DOCDIR}")

# --- the packages -----------------------------------------------------------------------------------

# The version of a package is the one the programs were built with, so the scripts give it to cpack (-R) after the build; the
# number here is only what a plain `cpack` run would use.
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
set(package_homepage "https://github.com/iceman50/NoxDCPlusPlus")
# (No line longer than 79 characters: rpm shows them as they are.)
set(package_description "NoxDC++ is a client for Direct Connect networks (ADC and NMDC hubs), based on
DC++. noxdcpp is the desktop interface, the same one as on Windows: hubs,
private chats, search, the download queue, file lists, favorites and themes.
noxdcppd runs the same core without windows, with a web interface.")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
# The names of the functions stay in the programs (3.5 MB of 25): the log of a crash (CrashLog.txt) has them then.
set(CPACK_STRIP_FILES OFF)

# --- Debian ---------------------------------------------------------------------------------------

# CPack puts the summary first and this under it, a space in front of every line.
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "${package_description}")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_RELEASE 1)
set(CPACK_DEBIAN_PACKAGE_SECTION "net")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "${package_homepage}")
# The libraries the programs are linked with (Qt 6, OpenSSL 3, ...), with the versions they were built against, are what
# dpkg-shlibdeps says; package-deb.sh runs it and gives the result in NOX_DEB_DEPENDS (CPack's own SHLIBDEPS needs the `file`
# program, which a build machine may not have).
set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/packaging-depends.cmake")
# qt6-wayland: the Wayland platform plugin of Qt; qt6-translations-l10n: the texts of Qt itself (OK, Cancel, the dialogs for
# files) in other languages; xdg-utils: opening links in the browser.
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, fonts-noto-color-emoji, qt6-translations-l10n, xdg-utils")

# --- Fedora ---------------------------------------------------------------------------------------

set(CPACK_RPM_PACKAGE_DESCRIPTION "${package_description}")
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
# The release has the distribution in it (1.fc44), as the package fits that one and later ones.
set(CPACK_RPM_PACKAGE_RELEASE 1)
set(CPACK_RPM_PACKAGE_RELEASE_DIST ON)
set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-or-later")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Internet")
set(CPACK_RPM_PACKAGE_URL "${package_homepage}")
# (The desktop and systemd look for its files below /usr only, so it is not offered to be put elsewhere.)
set(CPACK_PACKAGE_RELOCATABLE OFF)
string(TIMESTAMP package_date "%a %b %d %Y" UTC)
set(CPACK_RPM_CHANGELOG_FILE "${CMAKE_CURRENT_BINARY_DIR}/rpm-changelog")
file(WRITE "${CPACK_RPM_CHANGELOG_FILE}" "* ${package_date} ${CPACK_PACKAGE_CONTACT}
- The changes are in /usr/share/doc/noxdcpp/changelog.gz
")
# rpm finds the libraries by itself. (The Wayland plugin comes with Qt there; hicolor-icon-theme has the folders of the icon.)
set(CPACK_RPM_PACKAGE_REQUIRES "hicolor-icon-theme")
set(CPACK_RPM_PACKAGE_RECOMMENDS "google-noto-color-emoji-fonts, qt6-qttranslations, xdg-utils")
# The folders of the system are not ours.
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/lib/systemd /usr/lib/systemd/user /usr/share/applications
    /usr/share/icons /usr/share/icons/hicolor /usr/share/icons/hicolor/256x256 /usr/share/icons/hicolor/256x256/apps
    /usr/share/licenses /usr/share/mime /usr/share/mime/packages)
if(NOX_LICENSEDIR)
    list(APPEND CPACK_RPM_USER_FILELIST "%license /usr/${NOX_LICENSEDIR}/License.txt")
endif()
# rpm would take the names of the functions out of the programs, into a package of its own. (The files are packed as they were
# installed: there is nothing else for its scripts to do here.) The files keep their times, instead of the one of the change log,
# and the name of the build machine is nobody's business.
set(CPACK_RPM_SPEC_INSTALL_POST "/bin/true")
set(CPACK_RPM_SPEC_MORE_DEFINE "%define debug_package %{nil}
%define __os_install_post %{nil}
%define source_date_epoch_from_changelog 0
%define _buildhost localhost")

include(CPack)
