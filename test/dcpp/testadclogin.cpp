// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
#include "testbase.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

// Drive the real login handlers and capture their outgoing commands without a hub.
#define private public
#include <dcpp/hub/AdcHub.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/connection/socket/BufferedSocket.h>
#undef private

#include <dcpp/bbs/BBSManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/UserMatchManager.h>

using namespace dcpp;

namespace {

class LoginHub : public AdcHub {
public:

	LoginHub() : AdcHub("adc://login.example.invalid:411", false) {
		sock = BufferedSocket::getSocket('\n');
		sock->setSocket(unique_ptr<Socket>(new Socket(Socket::TYPE_TCP)));
	}
	~LoginHub() { shutdown(); }

	/** The hub hears its socket, as it does once it is connected. */
	void listen() { sock->addListener(this); }

	void begin() {
		setMyIdentity(Identity(ClientManager::getInstance()->getMe(), 0));
		reloadSettings(true);
		AdcHub::on(BufferedSocketListener::Connected());
		emulateCommand("ISUP ADBASE ADTIGR");
		emulateCommand("ISID ABCD");
	}

	void acknowledge() {
		emulateCommand("BINF ABCD ID" + ClientManager::getInstance()->getMyCID().toBase32() + " NITestNick");
	}

	void send(const AdcCommand& command) override {
		AdcCommand::ProtocolState protocolState;
		ASSERT_TRUE(getProtocolState(protocolState));
		ASSERT_TRUE(command.isValidFor(protocolState, AdcCommand::CONTEXT_TO_HUB));
		outgoing.push_back(command.toString(sid));
	}

	using Client::reloadSettings;

	StringList outgoing;
};

class AdcLoginTest : public ::testing::Test {
public:
	void SetUp() override {
#ifdef _WIN32
		WSADATA data;
		ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
#endif
		configPath = (std::filesystem::temp_directory_path() / ("dcpp-adclogin-" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string() + PATH_SEPARATOR;
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = configPath;
		paths[Util::PATH_NOTEPAD] = configPath + "Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		SettingsManager::getInstance()->set(SettingsManager::NICK, "TestNick");
		LogManager::newInstance();
		TimerManager::newInstance();
		ConnectivityManager::newInstance();
		HashManager::newInstance();
		SearchManager::newInstance();
		ClientManager::newInstance();
		UploadManager::newInstance();
		QueueManager::newInstance();
		ShareManager::newInstance();
		BBSManager::newInstance();
		HttpManager::newInstance();
		FavoriteManager::newInstance();
		CryptoManager::newInstance();
		PluginManager::newInstance();
		UserMatchManager::newInstance();
	}

	void TearDown() override {
		BufferedSocket::waitShutdown();
		UserMatchManager::deleteInstance();
		PluginManager::deleteInstance();
		CryptoManager::deleteInstance();
		BBSManager::deleteInstance();
		ShareManager::deleteInstance();
		FavoriteManager::getInstance()->shutdown();
		FavoriteManager::deleteInstance();
		HttpManager::getInstance()->shutdown();
		HttpManager::deleteInstance();
		QueueManager::deleteInstance();
		UploadManager::deleteInstance();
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

	void changeDescription(LoginHub& hub, const string& description) {
		SettingsManager::getInstance()->set(SettingsManager::DESCRIPTION, description);
		hub.infoImpl();
	}

	void expectParam(const string& line, const char* name, const string& expected) {
		AdcCommand command(line.substr(0, line.size() - 1));
		string value;
		ASSERT_TRUE(command.getParam(name, 0, value)) << line;
		EXPECT_EQ(expected, value);
	}

	string configPath;
};

TEST_F(AdcLoginTest, DelayedPasswordChallengeDoesNotReceivePartialLoginUpdates) {
	LoginHub hub;
	hub.begin();
	ASSERT_EQ(2u, hub.outgoing.size()); // SUP followed by the complete initial INF.
	expectParam(hub.outgoing.back(), "NI", "TestNick");
	expectParam(hub.outgoing.back(), "ID", ClientManager::getInstance()->getMyCID().toBase32());

	// Some hubs announce extra capabilities after SID. The protocol parser
	// accepts SUP in NORMAL, but that does not acknowledge our login identity.
	hub.emulateCommand("ISUP ADHBRI");
	EXPECT_EQ(2u, hub.outgoing.size());
	changeDescription(hub, "before-challenge");
	changeDescription(hub, "latest-before-challenge");
	EXPECT_EQ(2u, hub.outgoing.size());
	hub.emulateCommand("IGPA AAAAAAAAAAAAAAAA");
	changeDescription(hub, "during-verification");
	EXPECT_EQ(2u, hub.outgoing.size());
	hub.password("test-password");
	ASSERT_EQ(3u, hub.outgoing.size());
	EXPECT_EQ(0u, hub.outgoing.back().find("HPAS "));
	hub.emulateCommand("IINF CT32 NIHub");
	changeDescription(hub, "after-hub-info");
	EXPECT_EQ(3u, hub.outgoing.size());
	hub.acknowledge();
	ASSERT_EQ(4u, hub.outgoing.size());
	expectParam(hub.outgoing.back(), "DE", "after-hub-info");
	changeDescription(hub, "after-login");
	ASSERT_EQ(5u, hub.outgoing.size());
	expectParam(hub.outgoing.back(), "DE", "after-login");
}

TEST_F(AdcLoginTest, UnregisteredLoginDefersUpdatesAndReconnectSendsCompleteIdentity) {
	LoginHub hub;
	for(int attempt = 0; attempt < 2; ++attempt) {
		hub.outgoing.clear();
		hub.begin();
		ASSERT_EQ(2u, hub.outgoing.size());
		expectParam(hub.outgoing.back(), "NI", "TestNick");
		expectParam(hub.outgoing.back(), "ID", ClientManager::getInstance()->getMyCID().toBase32());
		const auto description = "pending-" + std::to_string(attempt);
		changeDescription(hub, description);
		EXPECT_EQ(2u, hub.outgoing.size());
		hub.acknowledge();
		ASSERT_EQ(3u, hub.outgoing.size());
		expectParam(hub.outgoing.back(), "DE", description);
		hub.infoImpl();
		EXPECT_EQ(3u, hub.outgoing.size());
	}
}

// A picture that is added to the chat is shared for a while. A hub with the bloom filter asks for the filter when it is told a count, so it has to be
// told one each time that what is shared changes: others can't find the picture otherwise.
TEST_F(AdcLoginTest, AHubIsToldOfTemporaryShares) {
	LoginHub hub;
	hub.begin();
	hub.acknowledge();
	hub.infoImpl();
	const auto before = hub.outgoing.size();
	hub.infoImpl();
	ASSERT_EQ(before, hub.outgoing.size());

	auto* share = ShareManager::getInstance();
	const auto add = [&](const string& name, const string& contents, const string& hubUrl, const CID& recipient = CID()) {
		const auto path = configPath + name;
		std::ofstream(path, std::ios::binary) << contents;
		TigerTree tree(HashManager::MIN_BLOCK_SIZE);
		tree.update(contents.data(), contents.size());
		tree.finalize();
		EXPECT_TRUE(HashManager::getInstance()->verifyFileTTH(path, contents.size(), tree.getRoot()));
		EXPECT_TRUE(share->addTempShare(path, contents.size(), File(path, File::READ, File::OPEN).getLastModified(), tree.getRoot(), hubUrl, recipient));
		return std::make_pair(path, tree.getRoot());
	};
	const auto first = add("first.gif", "the first", hub.getHubUrl());
	hub.infoImpl();
	ASSERT_EQ(before + 1, hub.outgoing.size());
	expectParam(hub.outgoing.back(), "SF", "1");
	expectParam(hub.outgoing.back(), "SS", "9");

	// The filter that the hub asks for then.
	const auto filter = [&](const string& bytes) {
		hub.outgoing.clear();
		hub.emulateCommand("IGET blom / 0 " + bytes + " BK8 BH24");
		ASSERT_EQ(1u, hub.outgoing.size());
		EXPECT_EQ(0u, hub.outgoing.back().find("HSND blom / 0 " + bytes)) << hub.outgoing.back();
	};
	filter("8");

	// One in place of another: the count is the same, and is sent for the sake of the filter.
	ASSERT_TRUE(share->removeTempShare(first.first, first.second, hub.getHubUrl()));
	const auto second = add("second.gif", "a newone.", hub.getHubUrl());
	hub.infoImpl();
	ASSERT_EQ(2u, hub.outgoing.size());
	expectParam(hub.outgoing.back(), "SF", "1");
	EXPECT_EQ(string::npos, hub.outgoing.back().find(" SS"));
	hub.infoImpl();
	EXPECT_EQ(2u, hub.outgoing.size());

	// Not for what another hub or one user only can have.
	add("other.gif", "for others", "adc://other.example.invalid");
	add("private.gif", "for one user", hub.getHubUrl(), CID::generate());
	hub.infoImpl();
	EXPECT_EQ(2u, hub.outgoing.size());

	// The last one goes while the hub asks for the filter of the count that it knows.
	ASSERT_TRUE(share->removeTempShare(second.first, second.second, hub.getHubUrl()));
	filter("8");
	hub.infoImpl();
	ASSERT_EQ(2u, hub.outgoing.size());
	expectParam(hub.outgoing.back(), "SF", "0");
}

// /showjoins and /favshowjoins choose for the window of the hub what the settings say for all of them, and those are read again
// each time our information is sent.
TEST_F(AdcLoginTest, JoinsChosenInTheWindowOutlastARefresh) {
	LoginHub hub;
	hub.begin();
	const auto joins = [&hub] { return static_cast<bool>(hub.get(HubSettings::ShowJoins)); };
	const auto favJoins = [&hub] { return static_cast<bool>(hub.get(HubSettings::FavShowJoins)); };
	EXPECT_FALSE(joins());
	EXPECT_FALSE(favJoins());

	hub.set(HubSettings::ShowJoins, true);
	hub.reloadSettings(false);
	EXPECT_TRUE(joins());
	EXPECT_FALSE(favJoins());
	hub.reloadSettings(false);
	EXPECT_TRUE(joins());
	// Connecting again is the same window.
	hub.reloadSettings(true);
	EXPECT_TRUE(joins());
	hub.set(HubSettings::ShowJoins, false);
	hub.set(HubSettings::FavShowJoins, true);
	hub.reloadSettings(false);
	EXPECT_FALSE(joins());
	EXPECT_TRUE(favJoins());

	// The settings change: the window follows them, and can choose otherwise again.
	SettingsManager::getInstance()->set(SettingsManager::SHOW_JOINS, true);
	hub.reloadSettings(false);
	EXPECT_TRUE(joins());
	EXPECT_TRUE(favJoins());
	hub.set(HubSettings::ShowJoins, false);
	hub.reloadSettings(false);
	EXPECT_FALSE(joins());
}

// The window sends and answers on its own thread. Meanwhile the hub, on another one, may ask for the password again and again, and say which
// commands it does not take.
TEST_F(AdcLoginTest, AHubMayAskAndForbidWhileOthersSend) {
	class SendingHub : public LoginHub {
	public:
		void send(const AdcCommand& command) override {
			if(command.getCommand() == AdcCommand::CMD_PAS) {
				++answers;
			}
			AdcHub::send(command);
		}
		std::atomic<int> answers { 0 };
	};
	SendingHub hub;
	hub.begin();

	const auto together = [&hub](int times, const std::function<void (int)>& theHub, const std::function<void ()>& others) {
		std::atomic<bool> stop { false };
		std::vector<std::thread> threads;
		for(int i = 0; i < 3; ++i) {
			threads.emplace_back([&] {
				for(int n = 0; n < 50000 && !stop; ++n) {
					others();
					hub.getMySID();
					hub.supportsRichText();
					hub.supportsBBS();
				}
			});
		}
		for(int i = 0; i < times; ++i) {
			theHub(i);
		}
		stop = true;
		for(auto& thread: threads) {
			thread.join();
		}
	};

	constexpr int questions = 5000;
	together(questions, [&hub](int i) { hub.emulateCommand("IGPA " + string(39 + i % 100, static_cast<char>('A' + i % 26))); },
		[&hub] { hub.password("secret"); });
	EXPECT_GT(hub.answers, 0);
	// Each question has one answer at most.
	EXPECT_LE(hub.answers, questions);

	hub.acknowledge();
	ASSERT_TRUE(hub.isConnected());
	together(5000, [&hub](int i) {
		hub.emulateCommand(string("ISTA 125 no FCB") + static_cast<char>('A' + i % 26) + static_cast<char>('A' + i / 26 % 26) + static_cast<char>('A' + i / 676 % 26));
		if(i % 100 == 0) {
			hub.emulateCommand(i % 200 ? "ISUP ADRTF0 ADBBS0" : "ISUP RMRTF0 RMBBS0");
		}
	}, [&hub] { hub.hubMessage("hello"); });
	EXPECT_LE(hub.forbiddenCommands.size(), 256u);
}

TEST_F(AdcLoginTest, OnlyHubInfoMayReplaceFavoriteFailoverServers) {
	FavoriteHubEntry entry;
	entry.setServer("adc://login.example.invalid:411");
	entry.setPassword("secret");
	FavoriteManager::getInstance()->addFavorite(entry);

	LoginHub hub;
	hub.begin();
	hub.acknowledge();
	auto favorite = FavoriteManager::getInstance()->getFavoriteHubEntry("adc://login.example.invalid:411");
	ASSERT_TRUE(favorite);
	ASSERT_TRUE(favorite->getFailoverServers().empty());

	// A user claiming to be a hub (CT32 or HU1) must not be able to redirect
	// later automatic reconnects, which would answer GPA with the saved password.
	const auto userCid = CID::generate().toBase32();
	hub.emulateCommand("BINF EVIL ID" + userCid + " NIEvil CT32 FOadc://attacker.example.com:411");
	hub.emulateCommand("BINF EVIL HU1 FOadcs://attacker.example.com:412");
	EXPECT_TRUE(favorite->getFailoverServers().empty());

	hub.emulateCommand("IINF CT32 NIHub FOadc://failover.example.com:411");
	ASSERT_EQ(1u, favorite->getFailoverServers().size());
	EXPECT_EQ("adc://failover.example.com:411", favorite->getFailoverServers().front());
}

TEST_F(AdcLoginTest, ShortPasswordChallengeIsRefusedUnlessConfigured) {
	auto sentPassword = [](const LoginHub& hub) {
		return std::any_of(hub.outgoing.begin(), hub.outgoing.end(), [](const string& line) {
			return line.compare(0, 5, "HPAS ") == 0;
		});
	};

	// Default: upstream DC++ 0.884 minimum of 10 Base32 characters.
	{
		LoginHub hub;
		hub.begin();
		hub.emulateCommand("IGPA AAAAAA");
		hub.password("test-password");
		EXPECT_FALSE(sentPassword(hub));
		EXPECT_FALSE(hub.getAutoReconnect());
	}
	{
		LoginHub hub;
		hub.begin();
		hub.emulateCommand("IGPA AAAAAAAAAA");
		hub.password("test-password");
		EXPECT_TRUE(sentPassword(hub));
	}

	SettingsManager::getInstance()->set(SettingsManager::ADC_MIN_SALT_LENGTH, 2);
	{
		LoginHub hub;
		hub.begin();
		hub.emulateCommand("IGPA AAAAAA");
		hub.password("test-password");
		EXPECT_TRUE(sentPassword(hub));
	}
}

class LoginNmdcHub : public NmdcHub {
public:
	LoginNmdcHub() : NmdcHub("dchub://login.example.invalid:411") { }
	void setLoggedIn(bool loggedIn) { state = loggedIn ? STATE_NORMAL : STATE_IDENTIFY; }
};

TEST_F(AdcLoginTest, NmdcBanDuringLoginDisablesAutoReconnect) {
	LoginNmdcHub hub;
	hub.setAutoReconnect(true);
	hub.setLoggedIn(false);
	hub.emulateCommand("You are BANNED from this hub");
	EXPECT_FALSE(hub.getAutoReconnect());

	// After login, hub messages mentioning bans must not change reconnect behaviour.
	hub.setAutoReconnect(true);
	hub.setLoggedIn(true);
	hub.emulateCommand("Reminder: users who spam get banned");
	EXPECT_TRUE(hub.getAutoReconnect());
}

// A hub can invent users without end, and each one takes some memory.
TEST_F(AdcLoginTest, AHubWithMoreUsersThanAnyHubHasIsLeft) {
	struct Listener : ClientListener {
		size_t told = 0;
		void on(StatusMessage, Client*, const string& text, int) noexcept override { told += text.find("100000 users") != string::npos; }
	};
	const auto nicks = [](size_t from, size_t to) {
		string ret;
		for(auto i = from; i < to; ++i)
			ret += "user" + std::to_string(i) + "$$";
		return ret;
	};

	Listener listener;
	LoginNmdcHub nmdc;
	nmdc.addListener(&listener);
	nmdc.setLoggedIn(true);
	nmdc.setAutoReconnect(true);
	nmdc.emulateCommand("$NickList " + nicks(0, 60000));
	nmdc.emulateCommand("$OpList " + nicks(0, 20000));
	EXPECT_EQ(60000u, nmdc.users.size());
	EXPECT_EQ(0u, listener.told);
	EXPECT_TRUE(nmdc.getAutoReconnect());
	nmdc.emulateCommand("$NickList " + nicks(50000, 130000));
	EXPECT_EQ(100001u, nmdc.users.size());
	EXPECT_EQ(1u, listener.told);
	EXPECT_FALSE(nmdc.getAutoReconnect());
	nmdc.emulateCommand("$OpList " + nicks(130000, 140000));
	nmdc.emulateCommand("$Hello another");
	EXPECT_EQ(100002u, nmdc.users.size());
	EXPECT_EQ(1u, listener.told);
	nmdc.removeListener(&listener);

	listener.told = 0;
	LoginHub adc;
	adc.addListener(&listener);
	adc.setAutoReconnect(true);
	const auto user = [&adc](uint32_t i) {
		uint8_t bytes[CID::SIZE] = { };
		memcpy(bytes, &i, sizeof(i));
		adc.getUser(i, CID(bytes));
	};
	for(uint32_t i = 1; i <= 100000; ++i)
		user(i);
	EXPECT_EQ(0u, listener.told);
	EXPECT_TRUE(adc.getAutoReconnect());
	user(100001);
	user(100002);
	EXPECT_EQ(1u, listener.told);
	EXPECT_FALSE(adc.getAutoReconnect());
	adc.removeListener(&listener);
}

TEST_F(AdcLoginTest, NicksWithoutEndAreCut) {
	LoginNmdcHub hub;
	hub.setLoggedIn(true);
	const string text = "\xC3\xA9";
	string nick = "x";
	while(nick.size() < 100000)
		nick += text;
	hub.emulateCommand("$Hello " + nick);
	hub.emulateCommand("$MyINFO $ALL " + nick + " words$ $1\x01$$0$");
	ASSERT_EQ(1u, hub.users.size());
	const auto kept = hub.users.begin()->second->getIdentity().getNick();
	EXPECT_GT(kept.size(), 1000u);
	EXPECT_LE(kept.size(), 1024u);
	EXPECT_TRUE(Text::validateUtf8(kept));
}

// Searches from thousands of invented addresses: each was compared with all the others of the last five seconds.
TEST_F(AdcLoginTest, SearchersWithoutEndAreNotKept) {
	struct Listener : ClientListener {
		size_t searches = 0, floods = 0;
		void on(NmdcSearch, Client*, const string&, int, int64_t, int, const string&) noexcept override { ++searches; }
		void on(SearchFlood, Client*, const string&) noexcept override { ++floods; }
	} listener;
	LoginNmdcHub hub;
	hub.addListener(&listener);
	hub.setLoggedIn(true);
	for(int i = 0; i < 100; ++i)
		hub.emulateCommand("$Search 192.0.2.1:412 F?T?0?1?word");
	EXPECT_EQ(7u, listener.searches);
	EXPECT_EQ(1u, listener.floods);
	// (One who floods does not take the place of others.)
	EXPECT_LE(hub.seekers.size(), 8u);
	for(int i = 0; i < 20000; ++i)
		hub.emulateCommand("$Search 192.0.2.2:" + std::to_string(i + 1) + " F?T?0?1?word");
	EXPECT_LE(hub.seekers.size(), 5000u);
	EXPECT_GT(listener.searches, 4900u);
	hub.removeListener(&listener);
}

TEST(testidentity, what_a_hub_says_about_a_user_is_bounded) {
	Identity identity;
	const auto all = [&identity] {
		size_t size = 0;
		for(auto& field: identity.getInfo())
			size += field.second.size();
		return size;
	};
	identity.setDescription(string(100000, 'x'));
	EXPECT_EQ(string(4096, 'x'), identity.getDescription());
	identity.setDescription("a word");
	EXPECT_EQ("a word", identity.getDescription());
	EXPECT_EQ(6u, all());

	// No character is cut in two.
	string text = "x";
	while(text.size() < 5000)
		text += "\xC3\xA9";
	identity.setDescription(text);
	EXPECT_EQ(text.substr(0, 4095), identity.getDescription());

	// Fields that nobody knows.
	const auto unknown = [&identity](const string& value) {
		for(char a = 'A'; a <= 'Z'; ++a) {
			for(char b = 'A'; b <= 'Z'; ++b) {
				const char name[] = { a, b, 0 };
				identity.set(name, value);
			}
		}
	};
	unknown(string(1000, 'x'));
	EXPECT_LE(all(), 16384u);
	EXPECT_GT(all(), 14000u);
	const auto before = all();
	unknown(string(1000, 'y'));
	EXPECT_LE(all(), 16384u);
	EXPECT_GE(all() + 1000, before);
	auto copy = identity;
	unknown(Util::emptyString);
	EXPECT_EQ(0u, all());
	identity.setNick("Somebody");
	EXPECT_EQ("Somebody", identity.getNick());
	copy.set("ZZ", string(100000, 'z'));
	identity = copy;
	EXPECT_LE(all(), 16384u);
}

TEST_F(AdcLoginTest, RejectedHbriTokenAnnouncesTheSecondaryAddressAgain) {
	// A hub issues an HBRI challenge only for a secondary address that is new to it, so a retry after a
	// rejected token has to put the address back into the next INF; an ordinary update must not.
	SettingsManager::getInstance()->set(SettingsManager::INCOMING_CONNECTIONS6, SettingsManager::INCOMING_PASSIVE);
	LoginHub hub;
	hub.begin();
	hub.acknowledge();
	ASSERT_FALSE(hub.outgoing.empty());
	string value;
	ASSERT_TRUE(AdcCommand(hub.outgoing[1].substr(0, hub.outgoing[1].size() - 1)).getParam("I6", 0, value))
		<< hub.outgoing[1];

	// Nothing about the address changed: it isn't sent again.
	changeDescription(hub, "unrelated-update");
	ASSERT_EQ(3u, hub.outgoing.size());
	EXPECT_FALSE(AdcCommand(hub.outgoing.back().substr(0, hub.outgoing.back().size() - 1)).getParam("I6", 0, value));

	// Once the validator asked for a new challenge, the next INF carries it, for that family only.
	hub.hbriReannounce = 6;
	hub.infoImpl();
	ASSERT_EQ(4u, hub.outgoing.size());
	AdcCommand again(hub.outgoing.back().substr(0, hub.outgoing.back().size() - 1));
	EXPECT_TRUE(again.getParam("I6", 0, value));
	EXPECT_EQ(0, hub.hbriReannounce.load());
	EXPECT_FALSE(again.getParam("I4", 0, value));

	// ... and only once.
	hub.infoImpl();
	EXPECT_EQ(4u, hub.outgoing.size());
}

TEST_F(AdcLoginTest, BBSBoardsPerHubAreCapped) {
	const string url = "adc://login.example.invalid:411";
	SettingsManager::getInstance()->set(SettingsManager::BBS_MAX_BOARDS, 2);
	LoginHub hub;
	hub.begin();
	hub.acknowledge();
	hub.emulateCommand("ISUP ADBBS0");
	ASSERT_TRUE(BBSManager::getInstance()->isHubSupported(url));

	for(const auto name: { "first", "second", "third" }) {
		hub.emulateCommand(string("IBBD BD") + name + " PE1 MS4096 TS1 OT1");
	}
	EXPECT_EQ(2u, BBSManager::getInstance()->getBoards(url).size());
	EXPECT_FALSE(BBSManager::getInstance()->getBoard(url, "third"));

	// Boards already kept continue to update at the limit.
	hub.emulateCommand("IBBD BDfirst PE1 MS4096 TS2 OT1 NIRenamed");
	auto first = BBSManager::getInstance()->getBoard(url, "first");
	ASSERT_TRUE(first);
	EXPECT_EQ("Renamed", first->title);

	// A post naming an unknown board must not create one past the limit.
	BBSEntry entry;
	entry.board = "fourth";
	entry.tth = string(39, 'A');
	entry.timestamp = 1;
	EXPECT_FALSE(BBSManager::getInstance()->updateEntry(url, entry));
	EXPECT_EQ(2u, BBSManager::getInstance()->getBoards(url).size());
}

// What a plugin hands to the hub's thread (hub_emulate) uses the hub: the hub cannot be closed, and deleted, in the middle of it.
TEST_F(AdcLoginTest, ClosingAHubWaitsForAFunctionRunningOnItsThread) {
	LoginHub hub;
	hub.listen();
	std::mutex mutex;
	std::condition_variable changed;
	bool inside = false, release = false, finished = false, closed = false;
	std::thread::id threadOfFunction;

	hub.callAsync([&] {
		std::unique_lock<std::mutex> lock(mutex);
		threadOfFunction = std::this_thread::get_id();
		inside = true;
		changed.notify_all();
		changed.wait(lock, [&] { return release; });
		finished = true;
	});
	{
		std::unique_lock<std::mutex> lock(mutex);
		ASSERT_TRUE(changed.wait_for(lock, std::chrono::seconds(10), [&] { return inside; })) << "the function was not called";
	}
	EXPECT_NE(std::this_thread::get_id(), threadOfFunction) << "it runs on the thread of the hub's socket";

	std::thread closing([&] {
		hub.shutdown();
		std::lock_guard<std::mutex> lock(mutex);
		closed = true;
		changed.notify_all();
	});
	{
		std::unique_lock<std::mutex> lock(mutex);
		EXPECT_FALSE(changed.wait_for(lock, std::chrono::milliseconds(200), [&] { return closed; }))
			<< "the hub was closed while a function was using it";
		release = true;
	}
	changed.notify_all();
	closing.join();
	EXPECT_TRUE(finished);
	EXPECT_TRUE(closed);

	// A hub that is closed takes no more work.
	bool called = false;
	hub.callAsync([&] { called = true; });
	EXPECT_FALSE(called);
}

} // namespace
