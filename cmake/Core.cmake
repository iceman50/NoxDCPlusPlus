# Copyright (C) 2026 iceman50
#
# The core (nox_core), which the programs and the tests are built on.
#
# It comes without the version (dcpp/core/version.cpp): a program takes a new number for every build, and what else is made from the
# core must not be built again for that. nox_version() makes it.
set(generated "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${generated}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${NOX_ROOT}/dcpp/core/version-number.h")
file(GLOB_RECURSE core_sources CONFIGURE_DEPENDS "${NOX_ROOT}/dcpp/*.cpp")
file(GLOB_RECURSE core_headers CONFIGURE_DEPENDS "${NOX_ROOT}/dcpp/*.h")
list(REMOVE_ITEM core_sources "${NOX_ROOT}/dcpp/core/version.cpp")
add_library(nox_core STATIC ${core_sources} ${core_headers})
target_compile_definitions(nox_core PRIVATE BUILDING_DCPP=1)
target_compile_options(nox_core PRIVATE ${NOX_WARNINGS})
target_include_directories(nox_core PRIVATE "${NOX_ROOT}/dcpp")
target_link_libraries(nox_core PUBLIC nox_options ${NOX_LIBRARIES})
# stdinc.h is the precompiled header. Without HAS_PCH it includes nothing.
if(NOX_PCH)
    target_compile_definitions(nox_core PRIVATE HAS_PCH)
    target_precompile_headers(nox_core PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${NOX_ROOT}/dcpp/stdinc.h>")
endif()

add_custom_target(nox_revision
    COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/cmake/generate.py" revision "${NOX_ROOT}" "${generated}/version-rev-id.inc"
    BYPRODUCTS "${generated}/version-rev-id.inc"
    VERBATIM)

# nox_version(<name> [--reuse]): the version as an object library. Every build of a program takes the next number of the counter that all
# builds share (build-number.txt). The tests take the number there is, so building them does not renumber anything.
function(nox_version name)
    set(directory "${generated}/${name}")
    file(MAKE_DIRECTORY "${directory}")
    # Only this copy of version.cpp sees its own version-build.inc (quoted includes look next to the file first).
    configure_file("${NOX_ROOT}/dcpp/core/version.cpp" "${directory}/version.cpp" COPYONLY)
    add_custom_target(${name}_number
        COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/cmake/generate.py" build-number ${ARGN} "${NOX_ROOT}" "${directory}/version-build.inc"
        BYPRODUCTS "${directory}/version-build.inc"
        VERBATIM)
    add_library(${name} OBJECT "${directory}/version.cpp")
    add_dependencies(${name} ${name}_number nox_revision)
    target_compile_definitions(${name} PRIVATE BUILDING_DCPP=1)
    target_include_directories(${name} PRIVATE "${directory}" "${generated}" "${NOX_ROOT}/dcpp")
    target_link_libraries(${name} PRIVATE nox_options)
endfunction()
nox_version(nox_version_app)
nox_version(nox_version_plain --reuse)
