# Copyright (C) 2026 iceman50
#
# The libraries whose sources are in the repository, and OpenSSL.

# nox_c_library(<name> <folder> [RECURSE] [EXCLUDE <file>...]): the C files of a folder as a library.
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
    target_link_libraries(${name} PRIVATE nox_options)
    target_compile_options(${name} PRIVATE -w)
    target_include_directories(${name} PUBLIC "${NOX_ROOT}/${directory}")
endfunction()

if(WIN32)
    nox_c_library(nox_zlib zlib)
else()
    nox_c_library(nox_zlib zlib EXCLUDE iowin32.c)
    # The shipped zconf.h is the unconfigured one; ./configure would have set these two. Public, so that the headers mean the same to
    # the core as they do to the library.
    target_compile_definitions(nox_zlib PUBLIC HAVE_UNISTD_H=1 HAVE_STDARG_H=1)
endif()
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

nox_c_library(nox_bzip2 bzip2)
nox_c_library(nox_maxminddb maxminddb)
target_compile_definitions(nox_maxminddb PRIVATE PACKAGE_VERSION="1.14.1")
nox_c_library(nox_md4c md4c)

# The core includes <miniupnpc/...> and <natpmp/...> through the root of the repository. Exporting these folders would make
# miniupnpc's text file named "version" shadow C++'s <version>.
nox_c_library(nox_miniupnpc miniupnpc)
set_property(TARGET nox_miniupnpc PROPERTY INTERFACE_INCLUDE_DIRECTORIES "")
if(WIN32)
    nox_c_library(nox_natpmp natpmp)
    target_compile_definitions(nox_miniupnpc PRIVATE MINIUPNP_STATICLIB WIN32)
    target_compile_definitions(nox_natpmp PRIVATE "errno=WSAGetLastError()" STATICLIB NATPMP_STATICLIB WIN32)
else()
    nox_c_library(nox_natpmp natpmp EXCLUDE wingettimeofday.c)
    target_compile_definitions(nox_miniupnpc PRIVATE MINIUPNP_STATICLIB MINIUPNPC_SET_SOCKET_TIMEOUT _DEFAULT_SOURCE)
    target_compile_definitions(nox_natpmp PRIVATE STATICLIB NATPMP_STATICLIB)
endif()
set_property(TARGET nox_natpmp PROPERTY INTERFACE_INCLUDE_DIRECTORIES "")

if(WIN32)
    # The translations, which are part of the C library of Linux.
    # Where they are looked for until the program says where its own are. (An empty name stands for the current folder, which can be
    # the one a link or a file was opened from, with whatever was unpacked there. In this one only administrators can make anything.)
    set(intl_place "C:/Windows/System32/noxdcpp")
    set(intl_root "${NOX_ROOT}/intl/modern")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${intl_root}/sources.txt")
    file(STRINGS "${intl_root}/sources.txt" intl_sources REGEX "^[^#].+")
    list(TRANSFORM intl_sources PREPEND "${intl_root}/")
    add_library(nox_intl STATIC ${intl_sources})
    target_include_directories(nox_intl BEFORE PRIVATE "${intl_root}" "${intl_root}/gnulib-lib")
    target_compile_definitions(nox_intl PRIVATE HAVE_CONFIG_H BUILDING_LIBINTL BUILDING_LIBRARY
        __USE_MINGW_ANSI_STDIO=0 LOCALEDIR="${intl_place}" LIBDIR="")
    target_link_libraries(nox_intl PRIVATE nox_options)
    # It calls Windows by the names without A or W, and means the ones for char.
    target_compile_options(nox_intl PRIVATE -w -UUNICODE -U_UNICODE)
    target_include_directories(nox_intl INTERFACE "${NOX_ROOT}/intl")

    # What reads the debug information of the program, for the log of a crash.
    nox_c_library(nox_dwarf dwarf)
    target_compile_definitions(nox_dwarf PRIVATE WIN32 SHT_RELA=4 LIBDWARF_STATIC)
    target_link_libraries(nox_dwarf PUBLIC nox_zlib)

    # OpenSSL as scripts/build-libraries.py makes it. It is named, never searched for: another one on this computer would be taken otherwise.
    set(NOX_OPENSSL_ROOT "" CACHE PATH "The folder with the headers and the libraries of OpenSSL")
    foreach(component IN ITEMS ssl crypto)
        set(library "${NOX_OPENSSL_ROOT}/lib/x64/lib${component}.a")
        if(NOT EXISTS "${library}")
            message(FATAL_ERROR "Missing OpenSSL library: ${library}")
        endif()
        add_library(nox_openssl_${component} UNKNOWN IMPORTED)
        set_target_properties(nox_openssl_${component} PROPERTIES IMPORTED_LOCATION "${library}"
            INTERFACE_INCLUDE_DIRECTORIES "${NOX_OPENSSL_ROOT}/include")
    endforeach()
    target_link_libraries(nox_openssl_ssl INTERFACE nox_openssl_crypto)
    target_link_libraries(nox_openssl_crypto INTERFACE bcrypt crypt32 ws2_32)
    set(system_libraries nox_intl nox_openssl_ssl gdi32 iphlpapi normaliz ole32 ws2_32)
else()
    target_link_libraries(nox_sqlite PUBLIC Threads::Threads m)
    # The OpenSSL of the distribution, which it keeps up to date: 3.0 or later, 4 as well.
    find_package(OpenSSL 3.0 REQUIRED)
    set(system_libraries OpenSSL::SSL OpenSSL::Crypto Threads::Threads ${CMAKE_DL_LIBS})
endif()
set(NOX_LIBRARIES nox_zlib nox_zstd nox_sqlite nox_bzip2 nox_maxminddb nox_md4c nox_miniupnpc nox_natpmp ${system_libraries})
