# Copyright (C) 2026 iceman50
#
# What everything is compiled and linked with: the target nox_options.
add_library(nox_options INTERFACE)
target_include_directories(nox_options INTERFACE "${NOX_ROOT}")
target_compile_definitions(nox_options INTERFACE _REENTRANT NO_VIZ)
# No folder of the build machine in the programs, nor in their crash logs ("ui/MainWindow.cpp" is what helps there).
target_compile_options(nox_options INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-ffile-prefix-map=${NOX_ROOT}/=>")
# The warnings for what is written here; the libraries of others are built without any.
set(NOX_WARNINGS -Wall -Wextra -Wno-missing-field-initializers -Wno-unknown-pragmas -Wno-unused-parameter)

if(WIN32)
    if(NOT MINGW OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "The Windows program is built with MinGW-w64 for x64: see scripts/get-toolchain.py")
    endif()
    # With the other variant of the compiler ("posix", with winpthreads) the memory of thread_local objects is freed before their
    # destructors run when a std::thread ends, and the program crashes now and then.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -v ERROR_VARIABLE compiler_says OUTPUT_QUIET)
        if(NOT compiler_says MATCHES "Thread model: win32")
            message(FATAL_ERROR "The program needs the MinGW-w64 GCC with the threads of Windows (win32): see scripts/get-toolchain.py")
        endif()
    endif()
    set(NOX_CPU "nehalem" CACHE STRING "The oldest processor the program is for (nehalem, x86-64-v2, x86-64-v3)")
    # (Windows 10 is the oldest one that Qt 6 runs on.)
    target_compile_definitions(nox_options INTERFACE
        _WIN32_WINNT=0x0A00 WINVER=0x0A00 _WIN32_IE=0x0A00 NOMINMAX STRICT WIN32_LEAN_AND_MEAN UNICODE _UNICODE
        CASESENSITIVITYDEFAULT_YES ZLIB_WINAPI "$<$<CONFIG:Debug>:_DEBUG>")
    # Of the debug information what a crash log needs, the functions and the lines: with all of it the file is 770 MB, and the program
    # has to read it when it crashes. (A build for a debugger has everything.)
    target_compile_options(nox_options INTERFACE
        "$<$<COMPILE_LANGUAGE:C,CXX>:-gdwarf-5;-fexceptions;-pipe;-mthreads;-march=${NOX_CPU};-mtune=generic>"
        "$<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Debug>>:-Og>"
        "$<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Release>>:-g1>")
    target_link_options(nox_options INTERFACE -mthreads -gdwarf-5 -Wl,--enable-runtime-pseudo-reloc,--no-undefined,--nxcompat,--dynamicbase)
    target_link_libraries(nox_options INTERFACE user32 shell32 advapi32)
    if(NOX_CHECKS)
        # A wrong use of memory ends the program. After something undefined it goes on, unless UBSAN_OPTIONS=halt_on_error=1. (The hash
        # of the core, Tiger, reads words that are not aligned, which x64 allows. And Clang says that it is GCC 4.2, which
        # dcpp/core/header/compiler.h finds too old.)
        set(sanitizers "-fsanitize=address,undefined;-fno-sanitize=alignment,vptr,function;-fno-omit-frame-pointer")
        target_compile_options(nox_options INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:${sanitizers};-O1;-fgnuc-version=9.2;-Wno-unused-command-line-argument>")
        target_compile_definitions(nox_options INTERFACE NOX_CHECKS)
        target_link_options(nox_options INTERFACE ${sanitizers})
    else()
        target_link_options(nox_options INTERFACE -static)
    endif()
    # On the stack, on the functions of the C library, on the containers of the C++ library, and against variables without a value. The
    # sanitizers have their own checks, which these are in the way of.
    if(NOX_HARDENING AND NOT NOX_CHECKS)
        target_compile_options(nox_options INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-fstack-protector-strong;-ftrivial-auto-var-init=zero>")
        target_compile_definitions(nox_options INTERFACE "$<$<CONFIG:Release>:_FORTIFY_SOURCE=2>" _GLIBCXX_ASSERTIONS)
    endif()
    # (Nor the folders of the compiler and of Qt.)
    cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH compiler_folder)
    cmake_path(GET compiler_folder PARENT_PATH compiler_folder)
    cmake_path(GET compiler_folder PARENT_PATH tools_folder)
    target_compile_options(nox_options INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-ffile-prefix-map=${tools_folder}/=;-ffile-prefix-map=${compiler_folder}/=mingw/>")
else()
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    # At no fixed address, with guards on the stack and on the functions of the C library, and with the tables of the linker read-only
    # once the program runs. The sanitizers have their own checks, which these are in the way of.
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    if(NOX_HARDENING AND NOT "${CMAKE_CXX_FLAGS} ${CMAKE_EXE_LINKER_FLAGS}" MATCHES "-fsanitize")
        include(CheckPIESupported)
        check_pie_supported(LANGUAGES C CXX)
        add_compile_options(-fstack-protector-strong -fstack-clash-protection)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|i[3-6]86)$")
            add_compile_options(-fcf-protection)
        endif()
        if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
            add_compile_options(-U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3)
        endif()
        add_link_options(LINKER:-z,relro,-z,now)
    endif()
    # Only the libraries that are used (Qt's targets bring those of OpenGL along).
    add_link_options(LINKER:--as-needed)
endif()
