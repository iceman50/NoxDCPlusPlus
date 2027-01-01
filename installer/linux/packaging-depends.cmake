# Copyright (C) 2026 iceman50
#
# Read by cpack for each package it makes (CPACK_PROJECT_CONFIG_FILE): the libraries the programs need, as
# dpkg-shlibdeps found them, which package-deb.sh passes in the environment.
if(CPACK_GENERATOR STREQUAL "DEB")
    if(DEFINED ENV{NOX_DEB_DEPENDS} AND NOT "$ENV{NOX_DEB_DEPENDS}" STREQUAL "")
        set(CPACK_DEBIAN_PACKAGE_DEPENDS "$ENV{NOX_DEB_DEPENDS}")
    else()
        message(WARNING "NOX_DEB_DEPENDS is not set: the package has no dependencies (run installer/linux/package-deb.sh)")
    endif()
endif()
