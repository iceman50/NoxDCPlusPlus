# Copyright (C) 2026 iceman50
#
# nox-qt, the desktop interface in Qt 6 Widgets, with the core in the same process. On Linux it is built when Qt 6 is
# installed (Debian: qt6-base-dev); otherwise this folder is skipped and the daemon is the only program. On Windows it is what
# cmake/Qt.cmake is for.

if(WIN32)
    find_package(Qt6 6.12 COMPONENTS Widgets Network REQUIRED)
else()
    find_package(Qt6 6.2 COMPONENTS Widgets Network DBus QUIET)
    if(NOT Qt6_FOUND)
        message(STATUS "Qt 6 Widgets, Network and DBus not found (qt6-base-dev): nox-qt, the desktop interface, is not built")
        return()
    endif()
endif()
message(STATUS "Qt ${Qt6_VERSION} found: building nox-qt, the desktop interface")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# The help of the settings' fields, the same texts as those of the Windows program: made from the help pages. linux/help has the
# texts that are not the same on Linux.
file(GLOB help_pages CONFIGURE_DEPENDS "${NOX_ROOT}/help/*.html")
set(help_folders "${NOX_ROOT}/help")
if(NOT WIN32)
    file(GLOB help_fields CONFIGURE_DEPENDS "${NOX_ROOT}/linux/help/*.html")
    list(APPEND help_folders "${NOX_ROOT}/linux/help")
endif()
set(help_texts "${CMAKE_CURRENT_BINARY_DIR}/HelpTextsData.cpp")
add_custom_command(OUTPUT "${help_texts}"
    COMMAND "${Python3_EXECUTABLE}" "${NOX_ROOT}/linux/tools/gen-help.py" "${help_texts}" ${help_folders}
    DEPENDS "${NOX_ROOT}/linux/tools/gen-help.py" ${help_pages} ${help_fields}
    COMMENT "Making the help of the settings from help/*.html")

# The help pages of the Help buttons: help/*.html with their includes done, and what they show.
file(GLOB help_assets CONFIGURE_DEPENDS "${NOX_ROOT}/help/*.inc" "${NOX_ROOT}/help/*.css" "${NOX_ROOT}/help/*.png"
    "${NOX_ROOT}/help/NoxDCPlusPlus.hhp" "${NOX_ROOT}/res/*.png" "${NOX_ROOT}/res/*.ico")
set(help_pages_data "${CMAKE_CURRENT_BINARY_DIR}/HelpPagesData.cpp")
add_custom_command(OUTPUT "${help_pages_data}"
    COMMAND "${Python3_EXECUTABLE}" "${NOX_ROOT}/linux/tools/gen-help-pages.py" "${help_pages_data}" "${NOX_ROOT}/help" "${NOX_ROOT}/res"
    DEPENDS "${NOX_ROOT}/linux/tools/gen-help-pages.py" ${help_pages} ${help_assets} "${NOX_ROOT}/help/gen_changelog.py"
        "${NOX_ROOT}/changelog.txt" "${NOX_ROOT}/Compile.txt"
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

# The settings dialog and its pages: every file of settings/ is part of it.
file(GLOB settings_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/settings/*.cpp")
# What plugins can use of the interface (menu items, log tabs, notices) and the dialogs that install and set them up.
file(GLOB plugin_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/plugins/*.cpp")
# The look of the program: themes, the palette and the fonts it draws with.
file(GLOB theme_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/theme/*.cpp")
# The windows that are a tab of their own (favorite hubs, public hubs, the queue, ...) and what they share.
file(GLOB frame_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/frames/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/frames/experimental/*.cpp")

# What the system has to do with: the place of the profile, the other copies of the program, the end of the session, crashes, the
# registry or the files of the desktop.
if(WIN32)
    file(GLOB platform_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/win/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/win/*.h")
    list(APPEND platform_sources win/nox-qt.rc)
else()
    set(platform_sources CrashLog.cpp DesktopIntegration.cpp DesktopNotifier.cpp DesktopNotifier.h Platform.cpp SessionEnd.cpp SessionLock.cpp
        SingleInstance.cpp SystemInfo.cpp)
endif()

add_executable(nox-qt WIN32
    main.cpp
    ${platform_sources}
    $<TARGET_OBJECTS:nox_version_app>
    ChatCommands.cpp
    ChatConvert.cpp
    ChatMarkup.cpp
    ChatPictures.cpp
    ChatPictures.h
    ChatDrops.cpp
    ChatDrops.h
    ChatInput.cpp
    ChatKeys.cpp
    ChatKeys.h
    ChatView.cpp
    LoginPanel.cpp
    DesktopIntegration.h
    MenuTitle.cpp
    MenuTitle.h
    WhatsThis.cpp
    WhatsThis.h
    LoginPanel.h
    PageHeader.h
    StatusCell.h
    StatusRow.cpp
    StatusRow.h
    CoreHost.cpp
    CrashLog.h
    FormArea.h
    GeoIpUpdate.cpp
    HubSession.cpp
    WorkQueue.cpp
    WorkQueue.h
    HubWidget.cpp
    Language.cpp
    Language.h
    MainWindow.cpp
    LockPanel.cpp
    LockPanel.h
    LockPassword.cpp
    LockPassword.h
    MainWindowLock.cpp
    MainWindowWeb.cpp
    ProfileImportUi.cpp
    ProfileImportUi.h
    PlainText.cpp
    PlainText.h
    PmWidget.cpp
    HubBbs.cpp
    HubBbs.h
    RichTextEditorDialog.cpp
    RichTextEditorDialog.h
    PrivateChats.cpp
    PrivateSendDialog.cpp
    PrivateSendDialog.h
    PrivateSendSource.cpp
    PrivateSendSource.h
    AboutDialog.cpp
    AboutDialog.h
    Paths.h
    Platform.h
    SessionEnd.h
    SessionLock.h
    SplashWindow.cpp
    SplashWindow.h
    SystemInfo.h
    SystemStats.cpp
    TransferView.cpp
    UserActions.cpp
    UserMenu.cpp
    UserModel.cpp
    TabBar.cpp
    LinkActions.cpp
    Limiter.cpp
    SingleInstance.h
    MainToolBar.cpp
    MainToolBar.h
    Notifications.cpp
    Tray.cpp
    UserCommands.cpp
    UserStyle.cpp
    ${settings_sources}
    ${plugin_sources}
    ${theme_sources}
    ${frame_sources}
    settings/icons.qrc
    "${flags_qrc}"
    "${help_texts}"
    "${help_pages_data}")
# The self-test (--smoke, --smoke-frames, --smoke-settings), which tests/ui_smoke.py drives. It is part of the program but
# lives in linux/tests/ui, so that the sources of the interface carry no test code. It reaches the windows by their headers
# in frames/ (the other folders are on the include path of the target already).
get_filename_component(smoke_dir "${CMAKE_CURRENT_SOURCE_DIR}/../tests/ui" ABSOLUTE)
set(smoke_sources "${smoke_dir}/Smoke.cpp" "${smoke_dir}/FramesSmoke.cpp" "${smoke_dir}/SettingsSmoke.cpp" "${smoke_dir}/CrashSmoke.cpp"
    "${smoke_dir}/WebClient.cpp")
if(WIN32)
    list(APPEND smoke_sources "${smoke_dir}/win/SystemSmoke.cpp")
endif()
target_sources(nox-qt PRIVATE ${smoke_sources} "${smoke_dir}/Smoke.h" "${smoke_dir}/FramesSmoke.h" "${smoke_dir}/SettingsSmoke.h" "${smoke_dir}/CrashSmoke.h" "${smoke_dir}/Names.h"
    "${smoke_dir}/WebClient.h")
# (It is a lot of text and has no need to be fast: with all the optimizing it takes the compiler minutes.)
set_source_files_properties(${smoke_sources} PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/frames" COMPILE_OPTIONS "-O1")
target_include_directories(nox-qt PRIVATE "${smoke_dir}")
target_link_libraries(nox-qt PRIVATE nox_core Qt6::Widgets Qt6::Network)
if(WIN32)
    target_link_libraries(nox-qt PRIVATE dwarf crypt32 dwmapi ole32 psapi shell32 shlwapi uuid winmm wtsapi32)
    if(NOT NOX_CHECKS)
        # (win/Platform.cpp. Nothing in the program uses it, so the linker would leave it out.)
        target_link_options(nox-qt PRIVATE -Wl,-u,_load_config_used)
    endif()
    # The libraries of Qt are in the program, and so are the plugins it needs: the one for Windows, the one without a screen for the
    # self-test, and the formats of pictures.
    qt_import_plugins(nox-qt
        INCLUDE_BY_TYPE platforms Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin
        INCLUDE_BY_TYPE imageformats Qt6::QGifPlugin Qt6::QICOPlugin Qt6::QJpegPlugin
        EXCLUDE_BY_TYPE networkinformation
        EXCLUDE_BY_TYPE styles
        EXCLUDE_BY_TYPE tls)
    # The number of the build, which the version of the program file has, changes with every build.
    set(version_file "${CMAKE_BINARY_DIR}/generated/nox_version_app/version-build.inc")
    set_source_files_properties(win/nox-qt.rc PROPERTIES
        OBJECT_DEPENDS "${version_file};${CMAKE_CURRENT_SOURCE_DIR}/win/nox-qt.manifest"
        INCLUDE_DIRECTORIES "${NOX_ROOT};${CMAKE_BINARY_DIR}/generated/nox_version_app")
    # The texts of Qt itself (its buttons and dialogs), for the languages the program has.
    set(NOX_QT_TRANSLATIONS "" CACHE PATH "The folder with the translations of Qt (qtbase_*.qm)")
    file(GLOB language_files CONFIGURE_DEPENDS "${NOX_ROOT}/win32/po/*.po")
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
    target_sources(nox-qt PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/translations.qrc")
else()
    target_link_libraries(nox-qt PRIVATE Qt6::DBus)
endif()
# The themes and packs it finds next to itself.
add_dependencies(nox-qt nox_data_files nox_catalogs)
target_include_directories(nox-qt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/settings" "${CMAKE_CURRENT_SOURCE_DIR}/theme")
# Qt's signals/slots/emit are not keywords here: the core has names of its own that they would take.
target_compile_definitions(nox-qt PRIVATE QT_NO_KEYWORDS QT_NO_CAST_TO_ASCII)
target_compile_options(nox-qt PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
# The core's hub headers (NmdcHub.h) hide overloads of their base classes; the core itself is built without this warning.
set_source_files_properties(PrivateChats.cpp PROPERTIES COMPILE_OPTIONS "-Wno-overloaded-virtual")

if(WIN32)
    return()
endif()
install(TARGETS nox-qt RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
# The entry of the menu of the desktop, which is also what the desktop opens magnet and hub links with.
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../noxdcpp.desktop.in" "${CMAKE_BINARY_DIR}/noxdcpp.desktop" @ONLY)
install(FILES "${CMAKE_BINARY_DIR}/noxdcpp.desktop" DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
# What a .dcext2 file is, for the desktop.
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../noxdcpp-mime.xml" DESTINATION "${CMAKE_INSTALL_DATADIR}/mime/packages" RENAME noxdcpp.xml)
install(FILES "${NOX_ROOT}/res/DCPlusPlus.png" DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps" RENAME noxdcpp.png)
