/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Smoke test for the Linux build of the core: start it on a scratch profile, load it, shut it down.
// Usage: nox-core-probe [profile-directory]   (without an argument a fresh temporary directory is used)

#include <cstdio>
#include <filesystem>
#include <string>

#include <unistd.h>

#include <dcpp/DCPlusPlus.h>
#include <dcpp/core/version.h>
#include <dcpp/util/Util.h>

using namespace dcpp;

int main(int argc, char** argv) {
	std::filesystem::path profile;
	if(argc > 1) {
		profile = argv[1];
	} else {
		profile = std::filesystem::temp_directory_path() / ("nox-probe-" + std::to_string(::getpid()));
	}
	std::filesystem::create_directories(profile);
	const auto dir = profile.string() + "/";

	Util::PathsMap paths;
	paths[Util::PATH_USER_CONFIG] = dir;
	paths[Util::PATH_USER_LOCAL] = dir;
	paths[Util::PATH_GLOBAL_CONFIG] = dir;
	paths[Util::PATH_RESOURCES] = dir;
	paths[Util::PATH_LOCALE] = dir;
	paths[Util::PATH_DOWNLOADS] = dir + "Downloads/";
	paths[Util::PATH_FILE_LISTS] = dir + "FileLists/";
	paths[Util::PATH_HUB_LISTS] = dir + "HubLists/";
	paths[Util::PATH_NOTEPAD] = dir + "Notepad.txt";
	Util::initialize(paths);

	std::printf("%s\n", fullVersionString.c_str());
	std::printf("profile: %s\n", dir.c_str());

	startup();
	load([](const std::string& step) { std::printf("  loading: %s\n", step.c_str()); },
		[](float progress) { std::printf("  progress: %3.0f%%\n", progress * 100.0f); });
	std::printf("core is up\n");
	shutdown();
	std::printf("core is down\n");
	return 0;
}
