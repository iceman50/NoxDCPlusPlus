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
#include <memory>
#include <thread>
#include <vector>

// A hub is used by all threads (the windows, the timer, other connections, the web interface, plugins) while one of them connects it
// again or closes it. The hub here is a socket of the test that listens on the loopback address.
#define private public
#define protected public
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/socket/BufferedSocket.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/crypto/CryptoManager.h>
#undef protected
#undef private

#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/text/Text.h>

using namespace dcpp;

namespace {

/** Greets whoever connects as an NMDC hub does and lets them in, or hangs up at once. */
class TestHub {
public:
	TestHub(bool secure, bool hangUp) : secure(secure), hangUp(hangUp), socket(Socket::TYPE_TCP) {
		socket.setV4only(true);
		socket.setLocalIp4("127.0.0.1");
		port = socket.listen("0");
		thread = std::thread([this] { run(); });
	}

	~TestHub() {
		stop = true;
		thread.join();
		for(auto& visitor: visitors) {
			BufferedSocket::putSocket(visitor->connection);
		}
	}

	string url() const { return (secure ? "nmdcs://127.0.0.1:" : "dchub://127.0.0.1:") + port; }

	std::atomic<size_t> greeted { 0 };

private:
	struct Visitor : BufferedSocketListener {
		BufferedSocket* const connection = BufferedSocket::getSocket('|', true);

		void on(Line, const string& line) noexcept override {
			const string ask = "$ValidateNick ";
			if(line.compare(0, ask.size(), ask) == 0) {
				connection->write("$Hello " + line.substr(ask.size()) + "|");
			}
		}
	};

	void run() {
		while(!stop) {
			if(!socket.wait(20, true, false).first) {
				continue;
			}
			visitors.push_back(std::make_unique<Visitor>());
			auto connection = visitors.back()->connection;
			connection->addListener(visitors.back().get());
			try {
				connection->accept(socket, secure, true);
				if(hangUp) {
					connection->disconnect(true);
				} else {
					connection->write("$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=TestHub|$HubName TestHub|");
				}
				++greeted;
			} catch(const Exception&) {
				// Gone again.
			}
		}
	}

	const bool secure, hangUp;
	Socket socket;
	string port;
	std::atomic<bool> stop { false };
	std::vector<std::unique_ptr<Visitor>> visitors;
	std::thread thread;
};

class HubConnectionTest : public ::testing::Test {
protected:
	void SetUp() override {
#ifdef _WIN32
		WSADATA data;
		ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
#endif
		Text::initialize();
		configPath = (std::filesystem::temp_directory_path() / ("dcpp-hub-connection-" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string() + PATH_SEPARATOR;
		std::filesystem::create_directories(configPath);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = configPath;
		paths[Util::PATH_NOTEPAD] = configPath + "Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		settings = SettingsManager::getInstance();
		settings->set(SettingsManager::NICK, "Me");
		settings->set(SettingsManager::LOG_SYSTEM, false);
		settings->set(SettingsManager::ALLOW_UNTRUSTED_HUBS, true);
		settings->set(SettingsManager::INCOMING_CONNECTIONS, SettingsManager::INCOMING_ACTIVE);
		settings->set(SettingsManager::BIND_ADDRESS, "127.0.0.1");
		settings->set(SettingsManager::BIND_ADDRESS6, "::1");
		settings->set(SettingsManager::TCP_PORT, 0);
		settings->set(SettingsManager::TLS_PORT, 0);
		settings->set(SettingsManager::UDP_PORT, 0);
		settings->set(SettingsManager::TLS_CERTIFICATE_FILE, configPath + "local.crt");
		settings->set(SettingsManager::TLS_PRIVATE_KEY_FILE, configPath + "local.key");
		LogManager::newInstance();
		TimerManager::newInstance();
		ConnectivityManager::newInstance();
		HashManager::newInstance();
		SearchManager::newInstance();
		ClientManager::newInstance();
		HttpManager::newInstance();
		FavoriteManager::newInstance();
		QueueManager::newInstance();
		ShareManager::newInstance();
		DownloadManager::newInstance();
		UploadManager::newInstance();
		ConnectionManager::newInstance();
		CryptoManager::newInstance();
		PluginManager::newInstance();
		UserMatchManager::newInstance();
		CryptoManager::getInstance()->loadCertificates();
		ASSERT_TRUE(CryptoManager::getInstance()->TLSOk());
	}

	void TearDown() override {
		ConnectionManager::getInstance()->shutdown();
		ConnectionManager::deleteInstance();
		EXPECT_TRUE(noSockets());
		UserMatchManager::deleteInstance();
		PluginManager::deleteInstance();
		CryptoManager::deleteInstance();
		UploadManager::deleteInstance();
		DownloadManager::deleteInstance();
		ShareManager::deleteInstance();
		QueueManager::deleteInstance();
		FavoriteManager::getInstance()->shutdown();
		FavoriteManager::deleteInstance();
		HttpManager::getInstance()->shutdown();
		HttpManager::deleteInstance();
		ClientManager::deleteInstance();
		SearchManager::deleteInstance();
		HashManager::getInstance()->shutdown();
		HashManager::deleteInstance();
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

	/** Whether every connection has ended, those of the hub's own side included. */
	static bool noSockets() {
		for(int i = 0; i < 200 && BufferedSocket::sockets > 0; ++i) {
			Thread::sleep(100);
		}
		return BufferedSocket::sockets == 0;
	}

	/** Texts of these are whole when all letters are the same. */
	static string nick(int i) { return string(40 + i % 7, static_cast<char>('a' + i % 26)); }
	static bool whole(const string& text) { return text.find_first_not_of(text.empty() ? ' ' : text[0]) == string::npos; }

	/** All that other threads do with a hub, until it is stopped. */
	void use(Client& hub) {
		while(!stop) {
			if(!whole(hub.get(HubSettings::Nick)) || !whole(hub.get(HubSettings::Description)) || !whole(hub.getPassword())) {
				++torn;
			}
			const auto address = hub.getConnectionUrl();
			if(address.find("://127.0.0.1:") == string::npos || hub.getAddress() != "127.0.0.1" || hub.getPort().empty()) {
				++torn;
			}
			const auto ip = hub.getIp();
			if(!ip.empty() && ip != "127.0.0.1") {
				++torn;
			}
			hub.getIpPort();
			hub.getEncoding();
			hub.getUserIp4();
			hub.getUserIp6();
			hub.isActive();
			hub.isDowngrade("dchub://example.invalid");
			hub.isTrusted();
			if(hub.isSecure() && hub.getTlsInfo().empty() && hub.isSecure()) {
				++torn;
			}
			hub.getCipherName();
			hub.getKeyprint();
			hub.getHubName();
			hub.getMyNick();
			hub.info();
			hub.updateUsers();
			hub.callAsync([this] { ++called; });
			if(hub.isConnected()) {
				hub.send("$Nothing|");
			}
			++used;
		}
	}

	string configPath;
	SettingsManager* settings = nullptr;
	std::atomic<bool> stop { false };
	std::atomic<size_t> torn { 0 }, called { 0 }, used { 0 };
};

} // namespace

TEST_F(HubConnectionTest, a_hub_can_be_used_while_it_connects_again) {
	for(const bool secure: { false, true }) {
		TestHub server(secure, false);
		auto hub = ClientManager::getInstance()->getClient(server.url());
		stop = false;
		std::vector<std::thread> users;
		for(int i = 0; i < 3; ++i) {
			users.emplace_back([this, hub] { use(*hub); });
		}

		for(int i = 0; i < 40; ++i) {
			settings->set(SettingsManager::NICK, nick(i));
			settings->set(SettingsManager::DESCRIPTION, nick(i + 3));
			switch(i % 4) {
			case 0: hub->connect(); break;
			case 1: hub->connectWithCredentials(nick(i + 5), nick(i + 1)); break;
			case 2: hub->disconnect(true); hub->reconnect(); break;
			case 3: hub->reconnect(); break;
			}
			// Sometimes it gets as far as the greeting, sometimes it doesn't.
			Thread::sleep(i % 5 * 5);
		}
		// The last connection stays, and works.
		for(int i = 0; i < 200 && (hub->state != Client::STATE_NORMAL || hub->getHubName() != "TestHub"); ++i) {
			Thread::sleep(50);
		}
		EXPECT_EQ(Client::STATE_NORMAL, hub->state);
		EXPECT_EQ("TestHub", hub->getHubName());
		EXPECT_EQ(secure, hub->isSecure());
		EXPECT_EQ(!secure, hub->getTlsInfo().empty());
		EXPECT_EQ("127.0.0.1", hub->getIp());
		EXPECT_EQ("127.0.0.1", hub->getConnection().localIp);
		EXPECT_NE(0, hub->getConnection().localPort);
		EXPECT_FALSE(hub->getConnection().v6);

		stop = true;
		for(auto& user: users) {
			user.join();
		}
		ClientManager::getInstance()->putClient(hub);
	}
	EXPECT_EQ(0u, torn);
	EXPECT_GT(used, 0u);
	EXPECT_GT(called, 0u);
}

// The connection that a hub makes on its own (the next address of a hub that hung up) and the user who closes the hub at that moment: the
// new connection was forgotten, and called a hub that was gone.
TEST_F(HubConnectionTest, closing_a_hub_that_goes_on_to_its_next_address_leaves_no_connection) {
	TestHub first(false, true), second(false, true), third(false, false);
	for(int i = 0; i < 120; ++i) {
		auto hub = ClientManager::getInstance()->getClient(first.url());
		hub->hubFailoverUrls = { second.url(), third.url() };
		hub->connect();
		std::this_thread::sleep_for(std::chrono::microseconds(i * 37 % 4000));
		if(i % 3 == 0) {
			// The automatic reconnect as well.
			hub->on(TimerManagerListener::Second(), GET_TICK() + 24 * 60 * 60 * 1000);
		}
		ClientManager::getInstance()->putClient(hub);
	}
	EXPECT_GT(first.greeted, 0u);
}

// Users come and go for weeks: what is known of those who are gone went only in part.
TEST_F(HubConnectionTest, the_nick_of_a_user_is_forgotten_with_the_user) {
	auto cm = ClientManager::getInstance();
	const auto known = [cm](const CID& cid) { return cm->nicks.find(cid) != cm->nicks.end(); };
	const auto add = [cm](const string& nick) {
		auto user = cm->getUser(nick, "dchub://hub.example.invalid");
		cm->nicks[user->getCID()] = std::make_pair(nick, false);
		return user;
	};
	auto held = add("Held");
	const auto heldCid = held->getCID(), goneCid = add("Gone")->getCID(), savedCid = add("Saved")->getCID();
	cm->saveUser(savedCid);
	cm->on(TimerManagerListener::Minute(), GET_TICK());
	EXPECT_TRUE(known(heldCid));
	EXPECT_FALSE(known(goneCid));
	EXPECT_TRUE(known(savedCid));
	EXPECT_EQ("Held", cm->getNick(HintedUser(held, Util::emptyString)));

	held = nullptr;
	cm->on(TimerManagerListener::Minute(), GET_TICK());
	EXPECT_FALSE(known(heldCid));
}

TEST_F(HubConnectionTest, two_who_connect_a_hub_at_once_make_one_connection) {
	TestHub server(false, false);
	for(int i = 0; i < 15; ++i) {
		auto hub = ClientManager::getInstance()->getClient(server.url());
		std::vector<std::thread> users;
		for(int j = 0; j < 3; ++j) {
			users.emplace_back([hub] {
				for(int k = 0; k < 4; ++k) {
					hub->reconnect();
				}
			});
		}
		for(auto& user: users) {
			user.join();
		}
		EXPECT_TRUE(hub->hasSocket());
		ClientManager::getInstance()->putClient(hub);
	}
	// (TearDown finds what was left over.)
}

TEST_F(HubConnectionTest, the_ports_can_be_asked_for_while_they_change) {
	auto connections = ConnectionManager::getInstance();
	auto searches = SearchManager::getInstance();
	std::vector<std::thread> users;
	std::atomic<size_t> wrong { 0 }, open { 0 };
	for(int i = 0; i < 3; ++i) {
		users.emplace_back([&] {
			while(!stop) {
				for(const auto& port: { connections->getPort(), connections->getSecurePort(), searches->getPort() }) {
					if(port.empty()) {
						continue;
					}
					const auto number = Util::toInt(port);
					if(number <= 0 || number > 65535) {
						++wrong;
					}
					++open;
				}
			}
		});
	}
	for(int i = 0; i < 6; ++i) {
		connections->listen();
		searches->listen();
		EXPECT_FALSE(connections->getPort().empty());
		EXPECT_FALSE(connections->getSecurePort().empty());
		EXPECT_FALSE(searches->getPort().empty());
		if(i % 2) {
			connections->disconnect();
			searches->disconnect();
			EXPECT_TRUE(connections->getPort().empty());
			EXPECT_TRUE(connections->getSecurePort().empty());
			EXPECT_TRUE(searches->getPort().empty());
		}
	}
	stop = true;
	for(auto& user: users) {
		user.join();
	}
	EXPECT_EQ(0u, wrong);
	EXPECT_GT(open, 0u);
}

TEST_F(HubConnectionTest, the_connection_settings_can_be_read_while_they_are_detected) {
	auto connectivity = ConnectivityManager::getInstance();
	settings->set(SettingsManager::AUTO_DETECT_CONNECTION, true);
	std::vector<std::thread> users;
	std::atomic<size_t> wrong { 0 };
	for(int i = 0; i < 3; ++i) {
		users.emplace_back([&] {
			while(!stop) {
				if(!whole(CONNSETTING(EXTERNAL_IP)) || !whole(connectivity->getStatus(false))) {
					++wrong;
				}
				CONNSETTING(INCOMING_CONNECTIONS);
				connectivity->getInformation();
			}
		});
	}
	for(int i = 0; i < 300; ++i) {
		connectivity->clearAutoSettings(false, true);
		connectivity->set(SettingsManager::EXTERNAL_IP, nick(i));
		connectivity->log(nick(i + 1), false);
	}
	EXPECT_EQ(nick(299), CONNSETTING(EXTERNAL_IP));
	EXPECT_EQ(nick(300), connectivity->getStatus(false));

	// Those who edit them afterwards start with what was detected.
	connectivity->editAutoSettings();
	EXPECT_FALSE(SETTING(AUTO_DETECT_CONNECTION));
	EXPECT_EQ(nick(299), SETTING(EXTERNAL_IP));
	EXPECT_EQ(nick(299), CONNSETTING(EXTERNAL_IP));
	stop = true;
	for(auto& user: users) {
		user.join();
	}
	EXPECT_EQ(0u, wrong);
}
