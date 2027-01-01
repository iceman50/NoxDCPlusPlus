/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <future>
#include <limits>
#include <memory>
#include <thread>
#include <type_traits>

// Exercise the real manager transitions without opening external connections.
// This follows the private-access pattern used by the share/cache tests.
#define private public
#include <dcpp/hub/ClientManager.h>
#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/connection/UserConnection.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/download/Download.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/connection/socket/BufferedSocket.h>
#undef private

#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/hash/value/TigerHash.h>
#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/modules/ADLSearch.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/UserMatchManager.h>

using namespace dcpp;

namespace {

class RecordingHub : public NmdcHub {
public:

	explicit RecordingHub(const string& url) : NmdcHub(url) { }
	void connect(const OnlineUser&, const string& token, ConnectionType type) override {
		attempts.push_back(token);
		types.push_back(type);
	}
	StringList attempts;
	vector<ConnectionType> types;
};

class ConnectionManagerTest : public ::testing::Test, public ConnectionManagerListener {
public:
	void SetUp() override {
#ifdef _WIN32
		// Some tests give connections a placeholder socket.
		WSADATA data;
		ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
#endif
		const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
		configPath = (std::filesystem::temp_directory_path() /
			("dcpp-connection-test-" + std::to_string(ticks))).string() + PATH_SEPARATOR;
		Util::PathsMap paths;
		for(auto path: { Util::PATH_USER_CONFIG, Util::PATH_USER_LOCAL, Util::PATH_GLOBAL_CONFIG,
			Util::PATH_RESOURCES, Util::PATH_LOCALE, Util::PATH_DOWNLOADS, Util::PATH_FILE_LISTS,
			Util::PATH_HUB_LISTS })
		{
			paths[path] = configPath;
		}
		paths[Util::PATH_NOTEPAD] = configPath + "Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		SettingsManager::getInstance()->set(SettingsManager::DONT_DL_ALREADY_SHARED, false);
		LogManager::newInstance();
		TimerManager::newInstance();
		ConnectivityManager::newInstance();
		SearchManager::newInstance();
		ClientManager::newInstance();
		HttpManager::newInstance();
		FavoriteManager::newInstance();
		QueueManager::newInstance();
		DownloadManager::newInstance();
		UploadManager::newInstance();
		ConnectionManager::newInstance();
		manager = ConnectionManager::getInstance();
		manager->addListener(this);
	}

	void TearDown() override {
		for(auto& peer: peers) {
			peer->fire(UserConnectionListener::Failed(), peer.get(), string("Test shutdown"));
		}
		peers.clear();
		BufferedSocket::waitShutdown();
		manager->removeListener(this);
		ConnectionManager::deleteInstance();
		DownloadManager::deleteInstance();
		UploadManager::deleteInstance();
		QueueManager::deleteInstance();
		ClientManager::getInstance()->onlineUsers.clear();
		onlineUsers.clear();
		hubs.clear();
		FavoriteManager::getInstance()->shutdown();
		FavoriteManager::deleteInstance();
		HttpManager::getInstance()->shutdown();
		HttpManager::deleteInstance();
		ClientManager::deleteInstance();
		SearchManager::deleteInstance();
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

	UserPtr user(uint8_t id) {
		uint8_t bytes[CID::SIZE] = { 0 };
		bytes[0] = id;
		return UserPtr(new User(CID(bytes)));
	}

	UserConnection* peer(const UserPtr& user, const string& token, bool nmdc, bool upload, bool mcn = false) {
		auto uc = manager->getConnection(nmdc, false);
		peers.emplace_back(uc);
		uc->setUser(user);
		uc->setToken(token);
		uc->setHubUrl("dchub://one.example");
		uc->setFlag(upload ? UserConnection::FLAG_UPLOAD : UserConnection::FLAG_DOWNLOAD);
		uc->setFlag(UserConnection::FLAG_SUPPORTS_ADCGET);
		uc->setFlag(UserConnection::FLAG_SUPPORTS_TTHF);
		if(mcn) { uc->setFlag(UserConnection::FLAG_SUPPORTS_MCN1); }
		return uc;
	}

	OnlineUser& online(const UserPtr& user, const string& hub) {
		hubs.emplace_back(new RecordingHub(hub));
		onlineUsers.emplace_back(new OnlineUser(user, *hubs.back(), 1));
		ClientManager::getInstance()->onlineUsers.emplace(user->getCID(), onlineUsers.back().get());
		return *onlineUsers.back();
	}

	UserConnection* pmPeer(const UserPtr& user, const string& token, bool incoming = false) {
		auto uc = peer(user, token, false, false);
		uc->unsetFlag(UserConnection::FLAG_DOWNLOAD);
		uc->setFlag(UserConnection::FLAG_PM);
		if(incoming) uc->setFlag(UserConnection::FLAG_INCOMING);
		return uc;
	}

	void queueFile(const UserPtr& user, const string& hub) {
		// Queue while offline so the test can control connection creation and time.
		QueueManager::getInstance()->add(configPath + "file-" + user->getCID().toBase32(),
			1024 * 1024, TTHValue(), HintedUser(user, hub));
		user->setFlag(User::ONLINE);
	}

	void on(ConnectionManagerListener::Connected, ConnectionQueueItem* cqi, UserConnection* uc) noexcept override {
		EXPECT_EQ(cqi->getToken(), uc->getToken());
		EXPECT_EQ(cqi->getUser().user, uc->getUser());
		++connected;
	}
	void on(ConnectionManagerListener::Failed, ConnectionQueueItem*, const string& error) noexcept override {
		failures.push_back(error);
	}

	ConnectionManager* manager = nullptr;
	string configPath;
	vector<unique_ptr<UserConnection>> peers;
	vector<unique_ptr<RecordingHub>> hubs;
	vector<unique_ptr<OnlineUser>> onlineUsers;
	StringList failures;
	int connected = 0;
};

} // namespace

TEST(testconnections, repeated_nmdc_expectations_remain_valid) {
	ExpectedMap expected;
	expected.add("Alice", "Me", "dchub://hub.example", 0);
	expected.add("Alice", "Me", "DCHUB://HUB.example", 0);
	expected.add("Bob", "Me", "dchub://hub.example", 0);
	EXPECT_EQ(1U, expected.count("Alice"));
	EXPECT_EQ("dchub://hub.example", expected.remove("Alice").second);
	EXPECT_EQ("dchub://hub.example", expected.remove("Bob").second);
	EXPECT_TRUE(expected.remove("Alice").second.empty());
}

TEST(testconnections, the_same_nmdc_nick_on_two_hubs_is_expected_from_both) {
	// Without a referrer, connections take the hubs in the order they were asked.
	ExpectedMap expected;
	expected.add("Alice", "Me", "dchub://one.example", 0);
	expected.add("Alice", "Me1", "dchub://two.example", 0);
	EXPECT_EQ(2U, expected.count("Alice"));
	EXPECT_EQ(StringPair("Me", "dchub://one.example"), expected.remove("Alice"));
	EXPECT_EQ(StringPair("Me1", "dchub://two.example"), expected.remove("Alice"));
	EXPECT_TRUE(expected.remove("Alice").second.empty());

	// The hub a peer names in its $Lock comes first, however it is written.
	expected.add("Alice", "Me", "dchub://one.example", 0);
	expected.add("Alice", "Me", "dchub://two.example:411", 0);
	EXPECT_EQ("dchub://two.example:411", expected.remove("Alice", "TWO.example").second);
	EXPECT_EQ("dchub://one.example", expected.remove("Alice", "dchub://two.example").second);

	// A hub that wasn't asked doesn't take one; asking a hub again puts it behind the others.
	expected.add("Alice", "Me", "dchub://one.example", 0);
	expected.add("Alice", "Me", "dchub://two.example", 0);
	expected.add("Alice", "Me", "dchub://one.example", 0);
	EXPECT_EQ("dchub://two.example", expected.remove("Alice", "three.example:411").second);
	EXPECT_EQ("dchub://one.example", expected.remove("Alice").second);
}

TEST(testconnections, nmdc_expectations_expire_after_three_minutes) {
	ExpectedMap expected;
	expected.add("Alice", "Me", "dchub://one.example", 1000);
	expected.add("Bob", "Me", "dchub://one.example", 2000);
	expected.expire(1000 + ExpectedMap::EXPIRY - 1);
	EXPECT_EQ(1U, expected.count("Alice"));
	expected.expire(1000 + ExpectedMap::EXPIRY);
	EXPECT_EQ(0U, expected.count("Alice"));
	EXPECT_EQ(1U, expected.count("Bob"));

	// Asking again restarts the wait.
	expected.add("Bob", "Me", "dchub://one.example", 2000 + ExpectedMap::EXPIRY - 1);
	expected.expire(2000 + ExpectedMap::EXPIRY);
	EXPECT_EQ(1U, expected.count("Bob"));
}

TEST(testconnections, nmdc_hub_addresses_compare_without_protocol_case_or_default_port) {
	EXPECT_TRUE(ExpectedMap::isSameHub("dchub://Hub.Example", "hub.example:411"));
	EXPECT_TRUE(ExpectedMap::isSameHub("nmdcs://hub.example:4111/", "NMDCS://HUB.EXAMPLE:4111"));
	EXPECT_TRUE(ExpectedMap::isSameHub("dchub://[2001:db8::1]", "[2001:db8::1]:411"));
	EXPECT_FALSE(ExpectedMap::isSameHub("dchub://hub.example:412", "hub.example"));
	EXPECT_FALSE(ExpectedMap::isSameHub("dchub://hub.example", "other.example"));
	EXPECT_FALSE(ExpectedMap::isSameHub("dchub://hub.example", ""));
}

TEST(testconnections, refused_connections_are_logged_once_per_hub_then_counted) {
	RefusedConnections refused;
	const uint64_t minute = 60 * 1000;

	// The first from each hub is logged at once; the rest are counted.
	EXPECT_TRUE(refused.add("flood.example:411", 0));
	EXPECT_TRUE(refused.add("", 0));
	for(int i = 0; i < 12; ++i) {
		EXPECT_FALSE(refused.add("flood.example:411", 1000));
	}
	EXPECT_FALSE(refused.add("", 1000));

	auto counts = refused.flush(minute);
	ASSERT_EQ(2U, counts.size());
	EXPECT_EQ(make_pair(string(), size_t(1)), counts[0]);
	EXPECT_EQ(make_pair(string("flood.example:411"), size_t(12)), counts[1]);
	EXPECT_GE(counts[1].second, RefusedConnections::FLOOD);

	// Counted once; a hub stays known while it is quiet for less than two minutes.
	EXPECT_TRUE(refused.flush(2 * minute).empty());
	EXPECT_FALSE(refused.add("flood.example:411", 2 * minute));
	EXPECT_EQ(1U, refused.flush(3 * minute).size());

	// Then it is forgotten, and its next connection is logged again.
	refused.flush(6 * minute);
	EXPECT_TRUE(refused.add("flood.example:411", 6 * minute));
	EXPECT_TRUE(refused.add("", 6 * minute));
}

TEST(testconnections, refused_connections_from_too_many_hubs_are_counted_together) {
	RefusedConnections refused;
	for(size_t i = 0; i < RefusedConnections::MAX_HUBS; ++i) {
		EXPECT_TRUE(refused.add("hub" + Util::toString(static_cast<int>(i)) + ".example:411", 0));
	}
	EXPECT_FALSE(refused.add("one-more.example:411", 0));
	EXPECT_FALSE(refused.add("and-another.example:411", 0));
	EXPECT_FALSE(refused.add("hub0.example:411", 0));

	auto counts = refused.flush(1000);
	ASSERT_EQ(2U, counts.size());
	EXPECT_EQ(make_pair(RefusedConnections::OTHER_HUBS, size_t(2)), counts[0]);
	EXPECT_EQ(make_pair(string("hub0.example:411"), size_t(1)), counts[1]);
}

TEST_F(ConnectionManagerTest, duplicate_named_user_rules_keep_independent_appearance_sources) {
	UserMatchManager::newInstance();
	struct Cleanup { ~Cleanup() { UserMatchManager::deleteInstance(); } } cleanup;
	auto matching = UserMatchManager::getInstance();
	UserMatch alice, bob, background;
	alice.name = bob.name = background.name = "Friends";
	auto nickRule = [](UserMatch& match, const string& nick) {
		UserMatch::Rule rule;
		rule.field = UserMatch::Rule::NICK;
		rule.pattern = nick;
		rule.setMethod(StringMatch::EXACT);
		match.addRule(std::move(rule));
	};
	nickRule(alice, "Alice");
	nickRule(bob, "Bob");
	alice.style.textColor = 0x0000ff;
	bob.style.textColor = 0xff0000;
	bob.style.font = "Segoe UI,-16,700,0,1";
	background.style.bgColor = 0xeeeeee;
	matching->setList({ alice, bob, background }, false);
	auto& onlineBob = online(user(1), "dchub://styles.example");
	onlineBob.getIdentity().setNick("Bob");
	matching->match(onlineBob);
	const auto style = onlineBob.getIdentity().getStyle();
	EXPECT_EQ(bob.style.textColor, style.textColor);
	EXPECT_EQ(bob.styleId, style.textSource);
	EXPECT_EQ(bob.styleId, style.fontSource);
	EXPECT_EQ(background.styleId, style.bgSource);
	EXPECT_EQ(bob.style.font, matching->getStyle(style.fontSource).font);
	EXPECT_EQ(background.style.bgColor, matching->getStyle(style.bgSource).bgColor);
	bob.name = "Renamed";
	bob.style.textColor = 0x00ff00;
	matching->setList({ background, bob, alice }, false);
	EXPECT_EQ(bob.style.textColor, matching->getStyle(style.textSource).textColor);
	matching->setList({ alice, alice }, false);
	const auto cloned = matching->getList();
	EXPECT_NE(cloned[0].styleId, cloned[1].styleId);
	EXPECT_EQ(-1, matching->getStyle(style.textSource).textColor);
}

TEST_F(ConnectionManagerTest, saved_user_matchers_with_unknown_rules_are_left_out) {
	UserMatchManager::newInstance();
	struct Cleanup { ~Cleanup() { UserMatchManager::deleteInstance(); } } cleanup;
	SimpleXML xml;
	xml.fromXML("<DCPlusPlus><UserMatches>"
		"<UserMatch Name=\"Good\"><Rule Field=\"3\" Method=\"1\">adc://one.example</Rule><Rule Field=\"0\">Bob</Rule></UserMatch>"
		"<UserMatch Name=\"Too large\"><Rule Field=\"0\" Method=\"1\">Bob</Rule><Rule Field=\"4\" Method=\"1\">x</Rule></UserMatch>"
		"<UserMatch Name=\"Largest\"><Rule Field=\"2147483647\" Method=\"1\">x</Rule></UserMatch>"
		"<UserMatch Name=\"Negative\"><Rule Field=\"-1\" Method=\"1\">x</Rule><Rule Field=\"0\" Method=\"1\">Bob</Rule></UserMatch>"
		"<UserMatch Name=\"Method\"><Rule Field=\"0\" Method=\"3\">Bob</Rule></UserMatch>"
		"<UserMatch Name=\"No rules\"></UserMatch>"
		"</UserMatches></DCPlusPlus>");
	ASSERT_TRUE(xml.findChild("DCPlusPlus"));
	xml.stepIn();
	SettingsManager::getInstance()->fire(SettingsManagerListener::Load(), xml);
	const auto list = UserMatchManager::getInstance()->getList();
	ASSERT_EQ(2U, list.size());
	EXPECT_EQ("Good", list[0].name);
	ASSERT_EQ(2U, list[0].rules.size());
	EXPECT_EQ(UserMatch::Rule::HUB_ADDRESS, list[0].rules[0].field);
	EXPECT_EQ(StringMatch::PARTIAL, list[0].rules[1].getMethod());
	EXPECT_EQ("No rules", list[1].name);
}

TEST_F(ConnectionManagerTest, adl_search_limits_may_be_of_any_size) {
	ADLSearchManager::newInstance();
	struct Cleanup { ~Cleanup() { ADLSearchManager::deleteInstance(); } } cleanup;
	const auto finds = [&](int64_t least, int64_t most) {
		ADLSearch search;
		search.searchString = "file";
		search.minFileSize = least;
		search.maxFileSize = most;
		search.typeFileSize = ADLSearch::SizeKibiBytes;
		ADLSearchManager::getInstance()->collection = { search };
		DirectoryListing listing(HintedUser(user(1), "adc://adl.example"));
		listing.updateXML("<FileListing Version=\"1\" CID=\"" + user(1)->getCID().toBase32() + "\" Base=\"/\">"
			"<File Name=\"file.bin\" Size=\"2049\" TTH=\"" + string(39, 'A') + "\"/></FileListing>");
		ADLSearchManager::getInstance()->matchListing(listing);
		return !listing.getRoot()->directories.empty();
	};
	EXPECT_TRUE(finds(-1, -1));
	EXPECT_TRUE(finds(0, 3));
	EXPECT_TRUE(finds(2, -1));
	EXPECT_FALSE(finds(3, -1));
	EXPECT_FALSE(finds(-1, 2));
	EXPECT_FALSE(finds(-1, 0));
	// These would become 0 or negative as bytes.
	for(auto size: { int64_t(1) << 54, int64_t(1) << 53, std::numeric_limits<int64_t>::max() }) {
		EXPECT_FALSE(finds(size, -1)) << size;
		EXPECT_TRUE(finds(-1, size)) << size;
	}
}

TEST_F(ConnectionManagerTest, user_styles_refresh_without_replacing_identity_snapshots) {
	UserMatchManager::newInstance();
	struct Cleanup { ~Cleanup() { UserMatchManager::deleteInstance(); } } cleanup;
	auto matching = UserMatchManager::getInstance();
	UserMatch first, fallback, unrelated;
	first.name = fallback.name = unrelated.name = "Duplicate name";
	first.setFlag(UserMatch::IGNORE_CHAT);
	first.style.textColor = 0x112233;
	fallback.style.textColor = 0x445566;
	fallback.style.bgColor = 0x778899;
	UserMatch::Rule rule;
	rule.field = UserMatch::Rule::NICK;
	rule.pattern = "Someone else";
	rule.setMethod(StringMatch::EXACT);
	unrelated.addRule(std::move(rule));
	unrelated.style.textColor = 0xffffff;
	matching->setList({ unrelated, first, fallback }, false);
	auto& bob = online(user(1), "dchub://styles.example");
	bob.getIdentity().setNick("Bob");
	matching->match(bob);
	const auto snapshot = bob.getIdentity().getStyle();
	ASSERT_EQ(2U, snapshot.matchingStyles.size());
	EXPECT_EQ(first.style.textColor, snapshot.textColor);
	EXPECT_TRUE(bob.getIdentity().noChat());

	// Remove the first override: the lower priority rule must supply the new color.
	// Add a previously absent font and background to that same first rule.
	first.style.textColor = -1;
	first.style.font = "Segoe UI,-16,700,0,1";
	first.style.bgColor = 0x123456;
	fallback.style.textColor = 0xaabbcc;
	matching->setList({ unrelated, first, fallback }, false);
	auto resolved = matching->resolveStyle(snapshot);
	EXPECT_EQ(fallback.style.textColor, resolved.textColor);
	EXPECT_EQ(first.style.bgColor, resolved.bgColor);
	EXPECT_EQ(first.style.font, resolved.font);
	EXPECT_EQ(fallback.styleId, resolved.textSource);
	EXPECT_EQ(first.styleId, resolved.bgSource);
	EXPECT_EQ(0x112233, bob.getIdentity().getStyle().textColor);
	EXPECT_TRUE(bob.getIdentity().noChat());

	// Pending old snapshots must also honor reordered and deleted definitions.
	matching->setList({ fallback, first, unrelated }, false);
	EXPECT_EQ(fallback.style.bgColor, matching->resolveStyle(snapshot).bgColor);
	matching->setList({ unrelated }, false);
	resolved = matching->resolveStyle(snapshot);
	EXPECT_EQ(-1, resolved.textColor);
	EXPECT_EQ(-1, resolved.bgColor);
	EXPECT_TRUE(resolved.font.empty());

	// Even a match with no original visual fields can acquire themed overrides.
	first.style = Style();
	matching->setList({ first }, false);
	matching->match(bob);
	const auto emptySnapshot = bob.getIdentity().getStyle();
	first.style.textColor = 0xabcdef;
	matching->setList({ first }, false);
	EXPECT_EQ(first.style.textColor, matching->resolveStyle(emptySnapshot).textColor);

	Style literal;
	literal.textColor = 0x010203;
	EXPECT_EQ(literal.textColor, matching->resolveStyle(literal).textColor);
}

TEST_F(ConnectionManagerTest, nmdc_transfers_to_multiple_users_have_independent_ids) {
	StringSet downloadTokens, uploadTokens;
	for(uint8_t id = 1; id <= 4; ++id) {
		auto u = user(id);
		auto token = manager->getCQI(HintedUser(u, "dchub://one.example"), CONNECTION_TYPE_DOWNLOAD).getToken();
		auto down = peer(u, "MyNick", true, false);
		manager->addDownloadConnection(down);
		ASSERT_TRUE(down->isSet(UserConnection::FLAG_ASSOCIATED));
		EXPECT_EQ(token, down->getToken());
		downloadTokens.insert(down->getToken());
		manager->onDownloadStarted(*down);
		EXPECT_TRUE(manager->downloads.back().getRunning());
		auto up = peer(u, "MyNick", true, true);
		manager->addNewConnection(up, CONNECTION_TYPE_UPLOAD);
		ASSERT_TRUE(up->isSet(UserConnection::FLAG_ASSOCIATED));
		uploadTokens.insert(up->getToken());
	}
	EXPECT_EQ(8, connected);
	EXPECT_EQ(4U, downloadTokens.size());
	EXPECT_EQ(4U, uploadTokens.size());
	EXPECT_EQ(0U, downloadTokens.count("MyNick"));
	EXPECT_EQ(0U, uploadTokens.count("MyNick"));

	peers.front()->fire(UserConnectionListener::Failed(), peers.front().get(), string("Connection lost"));
	EXPECT_EQ(ConnectionQueueItem::WAITING, manager->downloads.front().getState());
	for(size_t i = 1; i < manager->downloads.size(); ++i) {
		EXPECT_EQ(ConnectionQueueItem::ACTIVE, manager->downloads[i].getState());
	}
}

TEST_F(ConnectionManagerTest, ccpm_crossing_connections_converge_regardless_of_arrival_order) {
	SettingsManager::getInstance()->set(SettingsManager::ENABLE_CCPM, true);
	auto alice = user(1), bob = user(2);
	// Opposite endpoints observe opposite handshake completion orders.
	auto aFirst = pmPeer(alice, "200", true);
	auto bFirst = pmPeer(bob, "100", true);
	manager->addNewConnection(aFirst, CONNECTION_TYPE_PM);
	manager->addNewConnection(bFirst, CONNECTION_TYPE_PM);
	auto aSecond = pmPeer(alice, "100");
	auto bSecond = pmPeer(bob, "200");
	manager->addNewConnection(aSecond, CONNECTION_TYPE_PM);
	manager->addNewConnection(bSecond, CONNECTION_TYPE_PM);
	EXPECT_TRUE(aSecond->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_FALSE(bSecond->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(3, connected);
	// A superseded channel's late failure must not remove the winner.
	aFirst->fire(UserConnectionListener::Failed(), aFirst, string("Duplicate channel closed"));
	EXPECT_TRUE(manager->isPMConnectionActive(alice, aSecond->getToken()));
	EXPECT_TRUE(manager->isPMConnectionActive(bob, bFirst->getToken()));
}

TEST_F(ConnectionManagerTest, ccpm_hub_rendezvous_expires_once_after_thirty_seconds) {
	auto alice = ClientManager::getInstance()->getUser(user(91)->getCID());
	auto& presence = online(alice, "adcs://one.example");
	manager->addToken("pending-pm", presence, CONNECTION_TYPE_PM);
	manager->addToken("pending-download", presence, CONNECTION_TYPE_DOWNLOAD);
	manager->addToken("pending-private-file", presence, CONNECTION_TYPE_PRIVATE);
	const auto started = manager->findToken("pending-pm", alice->getCID())->second.created;
	manager->on(TimerManagerListener::Second(), started + ConnectionManager::PM_CONNECT_TIMEOUT - 1);
	EXPECT_TRUE(failures.empty());
	EXPECT_EQ(3U, manager->tokens.size());
	manager->on(TimerManagerListener::Second(), started + ConnectionManager::PM_CONNECT_TIMEOUT);
	ASSERT_EQ(1U, failures.size());
	EXPECT_NE(string::npos, failures.front().find("timed out"));
	EXPECT_EQ(2U, manager->tokens.size());
	manager->on(TimerManagerListener::Second(), started + ConnectionManager::PM_CONNECT_TIMEOUT + 1000);
	EXPECT_EQ(1U, failures.size());
}

TEST_F(ConnectionManagerTest, a_request_is_forgotten_when_its_user_does_not_come) {
	auto alice = user(93);
	auto& presence = online(alice, "adcs://one.example");
	manager->addToken("theirs", presence, CONNECTION_TYPE_LAST);
	manager->addToken("ours", presence, CONNECTION_TYPE_DOWNLOAD);
	const auto started = manager->findToken("theirs", alice->getCID())->second.created;
	manager->on(TimerManagerListener::Second(), started + ConnectionManager::REQUEST_TIMEOUT - 1);
	EXPECT_EQ(2U, manager->tokens.size());
	manager->on(TimerManagerListener::Second(), started + ConnectionManager::REQUEST_TIMEOUT);
	EXPECT_EQ(manager->tokens.end(), manager->findToken("theirs", alice->getCID()));
	EXPECT_NE(manager->tokens.end(), manager->findToken("ours", alice->getCID()));
	EXPECT_TRUE(failures.empty());
}

TEST_F(ConnectionManagerTest, the_users_of_an_adc_hub_cannot_ask_without_end) {
	auto alice = user(94), bob = user(95);
	auto& a = online(alice, "adcs://one.example");
	auto& b = online(bob, "adcs://one.example");
	auto& elsewhere = online(alice, "adcs://two.example");

	// As many as a download in segments may need, and not more.
	SettingsManager::getInstance()->set(SettingsManager::MAX_MCN_UPLOADS, 2);
	size_t asked = 0;
	while(asked < 1000 && manager->mayAsk(a, "token" + std::to_string(asked))) ++asked;
	EXPECT_EQ(ConnectionManager::perUser(), asked);
	EXPECT_GE(asked, 10U);
	EXPECT_LE(asked, 20U);
	EXPECT_TRUE(manager->mayAsk(b, "token"));
	EXPECT_TRUE(manager->mayAsk(elsewhere, "token"));
	SettingsManager::getInstance()->set(SettingsManager::MAX_MCN_UPLOADS, 30);
	EXPECT_GE(ConnectionManager::perUser(), 60U);
	EXPECT_TRUE(manager->mayAsk(a, "token"));

	// What they ask with is kept.
	EXPECT_TRUE(manager->mayAsk(b, string(ConnectionManager::MAX_TOKEN, 'x')));
	EXPECT_FALSE(manager->mayAsk(b, string(ConnectionManager::MAX_TOKEN + 1, 'x')));

	// A hub that makes up users doesn't get more for it, takes nothing from the other hubs, and does not fill the memory.
	auto& client = a.getClient();
	size_t strangers = 0;
	for(uint32_t i = 0; i < ConnectionManager::MAX_REQUESTS * 2; ++i) {
		uint8_t bytes[CID::SIZE] = { 0, 1 };
		memcpy(bytes + 2, &i, sizeof(i));
		OnlineUser stranger(new User(CID(bytes)), client, 2);
		if(manager->mayAsk(stranger, "token")) ++strangers;
	}
	EXPECT_GT(strangers, ConnectionManager::MAX_REQUESTS - 100);
	EXPECT_LT(strangers, ConnectionManager::MAX_REQUESTS);
	EXPECT_LT(manager->requestLimiter.entries.size(), ConnectionManager::MAX_REQUESTS + 10);
	EXPECT_FALSE(manager->mayAsk(b, "token"));
	EXPECT_TRUE(manager->mayAsk(elsewhere, "token"));

	manager->on(TimerManagerListener::Minute(), GET_TICK() + ConnectLimiter::WINDOW);
	EXPECT_TRUE(manager->requestLimiter.entries.empty());
	EXPECT_TRUE(manager->mayAsk(b, "token"));
}

TEST_F(ConnectionManagerTest, a_hub_cannot_make_us_connect_without_end) {
	const string hub = "adc://one.example", ip = "198.51.100.7";
	SettingsManager::getInstance()->set(SettingsManager::MAX_MCN_UPLOADS, 2);
	const auto count = [&](const string& ip, const string& port, bool nmdc) {
		size_t ret = 0;
		while(ret < 1000 && manager->mayConnect(ip, port, false, hub, nmdc)) ++ret;
		return ret;
	};
	EXPECT_EQ(ConnectLimiter::PER_ENDPOINT, count(ip, "412", true));
	EXPECT_EQ(ConnectionManager::perUser(), count(ip, "413", false));
	// All ports of one address together have a limit, and the ports beyond it are not kept.
	size_t more = 0;
	for(int port = 1; port <= 5000; ++port) {
		if(manager->mayConnect(ip, std::to_string(port), false, hub, false)) ++more;
	}
	EXPECT_EQ(ConnectLimiter::PER_ADDRESS - ConnectLimiter::PER_ENDPOINT - ConnectionManager::perUser(), more);
	EXPECT_LT(manager->connectLimiter.entries.size(), 100U);

	// Who lets a user have many connections at a time gets them all from the one address, too.
	SettingsManager::getInstance()->set(SettingsManager::MAX_MCN_UPLOADS, 50);
	EXPECT_GT(ConnectionManager::perUser(), 2 * ConnectLimiter::PER_ADDRESS);
	EXPECT_EQ(ConnectionManager::perUser(), count("198.51.100.9", "413", false));
	SettingsManager::getInstance()->set(SettingsManager::MAX_MCN_UPLOADS, 2);

	// However an address is written, it is the same one.
	size_t spelled = 0;
	for(const auto text: { "2001:db8::7", "2001:DB8::7", "2001:0db8::0007", "2001:db8:0::7", "2001:db8:0:0:0:0:0:7", "2001:db8::0.0.0.7" }) {
		spelled += count(text, "412", false);
	}
	EXPECT_EQ(ConnectionManager::perUser(), spelled);
	EXPECT_EQ(ConnectionManager::perUser(), count("2001:db8::8", "412", false));
	EXPECT_EQ(ConnectionManager::perUser(), count("::ffff:198.51.100.20", "412", false));
	EXPECT_EQ(0U, count("198.51.100.20", "412", false));

	// The other address of the hub counts too, and a hub can't ask for it again and again.
	EXPECT_FALSE(manager->mayValidate(ip, "411", hub));
	size_t validations = 0;
	for(int host = 1; host < 200; ++host) {
		if(manager->mayValidate("203.0.113." + std::to_string(host), "411", hub)) ++validations;
	}
	EXPECT_LE(validations, ConnectLimiter::PER_ENDPOINT);
	EXPECT_GE(validations, 3U);
	EXPECT_TRUE(manager->mayValidate("203.0.113.1", "411", "adc://two.example"));

	// What a hub has for all addresses together.
	size_t all = 0;
	for(int host = 0; host < 5000; ++host) {
		if(manager->mayConnect("198.18." + std::to_string(host / 250) + '.' + std::to_string(host % 250 + 1), "412", false, "adc://three.example", false)) ++all;
	}
	EXPECT_EQ(ConnectionManager::MAX_REQUESTS, all);
	EXPECT_LT(manager->connectLimiter.entries.size(), 2 * ConnectionManager::MAX_REQUESTS + 100);

	// Connections that don't get anywhere, to ever new addresses.
	const auto pending = [&](bool nmdc) {
		for(size_t i = 0; i < ConnectionManager::MAX_PENDING; ++i) {
			ASSERT_TRUE(manager->mayConnect("192.0.2." + std::to_string(i), "412", false, hub, nmdc)) << i;
			auto uc = manager->getConnection(nmdc, false);
			if(nmdc) uc->setFlag(UserConnection::FLAG_NMDC);
			peers.emplace_back(uc);
		}
		EXPECT_FALSE(manager->mayConnect("192.0.2.250", "412", false, hub, nmdc));
	};
	pending(false);
	EXPECT_TRUE(manager->mayConnect("192.0.2.251", "412", false, hub, true));
	pending(true);
	peers.back()->setFlag(UserConnection::FLAG_ASSOCIATED);
	EXPECT_TRUE(manager->mayConnect("192.0.2.252", "412", false, hub, true));
}

TEST_F(ConnectionManagerTest, a_hub_cannot_send_our_search_results_to_somebody_without_end) {
	size_t answers = 0;
	while(answers < 1000 && manager->mayAnswer("198.51.100.7", "dchub://one.example")) ++answers;
	EXPECT_EQ(ConnectionManager::MAX_ANSWERS, answers);
	EXPECT_FALSE(manager->mayAnswer("::ffff:198.51.100.7", "dchub://one.example"));
	EXPECT_TRUE(manager->mayAnswer("198.51.100.8", "dchub://one.example"));
	for(size_t i = 0; i < 3 * ConnectionManager::MAX_HUB_ANSWERS; ++i) {
		if(manager->mayAnswer("198.18." + std::to_string(i / 250) + '.' + std::to_string(i % 250 + 1), "dchub://one.example")) ++answers;
	}
	EXPECT_EQ(ConnectionManager::MAX_HUB_ANSWERS, answers + 1);
	EXPECT_LT(manager->answerLimiter.entries.size(), 2 * ConnectionManager::MAX_HUB_ANSWERS + 100);
	EXPECT_TRUE(manager->mayAnswer("198.51.100.8", "dchub://two.example"));
}

TEST_F(ConnectionManagerTest, a_hub_cannot_fill_the_log) {
	struct Lines : LogManagerListener {
		void on(Message, const LogMessagePtr& message) noexcept override { all.push_back(message->getText()); }
		StringList all;
	} lines;
	LogManager::getInstance()->addListener(&lines);
	for(int i = 0; i < 1000; ++i) {
		EXPECT_FALSE(manager->nmdcConnect("127.0.0.1", string(100000, 'x') + std::to_string(i), "me", "dchub://one.example", Text::utf8));
	}
	EXPECT_EQ(ConnectLimiter::PER_ENDPOINT + 1, lines.all.size());
	manager->nmdcConnect("127.0.0.1", "0", "me", "dchub://two.example", Text::utf8);
	EXPECT_EQ(ConnectLimiter::PER_ENDPOINT + 2, lines.all.size());
	for(const auto& line: lines.all) {
		EXPECT_LT(line.size(), 400U);
	}
	manager->on(TimerManagerListener::Minute(), GET_TICK() + ConnectLimiter::WINDOW);
	const auto before = lines.all.size();
	manager->nmdcConnect("127.0.0.1", "0", "me", "dchub://one.example", Text::utf8);
	EXPECT_EQ(before + 1, lines.all.size());
	LogManager::getInstance()->removeListener(&lines);
}

TEST_F(ConnectionManagerTest, a_hub_cannot_fill_the_memory_with_commands) {
	auto* favorites = FavoriteManager::getInstance();
	const string hub = "dchub://one.example", other = "dchub://two.example";
	const auto add = [&](const string& name, const string& command, const string& hub) {
		favorites->addUserCommand(UserCommand::TYPE_RAW, UserCommand::CONTEXT_HUB, UserCommand::FLAG_NOSAVE, name, command, "", hub);
	};
	const auto count = [&](const string& hub) { return favorites->getUserCommands(UserCommand::CONTEXT_HUB, { hub }).size(); };
	add(string(1025, '/'), "x", hub);
	EXPECT_EQ(0U, count(hub));
	add(string(1024, 'a'), "x", hub);
	EXPECT_EQ(1U, count(hub));

	const string command(100 * 1024, 'x');
	for(int i = 0; i < 100; ++i) {
		add("command " + std::to_string(i), command, hub);
	}
	EXPECT_EQ(1U + 20U, count(hub));
	// A command that is there can change, if it still fits.
	add("command 0", string(500 * 1024, 'y'), hub);
	EXPECT_EQ(1U + 20U, count(hub));
	add("command 0", "short", hub);
	add("one more", "short", hub);
	EXPECT_EQ(1U + 20U + 1U, count(hub));
	const auto commands = favorites->getUserCommands(UserCommand::CONTEXT_HUB, { hub });
	EXPECT_EQ("short", commands[1].getCommand());

	for(int i = 0; i < 6000; ++i) {
		add("command " + std::to_string(i), "x", other);
	}
	EXPECT_EQ(5000U, count(other));
	favorites->removeUserCommand(hub);
	favorites->removeUserCommand(other);
}

TEST_F(ConnectionManagerTest, cancelling_ccpm_preserves_other_peers_hubs_and_transfer_tokens) {
	auto alice = user(91), bob = user(92);
	auto& a = online(alice, "adcs://one.example");
	auto& b = online(bob, "adcs://one.example");
	manager->addToken("shared", a, CONNECTION_TYPE_PM);
	manager->addToken("shared", b, CONNECTION_TYPE_PM);
	manager->addToken("download", a, CONNECTION_TYPE_DOWNLOAD);
	manager->cancelPMConnect(HintedUser(alice, "adcs://other.example"), "shared");
	EXPECT_EQ(3U, manager->tokens.size());
	manager->cancelPMConnect(HintedUser(alice, a.getClient().getHubUrl()), "shared");
	EXPECT_EQ(2U, manager->tokens.size());
	EXPECT_EQ(manager->tokens.end(), manager->findToken("shared", alice->getCID()));
	EXPECT_NE(manager->tokens.end(), manager->findToken("shared", bob->getCID()));
	manager->cancelPMConnect(HintedUser(alice, a.getClient().getHubUrl()), "download");
	EXPECT_EQ(2U, manager->tokens.size());
}

TEST_F(ConnectionManagerTest, ccpm_duplicate_token_is_not_admitted_twice) {
	SettingsManager::getInstance()->set(SettingsManager::ENABLE_CCPM, true);
	auto alice = user(1);
	auto first = pmPeer(alice, "100");
	auto duplicate = pmPeer(alice, "100");
	manager->addNewConnection(first, CONNECTION_TYPE_PM);
	manager->addNewConnection(duplicate, CONNECTION_TYPE_PM);
	EXPECT_EQ(1, connected);
	EXPECT_FALSE(duplicate->isSet(UserConnection::FLAG_ASSOCIATED));
}

TEST_F(ConnectionManagerTest, ccpm_equal_tokens_use_the_tcp_initiator_as_tiebreaker) {
	SettingsManager::getInstance()->set(SettingsManager::ENABLE_CCPM, true);
	auto alice = user(1);
	const bool preferIncoming = alice->getCID().toBase32() < ClientManager::getInstance()->getMyCID().toBase32();
	auto first = pmPeer(alice, "100", !preferIncoming);
	auto preferred = pmPeer(alice, "100", preferIncoming);
	manager->addNewConnection(first, CONNECTION_TYPE_PM);
	manager->addNewConnection(preferred, CONNECTION_TYPE_PM);
	EXPECT_EQ(2, connected);
	EXPECT_TRUE(manager->isPMConnectionActive(alice, preferred->getToken()));
	EXPECT_FALSE(manager->isPMConnectionActive(alice, first->getToken()));
}

TEST_F(ConnectionManagerTest, ccpm_other_hub_cannot_supersede_the_selected_route) {
	SettingsManager::getInstance()->set(SettingsManager::ENABLE_CCPM, true);
	auto alice = user(1);
	auto first = pmPeer(alice, "200");
	auto otherHub = pmPeer(alice, "100");
	otherHub->setHubUrl("adcs://other.example");
	manager->addNewConnection(first, CONNECTION_TYPE_PM);
	manager->addNewConnection(otherHub, CONNECTION_TYPE_PM);
	EXPECT_EQ(1, connected);
	EXPECT_TRUE(manager->isPMConnectionActive(alice, first->getToken()));
	EXPECT_FALSE(otherHub->isSet(UserConnection::FLAG_ASSOCIATED));
}

TEST_F(ConnectionManagerTest, adc_handshake_rejects_an_unexpected_peer_identity) {
	auto uc = pmPeer(user(1), "100");
	uc->setState(UserConnection::STATE_INF);
	manager->on(AdcCommand::INF(), uc,
		AdcCommand(AdcCommand::CMD_INF).addParam("ID", user(2)->getCID().toBase32()).addParam("PM", "1"));
	EXPECT_EQ(0U, manager->userConnections.size());
}

TEST_F(ConnectionManagerTest, adc_upload_tokens_are_scoped_to_the_peer) {
	auto alice = user(1), bob = user(2);
	auto first = peer(alice, "same-token", false, true, true);
	auto second = peer(bob, "same-token", false, true, true);
	manager->addNewConnection(first, CONNECTION_TYPE_UPLOAD);
	manager->addNewConnection(second, CONNECTION_TYPE_UPLOAD);
	EXPECT_EQ(2, connected);
	EXPECT_NE(first->getToken(), second->getToken());
	auto duplicate = peer(alice, "same-token", false, true, true);
	manager->addNewConnection(duplicate, CONNECTION_TYPE_UPLOAD);
	EXPECT_FALSE(duplicate->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(2, connected);
	auto extra = peer(alice, "another-token", false, true, true);
	manager->addNewConnection(extra, CONNECTION_TYPE_UPLOAD);
	EXPECT_EQ(3, connected);
	first->fire(UserConnectionListener::Failed(), first, string("Connection lost"));
	EXPECT_EQ(2U, manager->cqis[CONNECTION_TYPE_UPLOAD].size());
	EXPECT_TRUE(second->isSet(UserConnection::FLAG_ASSOCIATED));
}

TEST_F(ConnectionManagerTest, adc_download_matching_requires_both_user_and_token) {
	auto alice = user(1), bob = user(2);
	auto token = manager->getCQI(HintedUser(alice, "adc://one.example"), CONNECTION_TYPE_DOWNLOAD).getToken();
	manager->getCQI(HintedUser(bob, "adc://one.example"), CONNECTION_TYPE_DOWNLOAD);
	auto wrong = peer(bob, token, false, false);
	EXPECT_FALSE(manager->checkDownload(wrong));
	manager->addDownloadConnection(wrong);
	EXPECT_FALSE(wrong->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(0, connected);
	auto right = peer(alice, token, false, false);
	EXPECT_TRUE(manager->checkDownload(right));
	manager->addDownloadConnection(right);
	EXPECT_TRUE(right->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(1, connected);
}

TEST_F(ConnectionManagerTest, mcn_download_connections_keep_distinct_queue_ids) {
	auto u = user(1);
	StringSet tokens;
	for(int n = 0; n < 2; ++n) {
		auto token = manager->getCQI(HintedUser(u, "adc://one.example"), CONNECTION_TYPE_DOWNLOAD).getToken();
		auto down = peer(u, token, false, false, true);
		manager->addDownloadConnection(down);
		EXPECT_TRUE(down->isSet(UserConnection::FLAG_ASSOCIATED));
		EXPECT_TRUE(down->isMCNNormal());
		EXPECT_EQ(token, down->getToken());
		tokens.insert(down->getToken());
	}
	EXPECT_EQ(2, connected);
	EXPECT_EQ(2U, tokens.size());
	EXPECT_EQ(2U, manager->downloads.size());
}

TEST_F(ConnectionManagerTest, identities_of_nmdc_users_come_from_nick_and_hub_alone) {
	const auto identity = [](const string& nick, const string& hub) {
		const auto n = Text::toLower(nick), h = Text::toLower(hub);
		TigerHash hash;
		hash.update(n.c_str(), n.size());
		hash.update(h.c_str(), h.size());
		return CID(hash.finalize()).toBase32();
	};
	const auto made = [](const string& nick, const string& hub) {
		return ClientManager::getInstance()->makeCid(nick, hub).toBase32();
	};
	EXPECT_EQ(identity("Alice", "dchub://Hub.Example:411"), made("Alice", "dchub://Hub.Example:411"));
	EXPECT_EQ(made("ALICE", "DCHUB://hub.example:411"), made("Alice", "dchub://Hub.Example:411"));

	// U+2C62 has three bytes, its lower case U+026B two. A hub can send its users to such an address.
	string hub = "dchub://hub.example:411/";
	for(int i = 0; i < 20000; ++i) {
		hub += "\xE2\xB1\xA2";
	}
	ASSERT_EQ(hub.size() - 20000, Text::toLower(hub).size());
	EXPECT_EQ(identity("Alice", hub), made("Alice", hub));
}

TEST_F(ConnectionManagerTest, nmdc_handshake_does_not_reset_other_users_retry_errors) {
	const string hub = "dchub://one.example";
	auto alice = UserPtr(new User(ClientManager::getInstance()->makeCid("Alice", hub)));
	auto bob = user(2);
	manager->getCQI(HintedUser(alice, hub), CONNECTION_TYPE_DOWNLOAD).setErrors(3);
	manager->getCQI(HintedUser(bob, hub), CONNECTION_TYPE_DOWNLOAD).setErrors(5);
	auto uc = manager->getConnection(true, false);
	peers.emplace_back(uc);
	uc->setHubUrl(hub);
	uc->setEncoding(Text::utf8);
	uc->setState(UserConnection::STATE_SUPNICK);
	manager->on(UserConnectionListener::MyNick(), uc, "Alice");
	EXPECT_EQ(alice, uc->getUser());
	EXPECT_EQ(0, manager->downloads[0].getErrors());
	EXPECT_EQ(5, manager->downloads[1].getErrors());
}

TEST_F(ConnectionManagerTest, incoming_nmdc_connections_from_the_same_nick_on_two_hubs_both_download) {
	const string one = "dchub://one.example", two = "dchub://two.example";
	auto aliceOne = UserPtr(new User(ClientManager::getInstance()->makeCid("Alice", one)));
	auto aliceTwo = UserPtr(new User(ClientManager::getInstance()->makeCid("Alice", two)));
	manager->getCQI(HintedUser(aliceOne, one), CONNECTION_TYPE_DOWNLOAD).setState(ConnectionQueueItem::CONNECTING);
	manager->getCQI(HintedUser(aliceTwo, two), CONNECTION_TYPE_DOWNLOAD).setState(ConnectionQueueItem::CONNECTING);
	manager->nmdcExpect("Alice", "Me", one);
	manager->nmdcExpect("Alice", "Me", two);

	// The handshake replies go to an idle transport, past the plugins.
	CryptoManager::newInstance();
	PluginManager::newInstance();
	PluginManager::getInstance()->shutdown = true;
	auto incoming = [&] {
		auto uc = manager->getConnection(true, false);
		peers.emplace_back(uc);
		uc->setFlag(UserConnection::FLAG_INCOMING);
		uc->setState(UserConnection::STATE_SUPNICK);
		uc->socket = BufferedSocket::getSocket(0);
		uc->socket->setSocket(unique_ptr<Socket>(new Socket(Socket::TYPE_TCP)));
		return uc;
	};
	const string lock = "EXTENDEDPROTOCOLABCABCABCABCABCABC";

	// The first connection names hub two in its $Lock, though hub one was asked first: it waits for that.
	auto first = incoming();
	manager->on(UserConnectionListener::MyNick(), first, "Alice");
	EXPECT_FALSE(first->getUser());
	EXPECT_EQ(UserConnection::STATE_SUPNICK, first->getState());
	manager->on(UserConnectionListener::CLock(), first, lock, "DCPLUSPLUS0.884Ref=two.example:411");
	EXPECT_EQ(two, first->getHubUrl());
	EXPECT_EQ(aliceTwo, first->getUser());
	EXPECT_TRUE(first->isSet(UserConnection::FLAG_DOWNLOAD));
	EXPECT_EQ(UserConnection::STATE_DIRECTION, first->getState());

	// The second gets the hub that is left, at once.
	auto second = incoming();
	manager->on(UserConnectionListener::MyNick(), second, "Alice");
	EXPECT_EQ(one, second->getHubUrl());
	EXPECT_EQ(aliceOne, second->getUser());
	EXPECT_TRUE(second->isSet(UserConnection::FLAG_DOWNLOAD));
	EXPECT_EQ(UserConnection::STATE_LOCK, second->getState());

	// A third wasn't asked for: it is refused, and logged with the hub that its $Lock names.
	auto logged = [](const string& text) {
		size_t count = 0;
		for(const auto& message: LogManager::getInstance()->getLastLogs()) {
			if(message->getText().find(text) != string::npos) {
				++count;
			}
		}
		return count;
	};
	auto third = incoming();
	manager->on(UserConnectionListener::MyNick(), third, "Alice");
	EXPECT_FALSE(third->getUser());
	EXPECT_EQ(UserConnection::STATE_SUPNICK, third->getState());
	manager->on(UserConnectionListener::CLock(), third, lock, "DCPLUSPLUS0.884Ref=dchub://Flood.Example");
	EXPECT_FALSE(third->getUser());
	EXPECT_EQ(UserConnection::STATE_SUPNICK, third->getState());
	EXPECT_EQ(manager->userConnections.end(), std::find(manager->userConnections.begin(), manager->userConnections.end(), third));
	EXPECT_EQ(1U, logged("Refused an incoming connection from Alice"));
	EXPECT_EQ(1U, logged("it names flood.example:411 as the hub that sent it"));

	// More from that hub are counted, and the minute's count names it.
	vector<UserConnection*> flood;
	for(size_t i = 0; i < RefusedConnections::FLOOD; ++i) {
		auto uc = incoming();
		flood.push_back(uc);
		manager->on(UserConnectionListener::MyNick(), uc, "Flooder" + Util::toString(static_cast<int>(i)));
		manager->on(UserConnectionListener::CLock(), uc, lock, "DCPLUSPLUS0.884Ref=flood.example:411");
	}
	EXPECT_EQ(1U, logged("Refused an incoming connection from"));
	manager->logRefusedCounts(GET_TICK() + 60 * 1000);
	EXPECT_EQ(1U, logged("Refused 10 more incoming connections that no hub asked for, which name flood.example:411 as the hub"));
	EXPECT_EQ(1U, logged("suggests that flood.example:411 is sending its users to flood you with connections"));

	// A connection that names no hub says so.
	auto unnamed = incoming();
	manager->on(UserConnectionListener::MyNick(), unnamed, "Bob\x01");
	manager->on(UserConnectionListener::CLock(), unnamed, lock, "DCPLUSPLUS0.884");
	EXPECT_EQ(1U, logged("from Bob? that no hub asked for; it doesn't name the hub that sent it"));
	flood.push_back(unnamed);

	for(auto uc: flood) {
		BufferedSocket::putSocket(uc->socket);
		uc->socket = nullptr;
	}
	for(auto uc: { first, second, third }) {
		BufferedSocket::putSocket(uc->socket);
		uc->socket = nullptr;
	}
	BufferedSocket::waitShutdown();
	PluginManager::deleteInstance();
	CryptoManager::deleteInstance();
}

TEST_F(ConnectionManagerTest, incoming_adc_expectations_with_the_same_token_do_not_overwrite_peers) {
	auto alice = user(1), bob = user(2);
	auto& a = online(alice, "adc://one.example");
	auto& b = online(bob, "adc://two.example");
	manager->addToken("same-token", a, CONNECTION_TYPE_DOWNLOAD);
	manager->addToken("same-token", b, CONNECTION_TYPE_UPLOAD);
	manager->addToken("same-token", a, CONNECTION_TYPE_DOWNLOAD);
	ASSERT_EQ(2U, manager->tokens.size());
	auto first = peer(alice, "same-token", false, false);
	auto second = peer(bob, "same-token", false, true);
	auto firstCheck = manager->checkToken(first);
	EXPECT_TRUE(firstCheck.first);
	EXPECT_EQ(CONNECTION_TYPE_DOWNLOAD, firstCheck.second);
	EXPECT_EQ("adc://one.example", first->getHubUrl());
	auto secondCheck = manager->checkToken(second);
	EXPECT_TRUE(secondCheck.first);
	EXPECT_EQ(CONNECTION_TYPE_UPLOAD, secondCheck.second);
	EXPECT_EQ("adc://two.example", second->getHubUrl());
	EXPECT_TRUE(manager->tokens.empty());
}

TEST_F(ConnectionManagerTest, upload_slot_notifications_keep_the_downloaders_protocol_token) {
	auto u = user(1);
	online(u, "dchub://one.example");
	u->setFlag(User::ONLINE);
	auto up = peer(u, "downloaders-token", false, true);
	manager->addNewConnection(up, CONNECTION_TYPE_UPLOAD);
	ASSERT_TRUE(up->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_NE("downloaders-token", up->getToken());
	auto uploads = UploadManager::getInstance();
	uploads->addFailedUpload(*up, "file.bin");
	uploads->notifyQueuedUsers();
	ASSERT_EQ(1U, hubs.front()->attempts.size());
	EXPECT_EQ("downloaders-token", hubs.front()->attempts.front());
}

TEST_F(ConnectionManagerTest, upload_queue_positions_are_counted_from_one) {
	auto uploads = UploadManager::getInstance();
	auto a = user(1), b = user(2), c = user(3);
	auto pa = peer(a, "a", true, true), pb = peer(b, "b", true, true), pc = peer(c, "c", true, true);
	EXPECT_EQ(1U, uploads->addFailedUpload(*pa, "file.bin"));
	EXPECT_EQ(2U, uploads->addFailedUpload(*pb, "file.bin"));
	EXPECT_EQ(3U, uploads->addFailedUpload(*pc, "file.bin"));
	// Asking again keeps one's place.
	EXPECT_EQ(2U, uploads->addFailedUpload(*pb, "other.bin"));

	uploads->clearUserFiles(a);
	EXPECT_EQ(0U, uploads->getQueuePosition(a));
	EXPECT_EQ(1U, uploads->getQueuePosition(b));
	EXPECT_EQ(2U, uploads->addFailedUpload(*pc, "file.bin"));
}

TEST_F(ConnectionManagerTest, a_place_in_an_upload_queue_stays_on_view_and_is_noted_in_the_queue) {
	const string hub = "dchub://one.example";
	// What the peer sends and is sent runs the network data hooks; a download looks for its hash tree.
	HashManager::newInstance();
	PluginManager::newInstance();
	PluginManager::getInstance()->shutdown = true;
	auto u = user(5);
	online(u, hub);
	queueFile(u, hub);
	auto qm = QueueManager::getInstance();
	const auto target = configPath + "file-" + u->getCID().toBase32();
	auto position = [&] { return qm->fileQueue.find(target)->getSources().front().getQueuePosition(); };

	// A download connection asks for the file; the answer is returned, and then the connection closes.
	auto ask = [&](const string& answer) {
		auto& cqi = manager->getCQI(HintedUser(u, hub), CONNECTION_TYPE_DOWNLOAD);
		auto uc = peer(u, cqi.getToken(), true, false);
		uc->socket = BufferedSocket::getSocket(0);
		uc->socket->setSocket(unique_ptr<Socket>(new Socket(Socket::TYPE_TCP)));
		manager->addDownloadConnection(uc);
		EXPECT_EQ(UserConnection::STATE_SND, uc->getState());
		failures.clear();
		uc->on(BufferedSocketListener::Line(), answer);
		uc->fire(UserConnectionListener::Failed(), uc, string("Disconnected"));
		auto error = failures.empty() ? string() : failures.back();
		manager->putCQI(manager->getCQI(HintedUser(u, hub), CONNECTION_TYPE_DOWNLOAD));
		return error;
	};

	EXPECT_EQ("No slots available - Queued: 2", ask("$MaxedOut 2"));
	EXPECT_EQ(2U, position());
	EXPECT_EQ("No slots available - Queued: 1", ask("$MaxedOut 1"));
	EXPECT_EQ(1U, position());
	// Without a number, or with something else in its place, the position is not known.
	EXPECT_EQ("No slots available", ask("$MaxedOut"));
	EXPECT_EQ(0U, position());
	EXPECT_EQ("No slots available", ask("$MaxedOut soon"));
	EXPECT_EQ(0U, position());

	// It goes with the user.
	ask("$MaxedOut 4");
	u->unsetFlag(User::ONLINE);
	qm->on(ClientManagerListener::UserDisconnected(), u);
	EXPECT_EQ(0U, position());
	PluginManager::deleteInstance();
	HashManager::getInstance()->shutdown();
	HashManager::deleteInstance();
}

TEST_F(ConnectionManagerTest, removing_a_download_preserves_another_peers_identical_token) {
	auto alice = user(1), bob = user(2);
	auto& a = online(alice, "adc://one.example");
	auto& b = online(bob, "adc://two.example");
	auto& cqi = manager->getCQI(HintedUser(alice, "adc://one.example"), CONNECTION_TYPE_DOWNLOAD);
	auto token = cqi.getToken();
	manager->addToken(token, a, CONNECTION_TYPE_DOWNLOAD);
	manager->addToken(token, b, CONNECTION_TYPE_UPLOAD);
	manager->putCQI(cqi);
	EXPECT_TRUE(manager->wasRemovedDownload(token, alice->getCID()));
	EXPECT_FALSE(manager->wasRemovedDownload(token, bob->getCID()));
	auto up = peer(bob, token, false, true);
	EXPECT_TRUE(manager->checkToken(up).first);
	EXPECT_TRUE(manager->tokens.empty());
}

TEST_F(ConnectionManagerTest, mcn_connection_limits_apply_per_user) {
	SettingsManager::getInstance()->set(SettingsManager::MAX_MCN_UPLOADS, 2);
	auto alice = user(1), bob = user(2);
	// Two regular connections plus the reserved priority connection.
	for(int n = 0; n < 3; ++n) {
		auto up = peer(alice, std::to_string(n), false, true, true);
		manager->addNewConnection(up, CONNECTION_TYPE_UPLOAD);
		EXPECT_TRUE(up->isSet(UserConnection::FLAG_ASSOCIATED));
	}
	auto excess = peer(alice, "extra", false, true, true);
	manager->addNewConnection(excess, CONNECTION_TYPE_UPLOAD);
	EXPECT_FALSE(excess->isSet(UserConnection::FLAG_ASSOCIATED));
	auto other = peer(bob, "0", false, true, true);
	manager->addNewConnection(other, CONNECTION_TYPE_UPLOAD);
	EXPECT_TRUE(other->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(4, connected);
}

TEST_F(ConnectionManagerTest, pending_failover_attempt_times_out_without_resetting_its_clock) {
	auto u = user(1);
	online(u, "adc://one.example");
	online(u, "adc://two.example");
	queueFile(u, "adc://one.example");
	auto& cqi = manager->getCQI(HintedUser(u, "adc://one.example"), CONNECTION_TYPE_DOWNLOAD);
	cqi.setState(ConnectionQueueItem::CONNECTING);
	cqi.setLastAttempt(1000);
	cqi.setErrors(1);
	for(uint64_t tick = 2000; tick <= 51000; tick += 1000) {
		manager->on(TimerManagerListener::Second(), tick);
		EXPECT_EQ(1000U, cqi.getLastAttempt());
		EXPECT_EQ(ConnectionQueueItem::CONNECTING, cqi.getState());
	}
	manager->on(TimerManagerListener::Second(), 52000);
	EXPECT_EQ(ConnectionQueueItem::WAITING, cqi.getState());
	EXPECT_EQ(2, cqi.getErrors());
	EXPECT_EQ(1U, failures.size());
	manager->on(TimerManagerListener::Second(), 62000);
	EXPECT_EQ(ConnectionQueueItem::CONNECTING, cqi.getState());
	EXPECT_EQ(1U, hubs[0]->attempts.size());
}

TEST_F(ConnectionManagerTest, retries_use_the_next_eligible_hub_and_lists_keep_their_route) {
	auto u = user(1);
	online(u, "adc://one.example");
	online(u, "adc://two.example");
	queueFile(u, "adc://one.example");
	auto& cqi = manager->getCQI(HintedUser(u, "adc://one.example"), CONNECTION_TYPE_DOWNLOAD);
	cqi.setLastAttempt(1000);
	cqi.setErrors(1);
	manager->on(TimerManagerListener::Second(), 3000);
	EXPECT_TRUE(hubs[0]->attempts.empty());
	EXPECT_EQ(1U, hubs[1]->attempts.size());

	auto listUser = user(2);
	online(listUser, "adc://one.example");
	online(listUser, "adc://two.example");
	QueueManager::getInstance()->addList(HintedUser(listUser, "ADC://ONE.example"), QueueItem::FLAG_CLIENT_VIEW);
	auto routes = manager->getDownloadRoutes(HintedUser(listUser, "adc://one.example"), MCNDownloadType::ANY);
	ASSERT_EQ(1U, routes.size());
	EXPECT_EQ("adc://one.example", routes.front());
	const string wrongHub = "adc://two.example";
	EXPECT_EQ(QueueItem::PAUSED, QueueManager::getInstance()->hasDownload(listUser, MCNDownloadType::ANY, &wrongHub));
}

TEST_F(ConnectionManagerTest, negotiates_zstd_independently_for_adc_and_nmdc) {
#ifdef _WIN32
	WSADATA wsa;
	ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &wsa));
#endif
	// The ADC handler sends INF after SUP. Supply an idle transport and bypass
	// plugins, so that the real handler runs without external connections.
	PluginManager::newInstance();
	PluginManager::getInstance()->shutdown = true;
	auto adc = peer(user(1), "adc-zstd", false, false);
	adc->socket = BufferedSocket::getSocket('\n');
	adc->socket->sock = std::make_unique<Socket>(Socket::TYPE_TCP);
	adc->setState(UserConnection::STATE_SUPNICK);
	manager->on(AdcCommand::SUP(), adc, AdcCommand("CSUP ADBASE ADTIGR ADZLIG ADZST1"));
	EXPECT_TRUE(adc->isSet(UserConnection::FLAG_SUPPORTS_ZSTD_GET));
	EXPECT_TRUE(adc->isSet(UserConnection::FLAG_SUPPORTS_ZLIB_GET));
	auto nmdc = peer(user(2), "nmdc-zstd", true, false);
	manager->on(UserConnectionListener::Supports(), nmdc, StringList { "ADCGet", "ZLIG", "ZST1" });
	EXPECT_TRUE(nmdc->isSet(UserConnection::FLAG_SUPPORTS_ZSTD_GET));
	EXPECT_TRUE(nmdc->isSet(UserConnection::FLAG_SUPPORTS_ZLIB_GET));
	auto legacy = peer(user(3), "nmdc-old", true, false);
	manager->on(UserConnectionListener::Supports(), legacy, StringList { "ADCGet", "ZLIG" });
	EXPECT_FALSE(legacy->isSet(UserConnection::FLAG_SUPPORTS_ZSTD_GET));
	EXPECT_TRUE(legacy->isSet(UserConnection::FLAG_SUPPORTS_ZLIB_GET));
	BufferedSocket::putSocket(adc->socket);
	adc->socket = nullptr;
	BufferedSocket::waitShutdown();
	PluginManager::deleteInstance();
#ifdef _WIN32
	WSACleanup();
#endif
}

TEST_F(ConnectionManagerTest, oversized_partial_lists_are_refused_before_buffering) {
	const string hub = "dchub://one.example";
	SettingsManager::getInstance()->set(SettingsManager::MAX_RECEIVED_PARTIAL_LIST_BYTES, 1024 * 1024);
	auto qm = QueueManager::getInstance();
	auto dm = DownloadManager::getInstance();

	auto startList = [&](const UserPtr& u, int flags) {
		qm->addList(HintedUser(u, hub), QueueItem::FLAG_PARTIAL_LIST | flags, "/Share/");
		auto uc = peer(u, "token", false, false);
		// Accepting the list would switch the socket to data mode; it is never connected.
		uc->socket = BufferedSocket::getSocket(0);
		uc->socket->setSocket(unique_ptr<Socket>(new Socket(Socket::TYPE_TCP)));
		auto d = qm->getDownload(*uc);
		EXPECT_TRUE(d && d->getType() == Transfer::TYPE_PARTIAL_LIST);
		return std::make_pair(uc, d ? d->getPath() : string());
	};

	// A directory download's recursive list over the limit is fetched as a full list instead.
	auto recursive = user(1);
	auto first = startList(recursive, QueueItem::FLAG_RECURSIVE_LIST | QueueItem::FLAG_DIRECTORY_DOWNLOAD);
	ASSERT_FALSE(first.second.empty());
	dm->startData(first.first, 0, 2 * 1024 * 1024, false, true);
	EXPECT_EQ(nullptr, first.first->getDownload());
	auto item = qm->fileQueue.find(first.second);
	ASSERT_TRUE(item);
	EXPECT_FALSE(item->isSet(QueueItem::FLAG_PARTIAL_LIST));
	EXPECT_FALSE(item->isSet(QueueItem::FLAG_RECURSIVE_LIST));
	EXPECT_TRUE(item->isSet(QueueItem::FLAG_USER_LIST));
	EXPECT_TRUE(item->isSource(recursive));

	// A plain partial list over the limit is refused and not requested from that user again.
	auto plain = user(2);
	auto second = startList(plain, 0);
	ASSERT_FALSE(second.second.empty());
	dm->startData(second.first, 0, 1024 * 1024 + 1, false, false);
	EXPECT_EQ(nullptr, second.first->getDownload());
	auto plainItem = qm->fileQueue.find(second.second);
	EXPECT_TRUE(!plainItem || !plainItem->isSource(plain));

	// One that browsing asked for (a folder with its subfolders) asks for the folder alone.
	auto browser = user(3);
	auto third = startList(browser, QueueItem::FLAG_RECURSIVE_LIST);
	ASSERT_FALSE(third.second.empty());
	dm->startData(third.first, 0, 2 * 1024 * 1024, false, true);
	EXPECT_EQ(nullptr, third.first->getDownload());
	auto browseItem = qm->fileQueue.find(third.second);
	ASSERT_TRUE(browseItem);
	EXPECT_TRUE(browseItem->isSet(QueueItem::FLAG_PARTIAL_LIST));
	EXPECT_FALSE(browseItem->isSet(QueueItem::FLAG_RECURSIVE_LIST));
	EXPECT_EQ("/Share/", browseItem->getTempTarget());
	EXPECT_TRUE(browseItem->isSource(browser));
}

TEST_F(ConnectionManagerTest, idle_download_connections_that_close_start_over) {
	const string hub = "adc://one.example";

	// With nothing queued, the close of a connection that had nothing to do is no failed attempt: the request is
	// as new, and the next check drops it (a new request would connect at once).
	auto idleUser = user(1);
	online(idleUser, hub);
	idleUser->setFlag(User::ONLINE);
	auto& cqi = manager->getCQI(HintedUser(idleUser, hub), CONNECTION_TYPE_DOWNLOAD);
	cqi.setState(ConnectionQueueItem::ACTIVE);
	cqi.setErrors(2);
	cqi.setLastAttempt(5000);
	auto idle = peer(idleUser, cqi.getToken(), false, false);
	idle->setFlag(UserConnection::FLAG_ASSOCIATED);
	idle->setFlag(UserConnection::FLAG_IDLE);
	idle->setConnectTick(GET_TICK());
	manager->failed(idle, "Disconnected", false);
	ASSERT_EQ(1U, manager->downloads.size());
	EXPECT_EQ(ConnectionQueueItem::WAITING, manager->downloads[0].getState());
	EXPECT_EQ(0, manager->downloads[0].getErrors());
	EXPECT_EQ(0U, manager->downloads[0].getLastAttempt());
	manager->on(TimerManagerListener::Second(), GET_TICK());
	EXPECT_TRUE(manager->downloads.empty());

	// With work queued for it, one that closed soon after it was made waits out the retry delay as before. (The
	// tick of its failure must not be 0, which would mean never attempted.)
	std::this_thread::sleep_for(std::chrono::milliseconds(2));
	auto busyUser = user(2);
	online(busyUser, hub);
	queueFile(busyUser, hub);
	auto& busy = manager->getCQI(HintedUser(busyUser, hub), CONNECTION_TYPE_DOWNLOAD);
	busy.setState(ConnectionQueueItem::ACTIVE);
	auto young = peer(busyUser, busy.getToken(), false, false);
	young->setFlag(UserConnection::FLAG_ASSOCIATED);
	young->setFlag(UserConnection::FLAG_IDLE);
	young->setConnectTick(GET_TICK());
	manager->failed(young, "Disconnected", false);
	ASSERT_EQ(1U, manager->downloads.size());
	EXPECT_EQ(1, manager->downloads[0].getErrors());
	manager->on(TimerManagerListener::Second(), GET_TICK());
	ASSERT_EQ(1U, manager->downloads.size());
	EXPECT_EQ(ConnectionQueueItem::WAITING, manager->downloads[0].getState());
	EXPECT_TRUE(hubs[1]->attempts.empty());
}

TEST_F(ConnectionManagerTest, connections_that_fetch_partial_lists_stay_while_the_list_is_browsed) {
	auto dm = DownloadManager::getInstance();
	auto u = user(1);
	auto priority = [&](const string& token) {
		auto uc = peer(u, token, false, false, true);
		uc->setFlag(UserConnection::FLAG_MCN_SMALL);
		return uc;
	};
	auto idles = [&](UserConnection* uc) {
		return std::find(dm->idlers.begin(), dm->idlers.end(), uc) != dm->idlers.end();
	};

	// Out of work, a priority connection closes (and its close is no failed attempt)...
	auto done = priority("done");
	dm->checkDownloads(done);
	EXPECT_FALSE(idles(done));
	EXPECT_TRUE(done->isSet(UserConnection::FLAG_IDLE));

	// ...unless it has just fetched a partial list: the next folder is likely to follow...
	auto listed = priority("listed");
	dm->checkDownloads(listed, true);
	EXPECT_TRUE(idles(listed));
	EXPECT_EQ(UserConnection::STATE_IDLE, listed->getState());
	EXPECT_TRUE(listed->isSet(UserConnection::FLAG_IDLE));

	// ...or the user's list is being browsed.
	dm->beginBrowsing(u);
	dm->beginBrowsing(u);
	auto browsed = priority("browsed");
	dm->checkDownloads(browsed);
	EXPECT_TRUE(idles(browsed));

	// They close when the last view of the list does.
	dm->endBrowsing(u);
	EXPECT_TRUE(idles(listed));
	EXPECT_TRUE(idles(browsed));
	dm->endBrowsing(u);
	EXPECT_FALSE(idles(listed));
	EXPECT_FALSE(idles(browsed));
	EXPECT_TRUE(dm->browsingIdlers.empty());
	EXPECT_TRUE(dm->browsing.empty());
	dm->endBrowsing(u);
	EXPECT_TRUE(dm->browsing.empty());
}

TEST_F(ConnectionManagerTest, outgoing_adc_connections_accept_only_the_requested_peer) {
	PluginManager::newInstance(); // sending the refusal runs the outgoing-data hook
	// The REQUIRE_TLS refusal would otherwise end this plain test connection before the identity check.
	SettingsManager::getInstance()->set(SettingsManager::REQUIRE_TLS, false);
	const string hub = "dchub://one.example";
	auto requested = user(1), claimed = user(2);
	online(claimed, hub);
	auto& peerUser = online(requested, hub);
	peerUser.getIdentity().setIp4("127.0.0.1");
	hubs.back()->connection.ip = "127.0.0.1";

	// The requested user asks us to connect, to a socket of this test.
	Socket listener(Socket::TYPE_TCP), remote(Socket::TYPE_TCP);
	listener.setV4only(true);
	listener.setLocalIp4("127.0.0.1");
	manager->adcConnect(peerUser, listener.listen("0"), "token-1", false);
	UserConnection* uc = nullptr;
	{
		Lock l(manager->cs);
		ASSERT_EQ(1U, manager->userConnections.size());
		uc = manager->userConnections.back();
	}
	ASSERT_TRUE(listener.wait(5000, true, false).first);
	remote.accept(listener);
	// Once the greeting has come, the thread of the connection has nothing to do any more...
	ASSERT_TRUE(remote.wait(5000, true, false).first);
	auto idle = std::make_shared<std::promise<void>>();
	uc->socket->callAsync([idle] { idle->set_value(); });
	ASSERT_EQ(std::future_status::ready, idle->get_future().wait_for(std::chrono::seconds(5)));
	// ...until it is told to disconnect. Then it deletes the connection, but not before the test has looked at it.
	struct Gate : UserConnectionListener {
		std::promise<void> looked;
		std::shared_future<void> open = looked.get_future().share();
		void on(UserConnectionListener::Failed, UserConnection*, const string&) noexcept override { open.wait(); }
	} gate;
	uc->addListener(&gate);
	EXPECT_EQ(requested, uc->getUser());

	// Answering with another user's CID must not turn the connection into theirs.
	uc->setState(UserConnection::STATE_INF);
	manager->on(AdcCommand::INF(), uc, AdcCommand(AdcCommand::CMD_INF).addParam("ID", claimed->getCID().toBase32()));
	EXPECT_EQ(requested, uc->getUser());
	EXPECT_FALSE(uc->isSet(UserConnection::FLAG_ASSOCIATED));
	{
		Lock l(manager->cs);
		EXPECT_TRUE(manager->userConnections.empty());
		EXPECT_TRUE(manager->cqis[CONNECTION_TYPE_UPLOAD].empty());
	}
	gate.looked.set_value();
	BufferedSocket::waitShutdown();
	PluginManager::deleteInstance();
}

TEST_F(ConnectionManagerTest, what_we_ask_for_is_told_from_what_others_ask_for) {
	const string hub = "adc://one.example";
	auto u = user(1);
	online(u, hub);
	queueFile(u, hub);
	manager->getCQI(HintedUser(u, hub), CONNECTION_TYPE_DOWNLOAD);
	manager->on(TimerManagerListener::Second(), 3000);
	EXPECT_EQ(vector<ConnectionType> { CONNECTION_TYPE_DOWNLOAD }, hubs.back()->types);

	// Somebody who waited for a slot is called back when there is one, or when he is granted one.
	auto uploads = UploadManager::getInstance();
	auto waiting = user(2);
	online(waiting, hub);
	waiting->setFlag(User::ONLINE);
	uploads->waitingUsers.emplace_back(HintedUser(waiting, hub), "their-token");
	uploads->reserveSlot(HintedUser(waiting, hub));
	EXPECT_EQ(vector<ConnectionType> { CONNECTION_TYPE_UPLOAD }, hubs.back()->types);
	uploads->notifyQueuedUsers();
	EXPECT_EQ((vector<ConnectionType> { CONNECTION_TYPE_UPLOAD, CONNECTION_TYPE_UPLOAD }), hubs.back()->types);
}

TEST_F(ConnectionManagerTest, the_limits_for_what_others_ask_for_do_not_hold_up_our_downloads) {
	PluginManager::newInstance(); // the greeting runs the outgoing-data hook
	SettingsManager::getInstance()->set(SettingsManager::REQUIRE_TLS, false);
	SettingsManager::getInstance()->set(SettingsManager::MAX_MCN_UPLOADS, 2);
	const string hub = "dchub://one.example";
	auto& peerUser = online(user(1), hub);
	peerUser.getIdentity().setIp4("127.0.0.1");
	hubs.back()->connection.ip = "127.0.0.1";
	Socket listener(Socket::TYPE_TCP);
	listener.setV4only(true);
	listener.setLocalIp4("127.0.0.1");
	const auto port = listener.listen("0");
	const auto connections = [this] {
		Lock l(manager->cs);
		return manager->userConnections.size();
	};

	// The hub has had what it can ask for with this address.
	size_t asked = 0;
	while(asked < 1000 && manager->mayConnect("127.0.0.1", port, false, hub, false)) ++asked;
	ASSERT_EQ(ConnectionManager::perUser(), asked);
	manager->adcConnect(peerUser, port, "unknown", false);
	EXPECT_EQ(0U, connections());
	// A token that we have only because he asked for a connection makes no difference.
	manager->addToken("theirs", peerUser, CONNECTION_TYPE_LAST);
	manager->adcConnect(peerUser, port, "theirs", false);
	EXPECT_EQ(0U, connections());

	// What we asked for goes on, once for each time that we ask.
	manager->addToken("download", peerUser, CONNECTION_TYPE_DOWNLOAD);
	manager->addToken("upload", peerUser, CONNECTION_TYPE_UPLOAD);
	manager->adcConnect(peerUser, port, "download", false);
	EXPECT_EQ(1U, connections());
	manager->adcConnect(peerUser, port, "upload", false);
	EXPECT_EQ(2U, connections());
	manager->adcConnect(peerUser, port, "download", false);
	EXPECT_EQ(2U, connections());

	{
		Lock l(manager->cs);
		for(auto connection: manager->userConnections) connection->disconnect(true);
	}
	BufferedSocket::waitShutdown();
	PluginManager::deleteInstance();
}

TEST_F(ConnectionManagerTest, connection_tokens_do_not_follow_from_the_util_rand_seed) {
	// Tokens admit incoming connections; the old ones were Util::rand() values.
	Util::mt.seed(1234);
	const auto first = manager->makeToken();
	Util::mt.seed(1234);
	const auto second = manager->makeToken();
	EXPECT_NE(first, second);
	EXPECT_FALSE(first.empty());
	EXPECT_TRUE(std::all_of(first.begin(), first.end(), [](char c) { return c >= '0' && c <= '9'; }));
}

TEST_F(ConnectionManagerTest, full_lists_larger_than_the_open_limit_are_refused) {
	const string hub = "dchub://one.example";
	SettingsManager::getInstance()->set(SettingsManager::MAX_FILELIST_SIZE, 1);
	auto qm = QueueManager::getInstance();
	auto u = user(3);
	qm->addList(HintedUser(u, hub), 0);
	auto uc = peer(u, "token", false, false);
	uc->socket = BufferedSocket::getSocket(0);
	uc->socket->setSocket(unique_ptr<Socket>(new Socket(Socket::TYPE_TCP)));
	auto d = qm->getDownload(*uc);
	ASSERT_TRUE(d && d->getType() == Transfer::TYPE_FULL_LIST);
	const auto path = d->getPath();

	// A 1 MiB limit refuses a list announced one byte larger, before anything is written.
	DownloadManager::getInstance()->startData(uc, 0, 1024 * 1024 + 1, false, false);
	EXPECT_EQ(nullptr, uc->getDownload());
	auto item = qm->fileQueue.find(path);
	EXPECT_TRUE(!item || !item->isSource(u));
	for(const auto& extension: { ".xml", ".xml.bz2", ".xml.zst" }) {
		EXPECT_EQ(-1, File::getSize(path + extension));
	}
}

TEST_F(ConnectionManagerTest, full_lists_larger_than_the_download_limit_are_refused) {
	const string hub = "dchub://one.example";
	auto settings = SettingsManager::getInstance();
	// No limit on the XML that may be opened: the download limit alone refuses the list.
	settings->set(SettingsManager::MAX_FILELIST_SIZE, 0);
	settings->set(SettingsManager::MAX_FILELIST_DOWNLOAD_SIZE, 1);
	auto qm = QueueManager::getInstance();
	auto u = user(4);
	qm->addList(HintedUser(u, hub), 0);
	auto uc = peer(u, "token", false, false);
	uc->socket = BufferedSocket::getSocket(0);
	uc->socket->setSocket(unique_ptr<Socket>(new Socket(Socket::TYPE_TCP)));
	auto d = qm->getDownload(*uc);
	ASSERT_TRUE(d && d->getType() == Transfer::TYPE_FULL_LIST);
	const auto path = d->getPath();

	DownloadManager::getInstance()->startData(uc, 0, 1024 * 1024 + 1, false, false);
	EXPECT_EQ(nullptr, uc->getDownload());
	auto item = qm->fileQueue.find(path);
	EXPECT_TRUE(!item || !item->isSource(u));
	for(const auto& extension: { ".xml", ".xml.bz2", ".xml.zst" }) {
		EXPECT_EQ(-1, File::getSize(path + extension));
	}
	settings->unset(SettingsManager::MAX_FILELIST_SIZE);
	settings->unset(SettingsManager::MAX_FILELIST_DOWNLOAD_SIZE);
}

TEST_F(ConnectionManagerTest, nmdc_flood_records_keep_full_ticks_after_49_days_of_uptime) {
	// The records held the tick in 32 bits; once the tick passed 2^32 ms every record looked expired
	// at the next search and flood detection stopped.
	RecordingHub hub("dchub://flood.example");
	const uint64_t late = (uint64_t(1) << 32) + 5000;
	static_assert(std::is_same<NmdcHub::FloodMap::value_type::second_type, uint64_t>::value, "flood ticks must be 64-bit");
	hub.seekers.emplace_back("Hub:seeker", late);
	hub.flooders.emplace_back("Hub:flooder", late);

	hub.clearFlooders(late + 1000);
	EXPECT_EQ(1U, hub.seekers.size());
	EXPECT_EQ(1U, hub.flooders.size());

	// A seeker is forgotten after five seconds, a flooder after two minutes.
	hub.clearFlooders(late + 5001);
	EXPECT_TRUE(hub.seekers.empty());
	EXPECT_EQ(1U, hub.flooders.size());
	hub.clearFlooders(late + 120001);
	EXPECT_TRUE(hub.flooders.empty());
}

TEST_F(ConnectionManagerTest, ignored_users_connections_are_refused_only_with_the_option) {
	auto settings = SettingsManager::getInstance();
	auto ignored = user(1), other = user(2), source = user(3);
	// We download from this ignored user.
	queueFile(source, "dchub://one.example");
	auto& ignoredOnline = online(ignored, "dchub://one.example");
	ignoredOnline.getIdentity().setNoChat(true);
	auto& otherOnline = online(other, "dchub://one.example");
	auto& sourceOnline = online(source, "dchub://one.example");
	sourceOnline.getIdentity().setNoChat(true);

	// Without the option, ignored users connect (and get the list with the notice).
	EXPECT_FALSE(ConnectionManager::refusesIgnored(ignoredOnline));
	auto first = peer(ignored, "first", false, true);
	manager->addNewConnection(first, CONNECTION_TYPE_UPLOAD);
	EXPECT_TRUE(first->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(1, connected);

	settings->set(SettingsManager::IGNORED_USERS_BLOCK_CONNECTIONS, true);
	// Their requests to connect are refused, unless we download from them.
	EXPECT_TRUE(ConnectionManager::refusesIgnored(ignoredOnline));
	EXPECT_FALSE(ConnectionManager::refusesIgnored(otherOnline));
	EXPECT_FALSE(ConnectionManager::refusesIgnored(sourceOnline));
	// A connection that could only serve their downloads is closed.
	auto blocked = peer(ignored, "second", false, true);
	manager->addNewConnection(blocked, CONNECTION_TYPE_UPLOAD);
	EXPECT_FALSE(blocked->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(1, connected);
	EXPECT_EQ(manager->userConnections.end(),
		std::find(manager->userConnections.begin(), manager->userConnections.end(), blocked));
	auto fromSource = peer(source, "third", false, true);
	manager->addNewConnection(fromSource, CONNECTION_TYPE_UPLOAD);
	EXPECT_FALSE(fromSource->isSet(UserConnection::FLAG_ASSOCIATED));
	// Others are served as before.
	auto allowed = peer(other, "fourth", false, true);
	manager->addNewConnection(allowed, CONNECTION_TYPE_UPLOAD);
	EXPECT_TRUE(allowed->isSet(UserConnection::FLAG_ASSOCIATED));
	EXPECT_EQ(2, connected);
	settings->set(SettingsManager::IGNORED_USERS_BLOCK_CONNECTIONS, false);
}

TEST_F(ConnectionManagerTest, uploads_are_closed_on_the_hubs_a_predicate_picks) {
	auto alice = user(1), bob = user(2);
	auto onOne = peer(alice, "one", false, true);
	manager->addNewConnection(onOne, CONNECTION_TYPE_UPLOAD);
	auto onTwo = peer(bob, "two", false, true);
	onTwo->setHubUrl("adc://two.example");
	manager->addNewConnection(onTwo, CONNECTION_TYPE_UPLOAD);
	auto download = peer(bob, "download", false, false);
	download->setHubUrl("adc://three.example");
	ASSERT_EQ(2, connected);

	StringList asked;
	manager->disconnectUploads([&asked](const string& hubUrl) {
		asked.push_back(hubUrl);
		return hubUrl == "adc://two.example";
	});
	// Only hubs with uploads are asked about, each once.
	std::sort(asked.begin(), asked.end());
	EXPECT_EQ((StringList { "adc://two.example", "dchub://one.example" }), asked);
}
