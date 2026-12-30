/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the user has saved is not lost: a file gets its new contents in one step, and one that cannot be read is neither taken for a
// missing one nor written over without a copy.

#include "testbase.h"

#include <chrono>
#include <filesystem>
#include <thread>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <dcpp/DCPlusPlus.h>
#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/modules/ADLSearch.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

using namespace dcpp;

namespace {

string contents(const string& path) {
	return File(path, File::READ, File::OPEN).read();
}

void write(const string& path, const string& text) {
	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(text);
}

/** A file that nobody else can open, as when another program works on it. */
class Held {
public:
	explicit Held(const string& path) :
#ifdef _WIN32
		file(::CreateFile(File::toNativePath(path).c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr))
#else
		path(path)
#endif
	{
#ifndef _WIN32
		::chmod(path.c_str(), 0);
#endif
	}
	~Held() {
#ifdef _WIN32
		::CloseHandle(file);
#else
		::chmod(path.c_str(), 0600);
#endif
	}

private:
#ifdef _WIN32
	const HANDLE file;
#else
	const string path;
#endif
};

} // namespace

class SavedFilesTest : public testing::Test {
protected:
	void SetUp() override {
		folder = (std::filesystem::temp_directory_path() / ("dcpp-saved-files-" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string() + PATH_SEPARATOR;
		std::filesystem::create_directory(folder);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = folder;
		paths[Util::PATH_NOTEPAD] = folder + "Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		LogManager::newInstance();
		TimerManager::newInstance();
		SearchManager::newInstance();
		ClientManager::newInstance();
		HttpManager::newInstance();
		FavoriteManager::newInstance();
		QueueManager::newInstance();
		known = Util::getUnreadable().size();
	}

	void TearDown() override {
		QueueManager::deleteInstance();
		FavoriteManager::getInstance()->shutdown();
		FavoriteManager::deleteInstance();
		HttpManager::getInstance()->shutdown();
		HttpManager::deleteInstance();
		ClientManager::deleteInstance();
		SearchManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		std::error_code error;
		std::filesystem::remove_all(folder, error);
	}

	/** The copies of unreadable files that are in the folder. */
	StringList kept() const {
		StringList result;
		for(const auto& entry: std::filesystem::directory_iterator(folder)) {
			if(entry.path().filename().string().find(".bad-") != string::npos) result.push_back(entry.path().string());
		}
		return result;
	}

	/** Damages the file, loads it and saves again: the damaged one has to be there still. */
	template<typename Load, typename Save>
	void damage(const string& file, const string& text, Load load, Save save) {
		SCOPED_TRACE(file);
		write(file, text);
		load();
		auto copies = kept();
		ASSERT_EQ(1U, copies.size());
		EXPECT_EQ(0U, copies[0].find(file + ".bad-")) << copies[0];
		EXPECT_EQ(text, contents(copies[0]));
		ASSERT_EQ(known + 1, Util::getUnreadable().size());
		const auto& report = Util::getUnreadable().back();
		EXPECT_NE(string::npos, report.find(file + ' ')) << report;
		EXPECT_NE(string::npos, report.find(copies[0])) << report;

		save();
		EXPECT_NE(text, contents(file));
		EXPECT_EQ(text, contents(copies[0]));
		// What was saved can be read again: nothing more is kept.
		load();
		EXPECT_EQ(copies, kept());
		EXPECT_EQ(known + 1, Util::getUnreadable().size());
		EXPECT_EQ(-1, File::getSize(file + ".tmp"));
	}

	string folder;
	size_t known = 0;
};

TEST_F(SavedFilesTest, a_new_file_takes_the_place_of_the_old_one) {
	const auto target = folder + "target", source = folder + "source";
	write(source, "first");
	File::replaceFile(source, target);
	EXPECT_EQ("first", contents(target));
	EXPECT_EQ(-1, File::getSize(source));

	write(source, "second");
	File::replaceFile(source, target);
	EXPECT_EQ("second", contents(target));
	EXPECT_EQ(-1, File::getSize(source));

	EXPECT_THROW(File::replaceFile(source, target), FileException);
	EXPECT_EQ("second", contents(target));
}

#ifdef _WIN32
TEST_F(SavedFilesTest, a_file_that_is_in_use_is_replaced_afterwards_or_left_as_it_is) {
	const auto target = folder + "target", source = folder + "source";
	write(target, "old");
	write(source, "new");
	{
		std::thread other;
		{
			auto held = std::make_unique<Held>(target);
			other = std::thread([held = std::move(held)]() mutable {
				::Sleep(150);
				held.reset();
			});
		}
		EXPECT_NO_THROW(File::replaceFile(source, target));
		other.join();
	}
	EXPECT_EQ("new", contents(target));

	write(source, "newer");
	{
		Held held(target);
		EXPECT_THROW(File::replaceFile(source, target), FileException);
	}
	EXPECT_EQ("new", contents(target));
	EXPECT_EQ("newer", contents(source));

	ASSERT_TRUE(::SetFileAttributes(File::toNativePath(target).c_str(), FILE_ATTRIBUTE_READONLY));
	const auto start = ::GetTickCount64();
	EXPECT_THROW(File::replaceFile(source, target), FileException);
	EXPECT_LT(::GetTickCount64() - start, 300U);
	EXPECT_EQ("new", contents(target));
	EXPECT_EQ("newer", contents(source));
	::SetFileAttributes(File::toNativePath(target).c_str(), FILE_ATTRIBUTE_NORMAL);
}
#endif

TEST_F(SavedFilesTest, a_damaged_file_with_settings_is_kept) {
	auto* settings = SettingsManager::getInstance();
	settings->set(SettingsManager::NICK, "somebody");
	settings->save();
	const auto file = folder + "NoxDCPlusPlus.xml";
	const auto whole = contents(file);
	ASSERT_LT(100U, whole.size());
	EXPECT_TRUE(kept().empty());
	damage(file, whole.substr(0, whole.size() / 2), [&] { settings->load(); }, [&] { settings->save(); });
}

TEST_F(SavedFilesTest, settings_that_are_no_settings_are_kept) {
	auto* settings = SettingsManager::getInstance();
	damage(folder + "NoxDCPlusPlus.xml", string(5000, '\0'), [&] { settings->load(); }, [&] { settings->save(); });
}

TEST_F(SavedFilesTest, a_damaged_file_with_favorites_is_kept) {
	const auto add = [](const string& server) {
		FavoriteHubEntry hub;
		hub.setName("A hub");
		hub.setServer(server);
		FavoriteManager::getInstance()->addFavorite(hub);
	};
	add("adcs://first.example.invalid:411");
	add("adcs://second.example.invalid:411");
	FavoriteManager::getInstance()->save();
	const auto file = folder + "Favorites.xml";
	const auto whole = contents(file);
	damage(file, whole.substr(0, whole.find("second.example")), [] {
		FavoriteManager::getInstance()->shutdown();
		FavoriteManager::deleteInstance();
		FavoriteManager::newInstance();
		FavoriteManager::getInstance()->load();
	}, [] {
		// What comes before the damage is there.
		EXPECT_NE(nullptr, FavoriteManager::getInstance()->getFavoriteHubEntry("adcs://first.example.invalid:411"));
		EXPECT_EQ(nullptr, FavoriteManager::getInstance()->getFavoriteHubEntry("adcs://second.example.invalid:411"));
		// (They are saved at once: later, that happens only when one of them changes.)
	});
}

TEST_F(SavedFilesTest, a_damaged_queue_is_kept) {
	auto* queue = QueueManager::getInstance();
	const auto item = [this](const string& name) {
		return "<Download Target=\"" + folder + name + "\" Size=\"4096\" Priority=\"3\" Added=\"1\" TTH=\"" + TTHValue().toBase32() + "\"/>\r\n";
	};
	damage(queue->getQueueFile(), "<Downloads Version=\"1\">\r\n" + item("first") + item("second").substr(0, 30), [&] {
		queue->loadQueue([](float) { });
	}, [&] {
		EXPECT_EQ(4096, queue->getSize(folder + "first"));
		EXPECT_EQ(-1, queue->getSize(folder + "second"));
		queue->saveQueue(true);
	});
}

TEST_F(SavedFilesTest, a_damaged_file_with_adl_searches_is_kept) {
	{
		ADLSearchManager searches;
		ADLSearch search;
		search.searchString = "something";
		searches.collection.push_back(search);
	}
	const auto file = folder + "ADLSearch.xml";
	const auto whole = contents(file);
	std::unique_ptr<ADLSearchManager> searches;
	damage(file, whole.substr(0, whole.size() / 2), [&] {
		if(searches) searches->load(); else searches = std::make_unique<ADLSearchManager>();
	}, [&] { searches->save(); });
	searches.reset();
}

TEST_F(SavedFilesTest, a_file_that_is_not_there_or_empty_is_no_damaged_one) {
	SettingsManager::getInstance()->load();
	FavoriteManager::getInstance()->load();
	QueueManager::getInstance()->loadQueue([](float) { });
	{ ADLSearchManager searches; }
	write(folder + "NoxDCPlusPlus.xml", "");
	SettingsManager::getInstance()->load();
	EXPECT_TRUE(kept().empty());
	EXPECT_EQ(known, Util::getUnreadable().size());
}

TEST_F(SavedFilesTest, what_cannot_be_saved_is_told_once) {
	struct Log : LogManagerListener {
		void on(Message, const LogMessagePtr& message) noexcept override {
			if(message->getSeverity() == LogMessage::SEV_ERROR) errors.push_back(message->getText());
		}
		StringList errors;
	} log;
	LogManager::getInstance()->addListener(&log);

	// A folder in the place of the file: there is nothing that could take its place.
	const auto file = folder + "Favorites.xml";
	std::filesystem::create_directory(file);
	FavoriteHubEntry hub;
	hub.setName("A hub");
	hub.setServer("adcs://example.invalid:411");
	FavoriteManager::getInstance()->addFavorite(hub);
	FavoriteManager::getInstance()->save();
	FavoriteManager::getInstance()->save();
	ASSERT_EQ(1U, log.errors.size());
	EXPECT_EQ(0U, log.errors[0].find(file + ' ')) << log.errors[0];

	// It is saved as soon as that is possible.
	std::filesystem::remove(file);
	FavoriteManager::getInstance()->save();
	EXPECT_NE(string::npos, contents(file).find("example.invalid"));
	EXPECT_EQ(1U, log.errors.size());
	LogManager::getInstance()->removeListener(&log);
}

TEST_F(SavedFilesTest, a_file_that_cannot_be_opened_is_found_before_the_start) {
	string reason;
	EXPECT_EQ("", findUnreadable(reason));
	for(const auto name: { "NoxDCPlusPlus.xml", "Favorites.xml", "Queue.xml", "ADLSearch.xml", "Plugins2.xml", "Users.xml" }) {
		write(folder + name, "<X/>");
	}
	EXPECT_EQ("", findUnreadable(reason));
	EXPECT_EQ("", reason);
#ifndef _WIN32
	if(::geteuid() == 0) GTEST_SKIP() << "root can open every file";
#endif
	for(const auto name: { "NoxDCPlusPlus.xml", "Favorites.xml", "Queue.xml", "ADLSearch.xml", "Plugins2.xml", "Users.xml" }) {
		reason.clear();
		{
			Held held(folder + name);
			EXPECT_EQ(folder + name, findUnreadable(reason, 100));
			EXPECT_NE("", reason);
		}
		EXPECT_EQ("", findUnreadable(reason));
	}

	// It waits a while for a program that has the file open.
	auto held = std::make_unique<Held>(folder + "Queue.xml");
	std::thread other([&held] {
		Thread::sleep(200);
		held.reset();
	});
	EXPECT_EQ("", findUnreadable(reason));
	other.join();

	// A folder in the place of a file is no file.
	File::deleteFile(folder + "Users.xml");
	std::filesystem::create_directory(folder + "Users.xml");
	EXPECT_EQ(folder + "Users.xml", findUnreadable(reason, 0));
}
