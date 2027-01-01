# Copyright (C) 2026 iceman50
#
# The interface in Qt 6 Widgets, with the core in the same process: NoxDCPlusPlus.exe on Windows and noxdcpp on Linux (the target is
# noxdcpp on both). win/ and linux/ have what is different: the place of the profile, the other copies of the program, the end of
# the session, crashes, the registry or the files of the desktop. Their files have the same headers, which are in this folder.
#
# On Linux it is built when Qt 6 is installed (Debian: qt6-base-dev); otherwise the daemon is the only program.
if(WIN32)
    find_package(Qt6 6.12 COMPONENTS Widgets Network REQUIRED)
else()
    find_package(Qt6 6.2 COMPONENTS Widgets Network DBus QUIET)
    if(NOT Qt6_FOUND)
        message(STATUS "Qt 6 Widgets, Network and DBus not found (qt6-base-dev): noxdcpp, the desktop interface, is not built")
        return()
    endif()
endif()
message(STATUS "Qt ${Qt6_VERSION} found: building the desktop interface")

# The program was called nox-qt on Linux once: that one goes from the build folder, and from where this one is installed.
file(REMOVE "${CMAKE_BINARY_DIR}/bin/nox-qt")
file(REMOVE_RECURSE "${CMAKE_CURRENT_BINARY_DIR}/nox-qt_autogen" "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/nox-qt.dir" "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/nox-qt_autogen.dir")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# The help of the settings' fields, made from the help pages. help/linux has the texts that are not the same on Linux.
file(GLOB help_pages CONFIGURE_DEPENDS "${NOX_ROOT}/help/*.html")
set(help_folders "${NOX_ROOT}/help")
if(NOT WIN32)
    file(GLOB help_fields CONFIGURE_DEPENDS "${NOX_ROOT}/help/linux/*.html")
    list(APPEND help_folders "${NOX_ROOT}/help/linux")
endif()
set(help_texts "${CMAKE_CURRENT_BINARY_DIR}/HelpTextsData.cpp")
add_custom_command(OUTPUT "${help_texts}"
    COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/cmake/gen-help.py" "${help_texts}" ${help_folders}
    DEPENDS "${NOX_ROOT}/cmake/gen-help.py" ${help_pages} ${help_fields}
    COMMENT "Making the help of the settings from help/*.html")

# The help pages of the Help buttons: help/*.html with their includes done, and what they show.
file(GLOB help_assets CONFIGURE_DEPENDS "${NOX_ROOT}/help/*.inc" "${NOX_ROOT}/help/*.css" "${NOX_ROOT}/help/*.png"
    "${NOX_ROOT}/help/topics.txt" "${NOX_ROOT}/res/*.png" "${NOX_ROOT}/res/*.ico")
set(help_pages_data "${CMAKE_CURRENT_BINARY_DIR}/HelpPagesData.cpp")
add_custom_command(OUTPUT "${help_pages_data}"
    COMMAND "${Python3_EXECUTABLE}" -B "${NOX_ROOT}/cmake/gen-help-pages.py" "${help_pages_data}" "${NOX_ROOT}/help" "${NOX_ROOT}/res"
    DEPENDS "${NOX_ROOT}/cmake/gen-help-pages.py" ${help_pages} ${help_assets}
        "${NOX_ROOT}/CHANGELOG.md" "${NOX_ROOT}/Compile.txt"
    COMMENT "Making the help pages from help/*.html")

# The flags of the countries (res/flags/XX.ico), for the user lists: a resource file made from the folder.
file(GLOB flag_files CONFIGURE_DEPENDS "${NOX_ROOT}/res/flags/*.ico")
set(flags_qrc_text "<RCC>\n\t<qresource prefix=\"/flags\">\n")
foreach(flag_file IN LISTS flag_files)
    get_filename_component(flag_name "${flag_file}" NAME)
    string(APPEND flags_qrc_text "\t\t<file alias=\"${flag_name}\">${flag_file}</file>\n")
endforeach()
string(APPEND flags_qrc_text "\t</qresource>\n</RCC>\n")
set(flags_qrc "${CMAKE_CURRENT_BINARY_DIR}/flags.qrc")
file(CONFIGURE OUTPUT "${flags_qrc}" CONTENT "${flags_qrc_text}" @ONLY NEWLINE_STYLE UNIX)

# Every file of these folders is part of it: the main window and the chats, the windows that are a tab of their own (frames), the
# settings dialog and its pages, what plugins can use of the interface, the look (themes, palette, fonts), and the system.
if(WIN32)
    set(system_folder win)
else()
    set(system_folder linux)
endif()
set(ui_sources "")
foreach(folder IN ITEMS "" /frames /frames/experimental /settings /plugins /theme /${system_folder})
    file(GLOB folder_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}${folder}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}${folder}/*.h")
    list(APPEND ui_sources ${folder_sources})
endforeach()
add_executable(noxdcpp WIN32
    ${ui_sources}
    $<TARGET_OBJECTS:nox_version_app>
    settings/icons.qrc
    "${flags_qrc}"
    "${help_texts}"
    "${help_pages_data}")
# The self-test (--smoke, --smoke-frames, --smoke-settings), which test/programs/ui_smoke.py drives. It is part of the program but
# lives in test/ui, so that the sources of the interface carry no test code. It reaches the windows by their headers in frames/ (the
# other folders are on the include path of the target already).
set(smoke_dir "${NOX_ROOT}/test/ui")
file(GLOB smoke_sources CONFIGURE_DEPENDS "${smoke_dir}/*.cpp")
file(GLOB smoke_headers CONFIGURE_DEPENDS "${smoke_dir}/*.h")
if(WIN32)
    list(APPEND smoke_sources "${smoke_dir}/win/SystemSmoke.cpp")
endif()
target_sources(noxdcpp PRIVATE ${smoke_sources} ${smoke_headers})
# (It is a lot of text and has no need to be fast: with all the optimizing it takes the compiler minutes.)
set_source_files_properties(${smoke_sources} PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/frames" COMPILE_OPTIONS "-O1")
target_include_directories(noxdcpp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/settings" "${CMAKE_CURRENT_SOURCE_DIR}/theme"
    "${smoke_dir}")
target_link_libraries(noxdcpp PRIVATE nox_core Qt6::Widgets Qt6::Network)
# Qt's signals/slots/emit are not keywords here: the core has names of its own that they would take.
target_compile_definitions(noxdcpp PRIVATE QT_NO_KEYWORDS QT_NO_CAST_TO_ASCII)
target_compile_options(noxdcpp PRIVATE ${NOX_WARNINGS})
# The core's hub headers (NmdcHub.h) hide overloads of their base classes; the core itself is built without this warning.
set_source_files_properties(PrivateChats.cpp PROPERTIES COMPILE_OPTIONS "-Wno-overloaded-virtual")
add_dependencies(noxdcpp nox_data)

if(NOT WIN32)
    set_target_properties(noxdcpp PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    target_link_libraries(noxdcpp PRIVATE Qt6::DBus)
    install(TARGETS noxdcpp RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(CODE "
        set(older \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/nox-qt\")
        if(EXISTS \"\${older}\")
            message(STATUS \"Removing: \${older} (the program is called noxdcpp now)\")
            file(REMOVE \"\${older}\")
        endif()")
    return()
endif()

target_link_libraries(noxdcpp PRIVATE nox_dwarf crypt32 dwmapi ole32 psapi shell32 shlwapi uuid winmm wtsapi32)
if(NOT NOX_CHECKS)
    # (win/Platform.cpp. Nothing in the program uses it, so the linker would leave it out.)
    target_link_options(noxdcpp PRIVATE -Wl,-u,_load_config_used)
endif()
# The libraries of Qt are in the program, and so are the plugins it needs: the one for Windows, the one without a screen for the
# self-test, and the formats of pictures.
qt_import_plugins(noxdcpp
    INCLUDE_BY_TYPE platforms Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin
    INCLUDE_BY_TYPE imageformats Qt6::QGifPlugin Qt6::QICOPlugin Qt6::QJpegPlugin
    EXCLUDE_BY_TYPE networkinformation
    EXCLUDE_BY_TYPE styles
    EXCLUDE_BY_TYPE tls)
# The number of the build, which the version of the program file has, changes with every build.
target_sources(noxdcpp PRIVATE win/NoxDCPlusPlus.rc)
set_source_files_properties(win/NoxDCPlusPlus.rc PROPERTIES
    OBJECT_DEPENDS "${generated}/nox_version_app/version-build.inc;${CMAKE_CURRENT_SOURCE_DIR}/win/NoxDCPlusPlus.manifest"
    INCLUDE_DIRECTORIES "${NOX_ROOT};${generated}/nox_version_app")
# The texts of Qt itself (its buttons and dialogs), for the languages the program has.
set(NOX_QT_TRANSLATIONS "" CACHE PATH "The folder with the translations of Qt (qtbase_*.qm)")
file(GLOB language_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/po/*.po")
set(translations_text "<RCC>\n\t<qresource prefix=\"/qt-translations\">\n")
foreach(language_file IN LISTS language_files)
    cmake_path(GET language_file STEM language)
    string(REGEX REPLACE "_.*" "" language_only "${language}")
    foreach(candidate IN ITEMS ${language} ${language_only})
        if(EXISTS "${NOX_QT_TRANSLATIONS}/qtbase_${candidate}.qm")
            string(APPEND translations_text "\t\t<file alias=\"qtbase_${language}.qm\">${NOX_QT_TRANSLATIONS}/qtbase_${candidate}.qm</file>\n")
            break()
        endif()
    endforeach()
endforeach()
# Qt has the folder that it was built in compiled in, and would look for files there (the rules of its log) that anybody could put there on
# another computer. This says that its folder is the one of the program.
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/qt.conf" CONTENT "[Paths]\nPrefix=.\n" @ONLY NEWLINE_STYLE UNIX)
string(APPEND translations_text "\t</qresource>\n\t<qresource prefix=\"/qt/etc\">\n\t\t<file alias=\"qt.conf\">${CMAKE_CURRENT_BINARY_DIR}/qt.conf</file>\n")
string(APPEND translations_text "\t</qresource>\n</RCC>\n")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/translations.qrc" CONTENT "${translations_text}" @ONLY NEWLINE_STYLE UNIX)
target_sources(noxdcpp PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/translations.qrc")

# What is built is in linked/. The program without its debug information goes to bin/, and that beside it (NoxDCPlusPlus.pdb, for the
# crash log), with the files it comes with.
set(program_dir "${CMAKE_BINARY_DIR}/bin")
set_target_properties(noxdcpp PROPERTIES OUTPUT_NAME NoxDCPlusPlus RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/linked")
if(NOX_CHECKS)
    # The one for the checks keeps it, for the reports of the sanitizers, and has the libraries of the ready-made Qt and of the compiler beside it.
    cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH compiler_programs)
    cmake_path(GET compiler_programs PARENT_PATH compiler_root)
    file(GLOB checks_libraries "${compiler_root}/x86_64-w64-mingw32/bin/*.dll")
    set(checks_plugins "${Qt6_DIR}/../../../plugins")
    add_custom_target(application ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${program_dir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:noxdcpp>" "$<TARGET_RUNTIME_DLLS:noxdcpp>" ${checks_libraries} "${compiler_programs}/llvm-symbolizer.exe" "${program_dir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${checks_plugins}/platforms" "${program_dir}/plugins/platforms"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${checks_plugins}/imageformats" "${program_dir}/plugins/imageformats"
        COMMAND_EXPAND_LISTS VERBATIM
        COMMENT "Putting the program and the libraries it needs into ${program_dir}")
    add_dependencies(application noxdcpp)
else()
    set(program_file "${program_dir}/NoxDCPlusPlus.exe")
    set(program_names "${program_dir}/NoxDCPlusPlus.pdb")
    add_custom_command(OUTPUT "${program_file}" "${program_names}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${program_dir}"
        COMMAND "${CMAKE_OBJCOPY}" --only-keep-debug "$<TARGET_FILE:noxdcpp>" "${program_names}"
        COMMAND "${CMAKE_OBJCOPY}" --strip-all "$<TARGET_FILE:noxdcpp>" "${program_file}"
        DEPENDS noxdcpp VERBATIM
        COMMENT "Putting the program into ${program_dir}")
    add_custom_target(application ALL DEPENDS "${program_file}" "${program_names}")
endif()
