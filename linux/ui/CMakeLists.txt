# Copyright (C) 2026 iceman50
#
# nox-qt, the desktop interface for Linux: Qt 6 Widgets, with the core in the same process. Built when Qt 6 is
# installed (Debian: qt6-base-dev); otherwise this folder is skipped and the daemon is the only program.

find_package(Qt6 6.2 COMPONENTS Widgets Network QUIET)
if(NOT Qt6_FOUND)
    message(STATUS "Qt 6 Widgets and Network not found (qt6-base-dev): nox-qt, the desktop interface, is not built")
    return()
endif()
message(STATUS "Qt ${Qt6_VERSION} found: building nox-qt, the desktop interface")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# The help of the settings' fields, the same texts as the Windows build's: made from the help pages.
file(GLOB help_pages CONFIGURE_DEPENDS "${NOX_ROOT}/help/*.html")
set(help_texts "${CMAKE_CURRENT_BINARY_DIR}/HelpTextsData.cpp")
add_custom_command(OUTPUT "${help_texts}"
    COMMAND "${Python3_EXECUTABLE}" "${NOX_ROOT}/linux/tools/gen-help.py" "${help_texts}" "${NOX_ROOT}/help"
    DEPENDS "${NOX_ROOT}/linux/tools/gen-help.py" ${help_pages}
    COMMENT "Making the help of the settings from help/*.html")

# The help pages of the Help buttons: help/*.html with their includes done, and what they show.
file(GLOB help_assets CONFIGURE_DEPENDS "${NOX_ROOT}/help/*.inc" "${NOX_ROOT}/help/*.css" "${NOX_ROOT}/help/*.png"
    "${NOX_ROOT}/help/NoxDCPlusPlus.hhp" "${NOX_ROOT}/res/*.png" "${NOX_ROOT}/res/*.ico")
set(help_pages_data "${CMAKE_CURRENT_BINARY_DIR}/HelpPagesData.cpp")
add_custom_command(OUTPUT "${help_pages_data}"
    COMMAND "${Python3_EXECUTABLE}" "${NOX_ROOT}/linux/tools/gen-help-pages.py" "${help_pages_data}" "${NOX_ROOT}/help" "${NOX_ROOT}/res"
    DEPENDS "${NOX_ROOT}/linux/tools/gen-help-pages.py" ${help_pages} ${help_assets}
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
# The look of the program: themes, the palette and the fonts it draws with.
file(GLOB theme_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/theme/*.cpp")
# The windows that are a tab of their own (favorite hubs, public hubs, the queue, ...) and what they share.
file(GLOB frame_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/frames/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/frames/experimental/*.cpp")

add_executable(nox-qt
    main.cpp
    ChatCommands.cpp
    ChatConvert.cpp
    ChatMarkup.cpp
    ChatInput.cpp
    ChatView.cpp
    StatusCell.h
    CoreHost.cpp
    GeoIpUpdate.cpp
    HubSession.cpp
    HubWidget.cpp
    MainWindow.cpp
    LockPanel.cpp
    LockPanel.h
    LockPassword.cpp
    LockPassword.h
    MainWindowLock.cpp
    MainWindowWeb.cpp
    ProfileImportUi.cpp
    ProfileImportUi.h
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
    Smoke.cpp
    SplashWindow.cpp
    SplashWindow.h
    SystemStats.cpp
    TransferView.cpp
    UserActions.cpp
    UserMenu.cpp
    UserModel.cpp
    TabStyle.cpp
    LinkActions.cpp
    Limiter.cpp
    SingleInstance.cpp
    SingleInstance.h
    MainToolBar.cpp
    MainToolBar.h
    Notifications.cpp
    Tray.cpp
    UserCommands.cpp
    UserStyle.cpp
    ${settings_sources}
    ${theme_sources}
    ${frame_sources}
    settings/icons.qrc
    "${flags_qrc}"
    "${help_texts}"
    "${help_pages_data}")
target_link_libraries(nox-qt PRIVATE nox_core Qt6::Widgets Qt6::Network)
# The themes and packs it finds next to itself.
add_dependencies(nox-qt nox_data_files)
target_include_directories(nox-qt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/settings" "${CMAKE_CURRENT_SOURCE_DIR}/theme")
# Qt's signals/slots/emit are not keywords here: the core has names of its own that they would take.
target_compile_definitions(nox-qt PRIVATE QT_NO_KEYWORDS QT_NO_CAST_TO_ASCII)
target_compile_options(nox-qt PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
# The core's hub headers (NmdcHub.h) hide overloads of their base classes; the core itself is built without this warning.
set_source_files_properties(PrivateChats.cpp PROPERTIES COMPILE_OPTIONS "-Wno-overloaded-virtual")

install(TARGETS nox-qt RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
# The entry of the menu of the desktop, which is also what the desktop opens magnet and hub links with.
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../noxdcpp.desktop.in" "${CMAKE_BINARY_DIR}/noxdcpp.desktop" @ONLY)
install(FILES "${CMAKE_BINARY_DIR}/noxdcpp.desktop" DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES "${NOX_ROOT}/res/DCPlusPlus.png" DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps" RENAME noxdcpp.png)
