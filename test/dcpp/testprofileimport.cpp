/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"

#include <dcpp/core/io/File.h>
#include <dcpp/settings/ProfileImport.h>
#include <dcpp/util/Util.h>

#include <algorithm>
#include <chrono>
#include <filesystem>

using namespace dcpp;

class ProfileImportTest : public testing::Test {
protected:
	void SetUp() override {
		const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
		base = (std::filesystem::temp_directory_path() / ("dcpp-profile-import-" + std::to_string(ticks))).string() + PATH_SEPARATOR;
		from = base + "dcpp" PATH_SEPARATOR_STR;
		to = base + "nox" PATH_SEPARATOR_STR;

		write(from + "DCPlusPlus.xml", "settings of DC++");
		write(from + "Favorites.xml", "favorites of DC++");
		write(from + "Certificates" PATH_SEPARATOR_STR "client.key", "key of DC++");
		write(from + "Themes" PATH_SEPARATOR_STR "Bundled.xml", "theme of DC++");
		write(from + "Themes" PATH_SEPARATOR_STR "Mine.xml", "my theme");
		write(from + "HashStore.sqlite3", "database");
		write(from + "HashStore.sqlite3-wal", "journal");
		write(from + "Logs" PATH_SEPARATOR_STR "system.log", "log");
		write(from + "Incomplete" PATH_SEPARATOR_STR "file.dctmp", "partial");
	}

	void TearDown() override {
		std::error_code error;
		std::filesystem::remove_all(base, error);
	}

	static void write(const string& path, const string& data) {
		File::ensureDirectory(path);
		File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(data);
	}

	static string read(const string& path) {
		return File::getSize(path) == -1 ? "(absent)" : File(path, File::READ, File::OPEN).read();
	}

	static bool has(const StringList& list, const string& name) {
		return std::find(list.begin(), list.end(), name) != list.end();
	}

	ProfileImport::Source source() const { return { from, from }; }

	string base, from, to;
};

TEST_F(ProfileImportTest, finds_a_profile_by_its_settings_file)
{
	EXPECT_TRUE(ProfileImport::isProfile(from));
	EXPECT_EQ(from, ProfileImport::describe(from.substr(0, from.size() - 1)).config);
	EXPECT_EQ(from, ProfileImport::describe(from).local);
	EXPECT_TRUE(ProfileImport::describe(base).empty());
}

TEST_F(ProfileImportTest, copies_the_profile_and_changes_nothing_in_the_folder_of_dcpp)
{
	const auto result = ProfileImport::import(source(), to, to);

	EXPECT_TRUE(result.ok());
	EXPECT_TRUE(result.settings);
	EXPECT_TRUE(ProfileImport::hasSettings(to));
	EXPECT_EQ("settings of DC++", read(to + "NoxDCPlusPlus.xml"));
	EXPECT_EQ("(absent)", read(to + "DCPlusPlus.xml"));
	EXPECT_EQ("favorites of DC++", read(to + "Favorites.xml"));
	EXPECT_EQ("key of DC++", read(to + "Certificates" PATH_SEPARATOR_STR "client.key"));
	EXPECT_EQ("my theme", read(to + "Themes" PATH_SEPARATOR_STR "Mine.xml"));
	EXPECT_EQ("database", read(to + "HashStore.sqlite3"));
	EXPECT_EQ("journal", read(to + "HashStore.sqlite3-wal"));
	EXPECT_EQ("(absent)", read(to + "Logs" PATH_SEPARATOR_STR "system.log"));
	EXPECT_EQ("(absent)", read(to + "Incomplete" PATH_SEPARATOR_STR "file.dctmp"));
	EXPECT_TRUE(has(result.copied, "NoxDCPlusPlus.xml"));
	EXPECT_TRUE(has(result.copied, "HashStore.sqlite3"));

	EXPECT_EQ("settings of DC++", read(from + "DCPlusPlus.xml"));
	EXPECT_EQ("(absent)", read(from + "NoxDCPlusPlus.xml"));
	EXPECT_EQ("database", read(from + "HashStore.sqlite3"));
}

TEST_F(ProfileImportTest, keeps_what_exists_unless_asked_to_replace_it)
{
	write(to + "NoxDCPlusPlus.xml", "own settings");
	write(to + "HashStore.sqlite3", "own database");
	write(to + "HashStore.sqlite3-wal", "own journal");
	write(to + "Themes" PATH_SEPARATOR_STR "Bundled.xml", "own theme");
	write(to + "Certificates" PATH_SEPARATOR_STR "client.key", "own key");

	auto result = ProfileImport::import(source(), to, to);
	EXPECT_TRUE(result.ok());
	EXPECT_TRUE(has(result.kept, "NoxDCPlusPlus.xml"));
	EXPECT_EQ("own settings", read(to + "NoxDCPlusPlus.xml"));
	EXPECT_EQ("own database", read(to + "HashStore.sqlite3"));
	EXPECT_EQ("own journal", read(to + "HashStore.sqlite3-wal"));
	EXPECT_EQ("own key", read(to + "Certificates" PATH_SEPARATOR_STR "client.key"));

	ProfileImport::Options options;
	options.overwrite = true;
	options.logs = true;
	result = ProfileImport::import(source(), to, to, options);
	EXPECT_TRUE(result.ok());
	EXPECT_EQ("settings of DC++", read(to + "NoxDCPlusPlus.xml"));
	EXPECT_EQ("own settings", read(to + "NoxDCPlusPlus.xml.bak"));
	EXPECT_EQ("database", read(to + "HashStore.sqlite3"));
	EXPECT_EQ("own database", read(to + "HashStore.sqlite3.bak"));
	EXPECT_EQ("journal", read(to + "HashStore.sqlite3-wal"));
	EXPECT_EQ("key of DC++", read(to + "Certificates" PATH_SEPARATOR_STR "client.key"));
	EXPECT_EQ("own key", read(to + "Certificates" PATH_SEPARATOR_STR "client.key.bak"));
	// The other folders hold the files that came with the program; those stay.
	EXPECT_EQ("own theme", read(to + "Themes" PATH_SEPARATOR_STR "Bundled.xml"));
	EXPECT_EQ("log", read(to + "Logs" PATH_SEPARATOR_STR "system.log"));
}

TEST_F(ProfileImportTest, leaves_a_database_without_a_journal_without_one)
{
	File::deleteFile(from + "HashStore.sqlite3-wal");
	write(to + "HashStore.sqlite3-wal", "journal of a database that was here before");

	EXPECT_TRUE(ProfileImport::import(source(), to, to).ok());
	EXPECT_EQ("database", read(to + "HashStore.sqlite3"));
	EXPECT_EQ("(absent)", read(to + "HashStore.sqlite3-wal"));
}

TEST_F(ProfileImportTest, leaves_the_database_alone_while_it_is_open)
{
	EXPECT_FALSE(ProfileImport::isRunning(source()));

	File open(from + "HashStore.sqlite3", File::READ, File::OPEN);
	EXPECT_TRUE(ProfileImport::isRunning(source()));

	const auto result = ProfileImport::import(source(), to, to);
	EXPECT_TRUE(result.ok());
	EXPECT_TRUE(has(result.busy, "HashStore.sqlite3"));
	EXPECT_EQ("(absent)", read(to + "HashStore.sqlite3"));
	EXPECT_EQ("settings of DC++", read(to + "NoxDCPlusPlus.xml"));
}

TEST_F(ProfileImportTest, adds_only_the_settings_file_in_the_folder_of_dcpp)
{
	auto result = ProfileImport::import(source(), from, from);
	EXPECT_TRUE(result.ok());
	EXPECT_TRUE(result.settings);
	EXPECT_EQ(StringList { "NoxDCPlusPlus.xml" }, result.copied);
	EXPECT_EQ("settings of DC++", read(from + "NoxDCPlusPlus.xml"));
	EXPECT_EQ("settings of DC++", read(from + "DCPlusPlus.xml"));

	// Replacing keeps the settings of this program aside and touches nothing else, the database and its journal
	// least of all, also when the folder goes by another name.
	write(from + "NoxDCPlusPlus.xml", "own settings");
	ProfileImport::Options options;
	options.overwrite = true;
	options.logs = true;
	const auto other = from + "." PATH_SEPARATOR_STR;
	result = ProfileImport::import(source(), other, other, options);
	EXPECT_TRUE(result.ok());
	EXPECT_EQ(StringList { "NoxDCPlusPlus.xml" }, result.copied);
	EXPECT_EQ("own settings", read(from + "NoxDCPlusPlus.xml.bak"));
	EXPECT_EQ("database", read(from + "HashStore.sqlite3"));
	EXPECT_EQ("journal", read(from + "HashStore.sqlite3-wal"));
	EXPECT_EQ("(absent)", read(from + "HashStore.sqlite3.bak"));
	EXPECT_EQ("(absent)", read(from + "Favorites.xml.bak"));
	EXPECT_EQ("key of DC++", read(from + "Certificates" PATH_SEPARATOR_STR "client.key"));
}

TEST_F(ProfileImportTest, leaves_out_the_packages_when_they_are_found_anyway)
{
	ProfileImport::Options options;
	options.packages = false;
	const auto result = ProfileImport::import(source(), to, to, options);

	EXPECT_TRUE(result.ok());
	EXPECT_EQ("settings of DC++", read(to + "NoxDCPlusPlus.xml"));
	EXPECT_EQ("key of DC++", read(to + "Certificates" PATH_SEPARATOR_STR "client.key"));
	EXPECT_EQ("(absent)", read(to + "Themes" PATH_SEPARATOR_STR "Mine.xml"));
	EXPECT_FALSE(has(result.copied, "Themes"));
}

TEST_F(ProfileImportTest, knows_one_folder_by_another_name)
{
	auto upper = from;
	std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
#ifdef _WIN32
	EXPECT_TRUE(ProfileImport::sameFolder(from, upper));
#else
	// File names differ in case here: that is another folder (which is not even there).
	EXPECT_FALSE(ProfileImport::sameFolder(from, upper));
#endif
	EXPECT_TRUE(ProfileImport::sameFolder(from, from.substr(0, from.size() - 1)));
	EXPECT_TRUE(ProfileImport::sameFolder(from, from + "." PATH_SEPARATOR_STR));
	EXPECT_TRUE(ProfileImport::sameFolder(from, base + "nox" PATH_SEPARATOR_STR ".." PATH_SEPARATOR_STR "dcpp"));
	EXPECT_FALSE(ProfileImport::sameFolder(from, base));
	EXPECT_FALSE(ProfileImport::sameFolder(from, to));
}
