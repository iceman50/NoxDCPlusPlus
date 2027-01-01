# Copyright (C) 2026 iceman50
#
# The tests of the core and of the libraries. The target "tests" builds them; build.py test builds and runs them (ctest does, too, one
# after the other). The ones of the programs are in test/programs: they start the program and look at what it does.
add_custom_target(tests)
set(tests_dir "${CMAKE_BINARY_DIR}/test")

# The tests find their files by paths relative to the root of the repository. Only what they read is put into a folder like it, so
# nothing they write gets into the sources.
set(workspace "${tests_dir}/runtime")
file(GLOB_RECURSE fixture_files CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/dcpp/data/*" "${NOX_ROOT}/Themes/*.xml" "${NOX_ROOT}/Emoticons/*.dcemo")
list(FILTER fixture_files EXCLUDE REGEX "/data/out/")
file(MAKE_DIRECTORY "${workspace}/test/dcpp/data/out" "${workspace}/build")
foreach(fixture IN LISTS fixture_files)
    file(RELATIVE_PATH relative "${NOX_ROOT}" "${fixture}")
    configure_file("${fixture}" "${workspace}/${relative}" COPYONLY)
endforeach()

add_library(nox_gtest STATIC EXCLUDE_FROM_ALL googletest/gtest-all.cpp support/main.cpp)
target_link_libraries(nox_gtest PUBLIC nox_options)
target_compile_options(nox_gtest PRIVATE -w)
target_include_directories(nox_gtest PUBLIC googletest/include support PRIVATE googletest)
if(NOT WIN32)
    target_link_libraries(nox_gtest PUBLIC Threads::Threads)
endif()

# nox_test_program(<name> <source>...): a program that is built with the target "tests".
function(nox_test_program name)
    add_executable(${name} EXCLUDE_FROM_ALL ${ARGN})
    target_compile_options(${name} PRIVATE ${NOX_WARNINGS})
    target_link_libraries(${name} PRIVATE nox_options)
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${tests_dir}")
    add_dependencies(tests ${name})
endfunction()

# --- the core -------------------------------------------------------------------------------------

# opt-in.txt names the tests that are not in the usual run.
set(opt_in_list "${CMAKE_CURRENT_SOURCE_DIR}/dcpp/opt-in.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${opt_in_list}")
file(STRINGS "${opt_in_list}" opt_in_names REGEX "^[ \t]*[A-Za-z0-9_]+[ \t]*$")
list(TRANSFORM opt_in_names STRIP)
file(GLOB core_test_sources CONFIGURE_DEPENDS dcpp/test*.cpp)
set(extended_test_sources "")
foreach(name IN LISTS opt_in_names)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/dcpp/${name}.cpp")
    if(NOT EXISTS "${source}")
        message(FATAL_ERROR "dcpp/opt-in.txt names a missing test: ${name}")
    endif()
    list(REMOVE_ITEM core_test_sources "${source}")
    list(APPEND extended_test_sources "${source}")
endforeach()
if(NOT WIN32)
    # Written for Windows only so far: testchatformat uses RGB(), the last tests of testwebapi sit outside its #ifdef _WIN32, and
    # testdisplaytext and teststatstemplate expect Windows paths (C:\Downloads\).
    foreach(name IN ITEMS testchatformat testwebapi testdisplaytext teststatstemplate)
        list(REMOVE_ITEM extended_test_sources "${CMAKE_CURRENT_SOURCE_DIR}/dcpp/${name}.cpp")
    endforeach()
endif()

# (The core comes without the version: each program has one of its own.)
nox_test_program(core_tests ${core_test_sources} $<TARGET_OBJECTS:nox_version_plain>)
target_link_libraries(core_tests PRIVATE nox_core nox_gtest)
nox_test_program(core_extended_tests ${extended_test_sources} $<TARGET_OBJECTS:nox_version_plain>)
target_link_libraries(core_extended_tests PRIVATE nox_core nox_gtest)
# The SDK's C++ wrapper is tested with the host it is written for; it finds dcapi2.h in the core.
target_include_directories(core_extended_tests PRIVATE "${NOX_ROOT}/sdk/dcapi2/include" "${NOX_ROOT}/dcpp/plugins")
foreach(name IN ITEMS core_tests core_extended_tests)
    add_test(NAME ${name} COMMAND ${name} --gtest_fail_if_no_test_linked WORKING_DIRECTORY "${workspace}")
    set_tests_properties(${name} PROPERTIES TIMEOUT 1800 RUN_SERIAL TRUE)
endforeach()

# What measures how fast something is; no part of the tests.
file(GLOB benchmark_sources CONFIGURE_DEPENDS dcpp/benchmarks/*.cpp)
add_executable(core_benchmarks EXCLUDE_FROM_ALL ${benchmark_sources} $<TARGET_OBJECTS:nox_version_plain>)
target_link_libraries(core_benchmarks PRIVATE nox_core nox_gtest)
set_target_properties(core_benchmarks PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${tests_dir}")

# --- plugins --------------------------------------------------------------------------------------

# A plugin is built here the way its author builds it: a module that exports only the three dcapi2_plugin_ functions.
function(nox_plugin_module name output)
    add_library(${name} MODULE EXCLUDE_FROM_ALL ${ARGN})
    target_include_directories(${name} PRIVATE "${NOX_ROOT}/sdk/dcapi2/include" "${NOX_ROOT}/dcpp/plugins")
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(${name} PROPERTIES PREFIX "" OUTPUT_NAME "${output}" LIBRARY_OUTPUT_DIRECTORY "${tests_dir}"
        CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    if(MINGW AND NOT NOX_CHECKS)
        target_link_options(${name} PRIVATE -static -s)
    endif()
endfunction()

# The libraries that the tests of the core load are next to them: one that misbehaves on request, and the SDK's example.
nox_plugin_module(nox_plugin_fixture plugin-dcapi2-fixture dcpp/plugin-dcapi2-fixture.cpp)
target_include_directories(nox_plugin_fixture PRIVATE "${NOX_ROOT}")     # it includes <dcpp/plugins/dcapi2.h>
set(hello_source "${NOX_ROOT}/sdk/dcapi2/examples/hello")
nox_plugin_module(nox_plugin_hello dcapi2-sdk-hello "${hello_source}/hello.cpp")
add_custom_command(TARGET nox_plugin_hello POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${hello_source}/info.xml" "${tests_dir}/dcapi2-sdk-hello.info.xml" VERBATIM)
add_dependencies(core_tests nox_plugin_fixture)
add_dependencies(core_extended_tests nox_plugin_fixture nox_plugin_hello)

# The example as a package, for the self-test of the interface.
if(WIN32)
    set(plugin_platform pe-x64)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set(plugin_platform elf-x64)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    set(plugin_platform elf-arm64)
endif()
if(plugin_platform)
    set(hello_package "${tests_dir}/hello.dcext2")
    add_custom_command(OUTPUT "${hello_package}"
        COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/sdk/dcapi2/tools/dcext2-pack.py" --manifest "${hello_source}/info.xml"
            --binary "${plugin_platform}=$<TARGET_FILE:nox_plugin_hello>" -o "${hello_package}"
        DEPENDS nox_plugin_hello "${hello_source}/info.xml" "${NOX_ROOT}/sdk/dcapi2/tools/dcext2-pack.py" VERBATIM
        COMMENT "Packing the example plugin of the SDK")
    add_custom_target(nox_test_plugin ALL DEPENDS "${hello_package}")
endif()

# --- the libraries --------------------------------------------------------------------------------

foreach(name IN ITEMS example minigzip)
    nox_test_program(zlib_${name} zlib/${name}.c)
    target_link_libraries(zlib_${name} PRIVATE nox_zlib)
    target_compile_options(zlib_${name} PRIVATE -w)
    add_test(NAME zlib_${name} COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/zlib/run.py" ${name} "$<TARGET_FILE:zlib_${name}>")
endforeach()
if(WIN32)
    file(GLOB dwarf_sources CONFIGURE_DEPENDS dwarf/test*.cpp)
    nox_test_program(dwarf_tests ${dwarf_sources})
    target_link_libraries(dwarf_tests PRIVATE nox_gtest nox_dwarf imagehlp)
    # (It reads its own debug information from a file like the one beside the program.)
    add_custom_command(OUTPUT "${tests_dir}/dwarf_tests.pdb"
        COMMAND "${CMAKE_OBJCOPY}" --only-keep-debug "$<TARGET_FILE:dwarf_tests>" "${tests_dir}/dwarf_tests.pdb"
        DEPENDS dwarf_tests VERBATIM)
    add_custom_target(dwarf_test_symbols DEPENDS "${tests_dir}/dwarf_tests.pdb")
    add_dependencies(tests dwarf_test_symbols)
    add_test(NAME dwarf_tests COMMAND dwarf_tests --gtest_fail_if_no_test_linked WORKING_DIRECTORY "${workspace}")
endif()
