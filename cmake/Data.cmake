# Copyright (C) 2026 iceman50
#
# The files that come with the programs: the themes, the icon and emoticon packs, the browser UI and the translations. They are put
# where an installation has them, so that a program runs from the build folder as it does when it is installed: next to it on Windows,
# in share/noxdcpp on Linux.
set(NOX_DATA_FOLDERS Themes IconPacks Emoticons web-resources)
if(WIN32)
    set(NOX_DATA_DIR "${CMAKE_BINARY_DIR}/bin")
else()
    set(NOX_DATA_DIR "${CMAKE_BINARY_DIR}/share/noxdcpp")
endif()
add_custom_target(nox_data ALL COMMENT "Copying the themes, the packs and the browser UI")
foreach(folder IN LISTS NOX_DATA_FOLDERS)
    if(NOT WIN32)
        add_custom_command(TARGET nox_data POST_BUILD COMMAND "${CMAKE_COMMAND}" -E rm -rf "${NOX_DATA_DIR}/${folder}")
    endif()
    # (On Windows they are copied over what is there: a program that is started from this folder has its profile here too, with the themes
    # and packs of the user.)
    add_custom_command(TARGET nox_data POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_directory "${NOX_ROOT}/${folder}" "${NOX_DATA_DIR}/${folder}")
endforeach()

file(GLOB catalog_sources CONFIGURE_DEPENDS "${NOX_ROOT}/ui/po/*.po" "${NOX_ROOT}/dcpp/po/*.po")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/catalogs.stamp"
    COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/cmake/gen-catalogs.py" "${NOX_DATA_DIR}/locale" "${NOX_ROOT}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_BINARY_DIR}/catalogs.stamp"
    DEPENDS "${NOX_ROOT}/cmake/gen-catalogs.py" ${catalog_sources}
    COMMENT "Making the translations from ui/po and dcpp/po"
    VERBATIM)
add_custom_target(nox_catalogs ALL DEPENDS "${CMAKE_BINARY_DIR}/catalogs.stamp")
add_dependencies(nox_data nox_catalogs)

if(NOT WIN32)
    foreach(folder IN LISTS NOX_DATA_FOLDERS)
        install(DIRECTORY "${NOX_ROOT}/${folder}" DESTINATION "${CMAKE_INSTALL_DATADIR}/noxdcpp")
    endforeach()
    install(DIRECTORY "${NOX_DATA_DIR}/locale" DESTINATION "${CMAKE_INSTALL_DATADIR}/noxdcpp")
endif()
