# Copyright (C) 2026 iceman50
# The version and the core, which every interface is built on (the one of win32/ in Application.cmake, the one in Qt in Qt.cmake).
set(generated "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${generated}/dcpp")
# Copy just this translation unit so quoted includes select CMake's own metadata.
configure_file("${DCPP_ROOT}/dcpp/core/version.cpp" "${generated}/dcpp/version.cpp" COPYONLY)
set(version_header "${DCPP_ROOT}/dcpp/core/version-number.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_header}")
file(READ "${version_header}" version_numbers)
string(REGEX MATCH "#define VERSION_MAJOR ([0-9]+)" version_line "${version_numbers}")
set(version_major "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define VERSION_MINOR ([0-9]+)" version_line "${version_numbers}")
set(version_minor "${CMAKE_MATCH_1}")
file(CONFIGURE OUTPUT "${generated}/dcpp/version-build.inc"
    CONTENT "#define DCPP_BUILD_NUMBER @DCPP_BUILD_NUMBER@\n#define DCPP_VERSION \"@version_major@.@version_minor@.@DCPP_BUILD_NUMBER@\"\n" @ONLY)
add_custom_target(cmake_revision
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/generate.py" revision
        "${DCPP_ROOT}" "${generated}/dcpp/version-rev-id.inc"
    BYPRODUCTS "${generated}/dcpp/version-rev-id.inc"
    VERBATIM)
file(GLOB_RECURSE core_sources CONFIGURE_DEPENDS "${DCPP_ROOT}/dcpp/*.cpp")
file(GLOB_RECURSE core_headers CONFIGURE_DEPENDS "${DCPP_ROOT}/dcpp/*.h")
list(REMOVE_ITEM core_sources "${DCPP_ROOT}/dcpp/core/version.cpp")
add_library(dcpp STATIC ${core_sources} ${core_headers})
if(NOT NOX_QT)
    # (The interface in Qt takes a number for every build, so its version is built apart from the core.)
    target_sources(dcpp PRIVATE "${generated}/dcpp/version.cpp")
endif()
source_group(TREE "${DCPP_ROOT}/dcpp" PREFIX Core FILES ${core_sources} ${core_headers})
add_dependencies(dcpp cmake_revision)
target_compile_definitions(dcpp PRIVATE BUILDING_DCPP=1)
target_include_directories(dcpp PRIVATE "${DCPP_ROOT}/dcpp")
target_link_libraries(dcpp PUBLIC dcpp_options zlib zstd sqlite bzip2 maxminddb miniupnpc natpmp md4c aintl
    openssl_ssl gdi32 iphlpapi normaliz ole32 ws2_32)
if(DCPP_PCH)
    target_compile_definitions(dcpp PRIVATE HAS_PCH)
    target_precompile_headers(dcpp PRIVATE "${DCPP_ROOT}/dcpp/stdinc.h")
endif()
