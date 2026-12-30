/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_SUPPORT_TEST_FOLDER_H
#define TEST_SUPPORT_TEST_FOLDER_H

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>

#include "gtest.h"

/** What the tests write into the system's folder for temporary files goes into one folder for the whole run, which is
 * removed at the end, whatever single tests leave behind in it. */
class TestFolder : public testing::Environment {
public:
	void SetUp() override {
		std::error_code error;
		const auto parent = std::filesystem::temp_directory_path(error);
		if(error) return;
		folder = parent / ("noxdcpp-tests-" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()));
		if(!std::filesystem::create_directory(folder, error)) {
			folder.clear();
			return;
		}
		before = current();
		use(folder.native());
	}

	void TearDown() override {
		if(folder.empty()) return;
		use(before);
		std::error_code error;
		std::filesystem::remove_all(folder, error);
		if(error) std::cerr << "The folder of this test run could not be removed: " << folder.string() << '\n';
	}

private:
	using Text = std::filesystem::path::string_type;

	static Text current() {
#ifdef _WIN32
		const auto value = ::_wgetenv(L"TMP");
#else
		const auto value = ::getenv("TMPDIR");
#endif
		return value ? Text(value) : Text();
	}

	/** Set the folder for temporary files; an empty one takes the variable away. */
	static void use(const Text& path) {
#ifdef _WIN32
		::_wputenv_s(L"TMP", path.c_str());
#else
		if(path.empty()) ::unsetenv("TMPDIR"); else ::setenv("TMPDIR", path.c_str(), 1);
#endif
	}

	std::filesystem::path folder;
	Text before;
};

inline const auto* const testFolder = testing::AddGlobalTestEnvironment(new TestFolder);

#endif
