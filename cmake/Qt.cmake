# Copyright (C) 2026 iceman50
# The interface in Qt for Windows: nox-qt, whose sources are in linux/ui. It is built with the compiler and the libraries that
# scripts/get-qt-toolchain.py and scripts/build-qt-libraries.py put into a folder; scripts/build-qt.py calls CMake with them.
#
# What is built is in bin/: the program, its debug information (nox-qt.pdb, for the crash log), and the files it comes with.
if(NOT MINGW)
    message(FATAL_ERROR "The interface in Qt is built with MinGW-w64")
endif()
# With the other variant of the compiler ("posix", with winpthreads) the memory of thread_local objects is freed before their destructors run
# when a std::thread ends, and the program crashes now and then.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -v ERROR_VARIABLE compiler_says OUTPUT_QUIET)
    if(NOT compiler_says MATCHES "Thread model: win32")
        message(FATAL_ERROR "The interface in Qt needs the MinGW-w64 GCC with the threads of Windows (win32): see scripts/get-qt-toolchain.py")
    endif()
endif()
set(NOX_ROOT "${DCPP_ROOT}")
add_library(nox_core ALIAS dcpp)
set(NOX_PROGRAM_DIR "${CMAKE_BINARY_DIR}/bin")
# (Only the program and what belongs to it goes there.)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
set(CMAKE_PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")

# Every build takes the next number of the counter that all builds share (build-number.txt), as the others do. The tests take
# the number there is.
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
    add_dependencies(${name} ${name}_number cmake_revision)
    target_compile_definitions(${name} PRIVATE BUILDING_DCPP=1)
    target_include_directories(${name} PRIVATE "${directory}" "${generated}/dcpp" "${NOX_ROOT}/dcpp")
    target_link_libraries(${name} PRIVATE dcpp_options)
endfunction()
nox_version(nox_version_app)
nox_version(nox_version_plain --reuse)

# The files that come with the program, next to it as in an installation of the Windows program. They are copied over what is there and
# nothing is removed: a program that is started from this folder has its profile here too, with the themes and packs of the user.
set(NOX_DATA_FOLDERS Themes IconPacks Emoticons web-resources)
add_custom_target(nox_data_files ALL COMMENT "Copying the themes, the packs and the browser UI")
foreach(data_folder IN LISTS NOX_DATA_FOLDERS)
    add_custom_command(TARGET nox_data_files POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${NOX_ROOT}/${data_folder}" "${NOX_PROGRAM_DIR}/${data_folder}")
endforeach()

# The translations of the windows and of the core.
file(GLOB catalog_sources CONFIGURE_DEPENDS "${NOX_ROOT}/win32/po/*.po" "${NOX_ROOT}/dcpp/po/*.po")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/catalogs.stamp"
    COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/linux/tools/gen-catalogs.py" "${NOX_PROGRAM_DIR}/locale" "${NOX_ROOT}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_BINARY_DIR}/catalogs.stamp"
    DEPENDS "${NOX_ROOT}/linux/tools/gen-catalogs.py" ${catalog_sources}
    COMMENT "Making the translations from win32/po and dcpp/po"
    VERBATIM)
add_custom_target(nox_catalogs ALL DEPENDS "${CMAKE_BINARY_DIR}/catalogs.stamp")

add_subdirectory("${NOX_ROOT}/linux/ui" "${CMAKE_BINARY_DIR}/ui")

# The program without its debug information, and a file with that beside it.
set_target_properties(nox-qt PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/linked")
if(NOX_CHECKS)
    # The one for the checks keeps it, for the reports of the sanitizers, and has the libraries of the ready-made Qt and of the compiler beside it.
    cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH compiler_programs)
    cmake_path(GET compiler_programs PARENT_PATH compiler_root)
    file(GLOB checks_libraries "${compiler_root}/x86_64-w64-mingw32/bin/*.dll")
    set(checks_plugins "${Qt6_DIR}/../../../plugins")
    add_custom_target(application ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${NOX_PROGRAM_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:nox-qt>" "$<TARGET_RUNTIME_DLLS:nox-qt>" ${checks_libraries} "${compiler_programs}/llvm-symbolizer.exe" "${NOX_PROGRAM_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${checks_plugins}/platforms" "${NOX_PROGRAM_DIR}/plugins/platforms"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${checks_plugins}/imageformats" "${NOX_PROGRAM_DIR}/plugins/imageformats"
        COMMAND_EXPAND_LISTS VERBATIM
        COMMENT "Putting the program and the libraries it needs into ${NOX_PROGRAM_DIR}")
    add_dependencies(application nox-qt)
else()
add_custom_command(OUTPUT "${NOX_PROGRAM_DIR}/nox-qt.exe" "${NOX_PROGRAM_DIR}/nox-qt.pdb"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${NOX_PROGRAM_DIR}"
    COMMAND "${CMAKE_OBJCOPY}" --only-keep-debug "$<TARGET_FILE:nox-qt>" "${NOX_PROGRAM_DIR}/nox-qt.pdb"
    COMMAND "${CMAKE_OBJCOPY}" --strip-all "$<TARGET_FILE:nox-qt>" "${NOX_PROGRAM_DIR}/nox-qt.exe"
    DEPENDS nox-qt VERBATIM
    COMMENT "Putting the program into ${NOX_PROGRAM_DIR}")
add_custom_target(application ALL DEPENDS "${NOX_PROGRAM_DIR}/nox-qt.exe" "${NOX_PROGRAM_DIR}/nox-qt.pdb")
endif()

# What plugins are tried with in the self-test of nox-qt (linux/tests/ui_smoke.py): the example of the SDK, built the way the author of a
# plugin builds it, as a package.
set(hello_source "${NOX_ROOT}/sdk/dcapi2/examples/hello")
set(hello_package "${CMAKE_BINARY_DIR}/test/hello.dcext2")
add_library(nox_test_hello MODULE "${hello_source}/hello.cpp")
target_include_directories(nox_test_hello PRIVATE "${NOX_ROOT}/sdk/dcapi2/include" "${NOX_ROOT}/dcpp/plugins")
target_link_options(nox_test_hello PRIVATE -static -s)
set_target_properties(nox_test_hello PROPERTIES PREFIX "" OUTPUT_NAME hello LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/test/plugin")
add_custom_command(OUTPUT "${hello_package}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/test"
    COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/sdk/dcapi2/tools/dcext2-pack.py" --manifest "${hello_source}/info.xml"
        --binary "pe-${DCPP_ARCH}=$<TARGET_FILE:nox_test_hello>" -o "${hello_package}"
    DEPENDS nox_test_hello "${hello_source}/info.xml" "${NOX_ROOT}/sdk/dcapi2/tools/dcext2-pack.py" VERBATIM
    COMMENT "Packing the example plugin of the SDK")
add_custom_target(nox_test_plugin ALL DEPENDS "${hello_package}")

# The tests of the core with this compiler and these libraries: the target component_tests builds them, and ctest runs them.
if(DCPP_TEST_COMPONENTS)
    foreach(component IN LISTS DCPP_TEST_COMPONENTS)
        if(component MATCHES "^(dwt|win32)$")
            message(FATAL_ERROR "The tests of ${component} need the interface of win32/")
        endif()
    endforeach()
    enable_testing()
    add_subdirectory("${NOX_ROOT}/test" "${CMAKE_BINARY_DIR}/test")
endif()
