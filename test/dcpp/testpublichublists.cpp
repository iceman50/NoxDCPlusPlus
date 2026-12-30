/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>
#include <thread>
#include <vector>

#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/compress/BZUtils.h>
#include <dcpp/core/io/stream/FilteredFile.h>
#include <dcpp/core/thread/Thread.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/text/Text.h>

using namespace dcpp;

namespace {

/** Gives each page to whoever asks for it, on the loopback address. */
class TestServer {
public:
	explicit TestServer(std::map<string, string> answers) : answers(std::move(answers)), socket(Socket::TYPE_TCP) {
		socket.setV4only(true);
		socket.setLocalIp4("127.0.0.1");
		port = socket.listen("0");
		thread = std::thread([this] { run(); });
	}

	~TestServer() {
		stop = true;
		thread.join();
	}

	string url(const string& path) const { return "http://127.0.0.1:" + port + path; }

	static string page(const string& body, const string& type = "text/plain") {
		return "HTTP/1.1 200 OK\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
	}
	static string redirect(const string& path) {
		return "HTTP/1.1 302 Found\r\nLocation: " + path + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
	}

private:
	void run() {
		while(!stop) {
			if(!socket.wait(20, true, false).first) {
				continue;
			}
			try {
				Socket visitor(Socket::TYPE_TCP);
				visitor.accept(socket);
				string request;
				char buf[1024];
				while(request.find("\r\n\r\n") == string::npos && visitor.wait(2000, true, false).first) {
					const auto n = visitor.read(buf, sizeof(buf));
					if(n <= 0) {
						break;
					}
					request.append(buf, n);
				}
				const auto begin = request.find(' ') + 1;
				const auto answer = answers.find(request.substr(begin, request.find(' ', begin) - begin));
				const auto text = answer == answers.end() ? "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n" : answer->second;
				visitor.writeAll(text.data(), static_cast<int>(text.size()), 2000);
				// (Until the other side has read it all.)
				visitor.wait(2000, true, false);
			} catch(const Exception&) {
				// Gone again.
			}
		}
	}

	const std::map<string, string> answers;
	Socket socket;
	string port;
	std::atomic<bool> stop { false };
	std::thread thread;
};

string packed(const string& text) {
	StringOutputStream out;
	FilteredOutputStream<BZFilter, false> filter(&out);
	filter.write(text.data(), text.size());
	filter.flush();
	return out.getString();
}

string hubs(const string& name) {
	return "<?xml version=\"1.0\" encoding=\"utf-8\"?><Hublist><Hubs><Columns/><Hub Name=\"" + name + "\" Address=\"dchub://" + name + ".example.invalid\"/></Hubs></Hublist>";
}

class PublicHubListTest : public ::testing::Test, protected FavoriteManagerListener {
protected:
	void SetUp() override {
#ifdef _WIN32
		WSADATA data;
		ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
#endif
		Text::initialize();
		configPath = (std::filesystem::temp_directory_path() / ("dcpp-public-hub-lists-" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string() + PATH_SEPARATOR;
		std::filesystem::create_directories(configPath);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = configPath;
		paths[Util::PATH_NOTEPAD] = configPath + "Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		SettingsManager::getInstance()->set(SettingsManager::LOG_SYSTEM, false);
		LogManager::newInstance();
		TimerManager::newInstance();
		ConnectivityManager::newInstance();
		ClientManager::newInstance();
		HttpManager::newInstance();
		FavoriteManager::newInstance();
		favorites = FavoriteManager::getInstance();
		favorites->addListener(this);
	}

	void TearDown() override {
		favorites->removeListener(this);
		HttpManager::getInstance()->shutdown();
		favorites->shutdown();
		FavoriteManager::deleteInstance();
		HttpManager::deleteInstance();
		ClientManager::deleteInstance();
		ConnectivityManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		std::filesystem::remove_all(configPath);
#ifdef _WIN32
		WSACleanup();
#endif
	}

	void on(DownloadStarting, const string&) noexcept override { ++started; }
	void on(DownloadFailed, const string&, bool) noexcept override { ++failed; }
	void on(DownloadFinished, const string&) noexcept override { ++finished; }
	void on(LoadedFromCache, const string&, const string&, bool) noexcept override { ++cached; }
	void on(Corrupted, const string&, bool) noexcept override { ++corrupted; }

	/** Whether the download has ended. */
	bool ended() {
		for(int i = 0; i < 2000 && favorites->isDownloading(); ++i) {
			Thread::sleep(1);
		}
		return !favorites->isDownloading();
	}

	void useLists(const string& lists) { SettingsManager::getInstance()->set(SettingsManager::HUBLIST_SERVERS, lists); }

	/** The names of the hubs in the chosen list. */
	string names() {
		string ret;
		for(const auto& hub: favorites->getPublicHubs()) {
			ret += (ret.empty() ? "" : ",") + hub.getName();
		}
		return ret;
	}

	string configPath;
	FavoriteManager* favorites = nullptr;
	std::atomic<int> started { 0 }, failed { 0 }, finished { 0 }, cached { 0 }, corrupted { 0 };
};

} // namespace

// The download has a thread of its own, which finds out that an address makes no sense before the one that started it has gone on. The news
// was lost then: the list counted as being downloaded from then on, and the window of the public hubs waited for it until the program ended.
TEST_F(PublicHubListTest, a_download_that_fails_at_once_is_over) {
	useLists("http://not a server/list.xml");
	for(int i = 1; i <= 300; ++i) {
		favorites->refresh(true);
		ASSERT_TRUE(ended()) << "try " << i;
		ASSERT_EQ(i, failed);
	}
	EXPECT_EQ(300, started);
}

// What a list is says the list itself: neither what the one before it was nor its name.
TEST_F(PublicHubListTest, packed_and_plain_lists_follow_each_other) {
	TestServer server({
		{ "/first.xml.bz2", TestServer::page(packed(hubs("first")), "application/x-bzip2") },
		{ "/second.xml", TestServer::page(hubs("second")) },
		{ "/third?format=packed", TestServer::page(packed(hubs("third"))) },
		{ "/fourth.xml.bz2", TestServer::page(hubs("fourth")) },
		{ "/broken.xml", TestServer::page("<Hublist><Hubs><Hub Name=\"x\" Address=\"y") },
	});
	useLists(server.url("/first.xml.bz2") + ";" + server.url("/second.xml") + ";" + server.url("/third?format=packed") + ";" +
		server.url("/fourth.xml.bz2") + ";" + server.url("/broken.xml"));
	const char* const expected[] = { "first", "second", "third", "fourth" };

	for(int i = 0; i < 4; ++i) {
		favorites->setHubList(i);
		ASSERT_TRUE(ended());
		EXPECT_EQ(expected[i], names());
	}
	EXPECT_EQ(4, finished);
	EXPECT_EQ(0, corrupted);

	// The same from the files that were kept.
	for(int i = 0; i < 4; ++i) {
		favorites->setHubList(i);
		EXPECT_FALSE(favorites->isDownloading());
		EXPECT_EQ(expected[i], names());
	}
	EXPECT_EQ(4, cached);
	EXPECT_EQ(0, corrupted);

	favorites->setHubList(4);
	ASSERT_TRUE(ended());
	EXPECT_EQ(1, corrupted);
	EXPECT_EQ(4, finished);
}

// A redirect gives a download another address, on its own thread, while the window may be looking for the one that the user wants to end.
TEST_F(PublicHubListTest, a_download_can_be_looked_for_while_it_is_redirected) {
	std::map<string, string> pages { { "/5", TestServer::page(hubs("found")) } };
	for(int i = 0; i < 5; ++i) {
		pages["/" + std::to_string(i)] = TestServer::redirect("/" + std::to_string(i + 1));
	}
	TestServer server(std::move(pages));
	useLists(server.url("/0"));

	std::atomic<bool> stop { false };
	std::thread other([&stop] {
		while(!stop) {
			HttpManager::getInstance()->disconnect("http://127.0.0.1/another");
		}
	});
	for(int i = 1; i <= 10; ++i) {
		favorites->refresh(true);
		EXPECT_TRUE(ended());
		EXPECT_EQ(i, finished);
		EXPECT_EQ("found", names());
	}
	stop = true;
	other.join();
	// (Each address that a download goes on to is told, too.)
	EXPECT_EQ(60, started);
}
