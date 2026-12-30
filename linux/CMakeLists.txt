# Copyright (C) 2026 iceman50
#
# Linux build of the NoxDC++ core, kept apart from the Windows builds (SCons and cmake/).
#
#   cmake -S linux -B ~/nox-build -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build ~/nox-build
#
# The build directory has to be outside the source tree: this folder must stay free of build output.
cmake_minimum_required(VERSION 3.25)

get_filename_component(NOX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
cmake_path(IS_PREFIX NOX_ROOT "${CMAKE_BINARY_DIR}" NORMALIZE in_source_tree)
if(in_source_tree)
    message(FATAL_ERROR "Use a build directory outside the source tree, e.g. -B ~/nox-build")
endif()

project(NoxDCPlusPlusLinux LANGUAGES C CXX)
if(NOT UNIX OR APPLE)
    message(FATAL_ERROR "This build is for Linux; the Windows builds are SCons and cmake/")
endif()
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(THREADS_PREFER_PTHREAD_FLAG ON)

option(NOX_TESTS "Build the core's GoogleTest suite (target nox_core_tests)" OFF)

# What distributions build programs with that talk to the network: at no fixed address, with guards on the stack and on the
# functions of the C library, and with the tables of the linker read-only once the program runs. The sanitizers have their own
# checks, which these are in the way of.
option(NOX_HARDENING "Build with the hardening flags that distributions use" ON)
if(NOX_HARDENING AND NOT "${CMAKE_CXX_FLAGS} ${CMAKE_EXE_LINKER_FLAGS}" MATCHES "-fsanitize")
    include(CheckPIESupported)
    check_pie_supported(LANGUAGES C CXX)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    add_compile_options(-fstack-protector-strong -fstack-clash-protection)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|i[3-6]86)$")
        add_compile_options(-fcf-protection)
    endif()
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_compile_options(-U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3)
    endif()
    add_link_options(LINKER:-z,relro,-z,now)
endif()

# Only the libraries that are used (Qt's targets bring those of OpenGL along), and no folder of the build machine in the programs.
add_link_options(LINKER:--as-needed)
add_compile_options("-ffile-prefix-map=${NOX_ROOT}/=")

find_package(Threads REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(OpenSSL 3.0 REQUIRED)

# --- the bundled C libraries (the same sources the Windows build uses) ---------------------------

add_library(nox_c_options INTERFACE)
target_compile_options(nox_c_options INTERFACE -w -fPIC)

function(nox_c_library name directory)
    cmake_parse_arguments(PARSE_ARGV 2 arg "RECURSE" "" "EXCLUDE")
    if(arg_RECURSE)
        file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${NOX_ROOT}/${directory}/*.c")
    else()
        file(GLOB sources CONFIGURE_DEPENDS "${NOX_ROOT}/${directory}/*.c")
    endif()
    foreach(excluded IN LISTS arg_EXCLUDE)
        list(REMOVE_ITEM sources "${NOX_ROOT}/${directory}/${excluded}")
    endforeach()
    add_library(${name} STATIC ${sources})
    target_link_libraries(${name} PRIVATE nox_c_options)
    target_include_directories(${name} PUBLIC "${NOX_ROOT}/${directory}")
endfunction()

nox_c_library(nox_zlib zlib EXCLUDE iowin32.c)
# The shipped zconf.h is the unconfigured one; ./configure would have set these two. Public, so that
# the headers mean the same to the core as they do to the library.
target_compile_definitions(nox_zlib PUBLIC HAVE_UNISTD_H=1 HAVE_STDARG_H=1)
target_compile_definitions(nox_zlib PRIVATE NOUNCRYPT)

nox_c_library(nox_zstd zstd RECURSE)
target_include_directories(nox_zstd PUBLIC "${NOX_ROOT}/zstd/lib" PRIVATE "${NOX_ROOT}/zstd/lib/common")
target_compile_definitions(nox_zstd PRIVATE ZSTD_DISABLE_ASM ZSTD_LEGACY_SUPPORT=0)

nox_c_library(nox_sqlite sqlite)
target_compile_definitions(nox_sqlite PRIVATE SQLITE_DQS=0 SQLITE_DEFAULT_FOREIGN_KEYS=1
    SQLITE_DEFAULT_MEMSTATUS=0 SQLITE_DEFAULT_WAL_SYNCHRONOUS=1 SQLITE_ENABLE_API_ARMOR=1
    SQLITE_LIKE_DOESNT_MATCH_BLOBS=1 SQLITE_MAX_ALLOCATION_SIZE=67108864
    SQLITE_OMIT_DEPRECATED=1 SQLITE_OMIT_LOAD_EXTENSION=1 SQLITE_OMIT_SHARED_CACHE=1
    SQLITE_PRINTF_PRECISION_LIMIT=100000 SQLITE_THREADSAFE=1 SQLITE_TRUSTED_SCHEMA=0 SQLITE_USE_URI=0)
target_link_libraries(nox_sqlite PUBLIC Threads::Threads m)

nox_c_library(nox_bzip2 bzip2)
nox_c_library(nox_maxminddb maxminddb)
target_compile_definitions(nox_maxminddb PRIVATE PACKAGE_VERSION="1.14.1")
nox_c_library(nox_md4c md4c)

# The core includes <miniupnpc/...> and <natpmp/...> through the repository root. Exporting these
# directories would let miniupnpc's text file named "version" shadow C++'s <version>.
nox_c_library(nox_miniupnpc miniupnpc)
target_compile_definitions(nox_miniupnpc PRIVATE MINIUPNP_STATICLIB MINIUPNPC_SET_SOCKET_TIMEOUT _DEFAULT_SOURCE)
set_property(TARGET nox_miniupnpc PROPERTY INTERFACE_INCLUDE_DIRECTORIES "")
nox_c_library(nox_natpmp natpmp EXCLUDE wingettimeofday.c)
target_compile_definitions(nox_natpmp PRIVATE STATICLIB NATPMP_STATICLIB)
set_property(TARGET nox_natpmp PROPERTY INTERFACE_INCLUDE_DIRECTORIES "")

# --- the core -------------------------------------------------------------------------------------

set(generated "${CMAKE_BINARY_DIR}/generated/dcpp")
file(MAKE_DIRECTORY "${generated}")
set(version_header "${NOX_ROOT}/dcpp/core/version-number.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_header}")
add_custom_target(nox_revision
    COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/cmake/generate.py" revision
        "${NOX_ROOT}" "${generated}/version-rev-id.inc"
    BYPRODUCTS "${generated}/version-rev-id.inc"
    VERBATIM)

# The version is built apart from the core, so that a new number recompiles one file. The build number comes
# from build-number.txt, the counter the Windows (SCons) build uses too, and the two builds number one sequence.
# Every build of a program takes the next number, as it does on Windows. The test programs reuse the current
# one, so building them does not renumber anything or relink the programs.
function(nox_version name mode)
    set(directory "${generated}/${name}")
    file(MAKE_DIRECTORY "${directory}")
    # Only this copy of version.cpp sees its own version-build.inc (quoted includes look next to the file first).
    configure_file("${NOX_ROOT}/dcpp/core/version.cpp" "${directory}/version.cpp" COPYONLY)
    if(mode STREQUAL "reuse")
        set(options --reuse)
    else()
        set(options "")
    endif()
    add_custom_target(${name}_number
        COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/cmake/generate.py" build-number ${options}
            "${NOX_ROOT}" "${directory}/version-build.inc"
        BYPRODUCTS "${directory}/version-build.inc"
        VERBATIM)
    add_library(${name} OBJECT "${directory}/version.cpp")
    add_dependencies(${name} ${name}_number nox_revision)
    target_compile_definitions(${name} PRIVATE BUILDING_DCPP=1 NO_VIZ _REENTRANT)
    target_include_directories(${name} PRIVATE "${directory}" "${generated}" "${NOX_ROOT}" "${NOX_ROOT}/dcpp")
endfunction()
nox_version(nox_version_app next)
nox_version(nox_version_plain reuse)

file(GLOB_RECURSE core_sources CONFIGURE_DEPENDS "${NOX_ROOT}/dcpp/*.cpp")
list(REMOVE_ITEM core_sources "${NOX_ROOT}/dcpp/core/version.cpp")
add_library(nox_core STATIC ${core_sources})
target_compile_definitions(nox_core PRIVATE BUILDING_DCPP=1 NO_VIZ)
target_compile_definitions(nox_core PUBLIC _REENTRANT)
target_compile_options(nox_core PRIVATE -Wall -Wextra -Wno-missing-field-initializers
    -Wno-unknown-pragmas -Wno-unused-parameter)
target_include_directories(nox_core PUBLIC "${NOX_ROOT}")
target_include_directories(nox_core PRIVATE "${NOX_ROOT}/dcpp")
# stdinc.h is the precompiled header. Without HAS_PCH it includes nothing, and files that rely on it for
# <cstring> and the like (Socket.cpp) get those headers only through windows.h on Windows.
option(NOX_PCH "Precompile the core's standard headers" ON)
if(NOX_PCH)
    target_compile_definitions(nox_core PRIVATE HAS_PCH)
    target_precompile_headers(nox_core PRIVATE "${NOX_ROOT}/dcpp/stdinc.h")
endif()
target_link_libraries(nox_core PUBLIC nox_zlib nox_zstd nox_sqlite nox_bzip2 nox_maxminddb nox_md4c
    nox_miniupnpc nox_natpmp OpenSSL::SSL OpenSSL::Crypto Threads::Threads ${CMAKE_DL_LIBS})

# --- programs -------------------------------------------------------------------------------------

# Starts the core on a scratch profile, loads it and shuts it down: proof that it links and runs.
add_executable(nox-core-probe tests/probe.cpp $<TARGET_OBJECTS:nox_version_plain>)
target_link_libraries(nox-core-probe PRIVATE nox_core)

# The core without windows; the web server and its browser UI are how it is used.
add_executable(noxdcppd noxdcppd.cpp $<TARGET_OBJECTS:nox_version_app>)
target_link_libraries(noxdcppd PRIVATE nox_core)
# The browser UI sits where an installation puts it (<prefix>/share/noxdcpp/web-resources), and the program
# looks for it relative to itself, so it runs from the build directory as it does when installed.
add_custom_target(nox_web_resources ALL
    COMMAND "${CMAKE_COMMAND}" -E remove_directory "${CMAKE_BINARY_DIR}/share/noxdcpp/web-resources"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${NOX_ROOT}/web-resources" "${CMAKE_BINARY_DIR}/share/noxdcpp/web-resources"
    COMMENT "Copying the browser UI")
add_dependencies(noxdcppd nox_web_resources)

# The files that come with the program (themes, icon packs, emoticon packs) sit next to the browser UI in the same way.
set(NOX_DATA_FOLDERS Themes IconPacks Emoticons)
add_custom_target(nox_data_files ALL COMMENT "Copying the themes and packs")
foreach(data_folder IN LISTS NOX_DATA_FOLDERS)
    add_custom_command(TARGET nox_data_files POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E remove_directory "${CMAKE_BINARY_DIR}/share/noxdcpp/${data_folder}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${NOX_ROOT}/${data_folder}" "${CMAKE_BINARY_DIR}/share/noxdcpp/${data_folder}")
endforeach()

# The translations of the Windows program and of the core, for both programs, there as well.
file(GLOB catalog_sources CONFIGURE_DEPENDS "${NOX_ROOT}/win32/po/*.po" "${NOX_ROOT}/dcpp/po/*.po")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/catalogs.stamp"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen-catalogs.py" "${CMAKE_BINARY_DIR}/share/noxdcpp/locale" "${NOX_ROOT}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_BINARY_DIR}/catalogs.stamp"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen-catalogs.py" ${catalog_sources}
    COMMENT "Making the translations from win32/po and dcpp/po")
add_custom_target(nox_catalogs ALL DEPENDS "${CMAKE_BINARY_DIR}/catalogs.stamp")
add_dependencies(noxdcppd nox_catalogs)

include(GNUInstallDirs)
# The desktop interface, when Qt 6 is installed.
option(NOX_QT "Build the Qt 6 desktop interface (nox-qt) when Qt 6 Widgets is installed" ON)
if(NOX_QT)
    add_subdirectory(ui)
endif()

# A systemd unit for a user's own daemon: systemctl --user enable --now noxdcppd
configure_file(noxdcppd.service.in "${CMAKE_BINARY_DIR}/noxdcppd.service" @ONLY)
install(TARGETS noxdcppd RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(DIRECTORY "${NOX_ROOT}/web-resources" DESTINATION "${CMAKE_INSTALL_DATADIR}/noxdcpp")
foreach(data_folder IN LISTS NOX_DATA_FOLDERS)
    install(DIRECTORY "${NOX_ROOT}/${data_folder}" DESTINATION "${CMAKE_INSTALL_DATADIR}/noxdcpp")
endforeach()
install(DIRECTORY "${CMAKE_BINARY_DIR}/share/noxdcpp/locale" DESTINATION "${CMAKE_INSTALL_DATADIR}/noxdcpp")
# systemd looks for user units in <prefix>/lib/systemd/user, whatever multiarch name GNUInstallDirs gives the libraries.
install(FILES "${CMAKE_BINARY_DIR}/noxdcppd.service" DESTINATION "lib/systemd/user")
# What a package carries as documentation: the licenses, and the change log (compressed, as Debian wants it). Debian has the
# licenses with the documentation, the first one under a name it prescribes; other distributions have a folder for them.
set(NOX_DOCDIR "${CMAKE_INSTALL_DATADIR}/doc/noxdcpp")
set(NOX_LICENSEDIR "" CACHE STRING "Where the licenses are installed (relative to the prefix); with the documentation when empty")
file(ARCHIVE_CREATE OUTPUT "${CMAKE_BINARY_DIR}/changelog.gz" PATHS "${NOX_ROOT}/changelog-bfe.txt" FORMAT raw COMPRESSION GZip)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${NOX_ROOT}/changelog-bfe.txt")
if(NOX_LICENSEDIR)
    install(FILES "${NOX_ROOT}/COPYING.TXT" "${NOX_ROOT}/License.txt" "${NOX_ROOT}/ThirdPartyLicenses.txt" DESTINATION "${NOX_LICENSEDIR}")
else()
    install(FILES "${NOX_ROOT}/COPYING.TXT" DESTINATION "${NOX_DOCDIR}" RENAME copyright)
    install(FILES "${NOX_ROOT}/License.txt" "${NOX_ROOT}/ThirdPartyLicenses.txt" DESTINATION "${NOX_DOCDIR}")
endif()
install(FILES "${CMAKE_BINARY_DIR}/changelog.gz" DESTINATION "${NOX_DOCDIR}")

# --- tests ----------------------------------------------------------------------------------------

# The core-critical GoogleTest suite, the same files the Windows build runs (test/dcpp/opt-in.txt names the
# ones left out of the default run). Run it with: ctest --test-dir ~/nox-build --output-on-failure
if(NOX_TESTS)
    enable_testing()
    set(tests_dir "${NOX_ROOT}/test")

    add_library(nox_gtest STATIC "${tests_dir}/googletest/gtest-all.cpp" tests/gtest_main.cpp)
    target_compile_options(nox_gtest PRIVATE -w)
    target_include_directories(nox_gtest PUBLIC "${tests_dir}/googletest/include" "${tests_dir}/support"
        PRIVATE "${tests_dir}/googletest")
    target_link_libraries(nox_gtest PUBLIC Threads::Threads)

    set(opt_in_list "${tests_dir}/dcpp/opt-in.txt")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${opt_in_list}")
    file(STRINGS "${opt_in_list}" opt_in_names REGEX "^[ \t]*[A-Za-z0-9_]+[ \t]*$")
    list(TRANSFORM opt_in_names STRIP)
    file(GLOB test_sources CONFIGURE_DEPENDS "${tests_dir}/dcpp/test*.cpp")
    foreach(name IN LISTS opt_in_names)
        list(REMOVE_ITEM test_sources "${tests_dir}/dcpp/${name}.cpp")
    endforeach()
    add_executable(nox_core_tests ${test_sources} $<TARGET_OBJECTS:nox_version_plain>)
    target_link_libraries(nox_core_tests PRIVATE nox_core nox_gtest)

    # The tests find their input files relative to the repository root. Mirror only the inputs, so that
    # what the tests write never lands in the source tree.
    set(workspace "${CMAKE_BINARY_DIR}/test/runtime")
    file(GLOB_RECURSE fixture_files CONFIGURE_DEPENDS "${tests_dir}/dcpp/data/*"
        "${NOX_ROOT}/Themes/*.xml" "${NOX_ROOT}/Emoticons/*.dcemo")
    list(FILTER fixture_files EXCLUDE REGEX "/data/out/")
    file(MAKE_DIRECTORY "${workspace}/test/dcpp/data/out" "${workspace}/build")
    foreach(fixture IN LISTS fixture_files)
        file(RELATIVE_PATH relative "${NOX_ROOT}" "${fixture}")
        configure_file("${fixture}" "${workspace}/${relative}" COPYONLY)
    endforeach()
    add_test(NAME core COMMAND nox_core_tests --gtest_fail_if_no_test_linked WORKING_DIRECTORY "${workspace}")
    set_tests_properties(core PROPERTIES TIMEOUT 900)

    # What plugins are tried with: the SDK's Hello example, built the way a plugin author builds it (a module that exports only
    # the three dcapi2_plugin_ functions). Where it is used: the self-test of nox-qt installs it as a package, and the extended
    # core tests load it as a library.
    set(hello_source "${NOX_ROOT}/sdk/dcapi2/examples/hello")
    function(nox_plugin_module target output_name output_dir)
        add_library(${target} MODULE ${ARGN})
        target_include_directories(${target} PRIVATE "${NOX_ROOT}/sdk/dcapi2/include" "${NOX_ROOT}/dcpp/plugins")
        set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME "${output_name}" LIBRARY_OUTPUT_DIRECTORY "${output_dir}"
            CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endfunction()

    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
            set(dcext2_platform elf-x64)
        elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
            set(dcext2_platform elf-arm64)
        endif()
        if(dcext2_platform)
            nox_plugin_module(nox_test_hello hello "${CMAKE_BINARY_DIR}/test/plugin" "${hello_source}/hello.cpp")
            set(hello_package "${CMAKE_BINARY_DIR}/test/hello.dcext2")
            add_custom_command(OUTPUT "${hello_package}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/test"
                COMMAND "${Python3_EXECUTABLE}" "${NOX_ROOT}/sdk/dcapi2/tools/dcext2-pack.py" --manifest "${hello_source}/info.xml"
                    --binary "${dcext2_platform}=$<TARGET_FILE:nox_test_hello>" -o "${hello_package}"
                DEPENDS nox_test_hello "${hello_source}/info.xml" "${NOX_ROOT}/sdk/dcapi2/tools/dcext2-pack.py" VERBATIM
                COMMENT "Packing the example plugin of the SDK")
            add_custom_target(nox_test_plugin ALL DEPENDS "${hello_package}")
        endif()
    endif()

    # The tests that test/dcpp/opt-in.txt leaves out of the default run (plugins, text formatting, country lookups, the web API, ...):
    # configure with -DNOX_TESTS_EXTENDED=ON, then run ctest -R core-extended.
    option(NOX_TESTS_EXTENDED "Also build and run the core tests that test/dcpp/opt-in.txt leaves out of the default run" OFF)
    if(NOX_TESTS_EXTENDED)
        set(extended_sources "")
        foreach(name IN LISTS opt_in_names)
            list(APPEND extended_sources "${tests_dir}/dcpp/${name}.cpp")
        endforeach()
        # Four of them are written for Windows only so far, so they are left out here: testchatformat uses RGB(), the last tests of
        # testwebapi sit outside its #ifdef _WIN32, and testdisplaytext and teststatstemplate expect Windows paths (C:\Downloads\).
        list(REMOVE_ITEM extended_sources "${tests_dir}/dcpp/testchatformat.cpp" "${tests_dir}/dcpp/testwebapi.cpp"
            "${tests_dir}/dcpp/testdisplaytext.cpp" "${tests_dir}/dcpp/teststatstemplate.cpp")
        set(extended_dir "${CMAKE_BINARY_DIR}/test/extended")
        add_executable(nox_core_extended_tests ${extended_sources} $<TARGET_OBJECTS:nox_version_plain>)
        target_link_libraries(nox_core_extended_tests PRIVATE nox_core nox_gtest)
        # The SDK's C++ wrapper is tested with the host it is written for.
        target_include_directories(nox_core_extended_tests PRIVATE "${NOX_ROOT}/sdk/dcapi2/include" "${NOX_ROOT}/dcpp/plugins")
        set_target_properties(nox_core_extended_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${extended_dir}")
        # The libraries the tests load sit next to the program: the fixture that misbehaves on request, and the SDK's example.
        nox_plugin_module(nox_plugin_fixture plugin-dcapi2-fixture "${extended_dir}" "${tests_dir}/dcpp/plugin-dcapi2-fixture.cpp")
        target_include_directories(nox_plugin_fixture PRIVATE "${NOX_ROOT}")     # the fixture includes <dcpp/plugins/dcapi2.h>
        nox_plugin_module(nox_plugin_sdk_hello dcapi2-sdk-hello "${extended_dir}" "${hello_source}/hello.cpp")
        add_custom_command(TARGET nox_plugin_sdk_hello POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${hello_source}/info.xml" "${extended_dir}/dcapi2-sdk-hello.info.xml" VERBATIM)
        add_dependencies(nox_core_extended_tests nox_plugin_fixture nox_plugin_sdk_hello)
        add_test(NAME core-extended COMMAND nox_core_extended_tests --gtest_fail_if_no_test_linked WORKING_DIRECTORY "${workspace}")
        set_tests_properties(core-extended PROPERTIES TIMEOUT 1800)
    endif()

    # The daemon on a scratch profile against a fake NMDC hub: accounts, web UI, hub chat, restart, shutdown.
    if(Python3_Interpreter_FOUND)
        add_test(NAME daemon COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/daemon_smoke.py"
            --daemon "$<TARGET_FILE:noxdcppd>")
        set_tests_properties(daemon PROPERTIES TIMEOUT 600)
        # The Qt interface without a display (Qt's offscreen platform), against the same fake hub.
        if(TARGET nox-qt)
            add_test(NAME ui COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_smoke.py"
                --ui "$<TARGET_FILE:nox-qt>" --plugin "${CMAKE_BINARY_DIR}/test/hello.dcext2")
            set_tests_properties(ui PROPERTIES TIMEOUT 300)
            # The RTF... button of the chats against a fake ADC hub that takes RTF0 (and one that does not).
            add_test(NAME rtf COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rtf_trial.py"
                --ui "$<TARGET_FILE:nox-qt>")
            set_tests_properties(rtf PROPERTIES TIMEOUT 300)
        endif()
    endif()
endif()

# --- the Debian package -----------------------------------------------------------------------------
# linux/tools/package-deb.sh builds it (cpack -G DEB), from a build configured with -DCMAKE_INSTALL_PREFIX=/usr.
include(packaging.cmake)
