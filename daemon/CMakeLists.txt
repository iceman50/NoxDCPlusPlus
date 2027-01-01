# Copyright (C) 2026 iceman50
#
# noxdcppd: the core without windows, for Linux. The web server and its browser UI are how it is used.
add_executable(noxdcppd noxdcppd.cpp $<TARGET_OBJECTS:nox_version_app>)
target_compile_options(noxdcppd PRIVATE ${NOX_WARNINGS})
target_link_libraries(noxdcppd PRIVATE nox_core)
target_include_directories(noxdcppd PRIVATE "${NOX_ROOT}/ui")
set_target_properties(noxdcppd PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
add_dependencies(noxdcppd nox_data)
install(TARGETS noxdcppd RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

# A systemd unit for a user's own daemon: systemctl --user enable --now noxdcppd. systemd looks for user units in
# <prefix>/lib/systemd/user, whatever multiarch name GNUInstallDirs gives the libraries.
configure_file(noxdcppd.service.in "${CMAKE_BINARY_DIR}/noxdcppd.service" @ONLY)
install(FILES "${CMAKE_BINARY_DIR}/noxdcppd.service" DESTINATION "lib/systemd/user")
