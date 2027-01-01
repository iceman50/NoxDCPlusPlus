// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
#include "testbase.h"

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <mutex>

// The NMDC extensions TLS, NAT, CCPM and FailOver, driven through the real hub and connection
// handlers. What would go to the hub or to a peer is captured through the plugin network hooks
// instead of being sent, except where a test connects both ends of a connection for real. The only
// sockets that listen or connect do so on the loopback address.
#define private public
#include <dcpp/hub/Client.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/UserConnection.h>
#include <dcpp/connection/socket/BufferedSocket.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#undef private

#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/connection/socket/SSLSocket.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/text/Text.h>

#include "plugincapture.h"

using namespace dcpp;

namespace {

const string hubUrl = "dchub://ext.example.invalid:411";
const string myAddress = "192.0.2.1";

const char plain = '\x01';
const char withTls = '\x11';
const char withTlsAndNat = '\x31';

string myInfo(const string& nick, char flags) {
	return "$MyINFO $ALL " + nick + " description$ $LAN(T3)" + string(1, flags) + "$$1000$";
}

class ExtensionHub : public NmdcHub {
public:
	explicit ExtensionHub(const string& url) : NmdcHub(url, Client::isEncryptedUrl(url)) {
		// Plugins read the socket's state; it is never connected or written to.
		sock = BufferedSocket::getSocket('|');
		sock->setSocket(unique_ptr<Socket>(new Socket(Socket::TYPE_TCP)));
	}
	~ExtensionHub() { shutdown(); }

	/** What connecting and the hub's $Hello do for our own identity. */
	void login() {
		reloadSettings(true);
		setMyIdentity(Identity(ClientManager::getInstance()->getMe(), 0));
		getUser(get(HubSettings::Nick));
		state = STATE_NORMAL;
		// A hub on this computer, so that peers on it may be connected to.
		connection.ip = "127.0.0.1";
		connection.localPort = 50411;
		port = "411";
		localIp = myAddress;
	}

	/** The hub's $Lock, which comes before we are logged in. */
	void receiveLock() {
		state = STATE_PROTOCOL;
		emulateCommand("$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=hub");
		state = STATE_NORMAL;
	}

	/** A line of the hub, cut off at every place, before, during and after the login. */
	void receiveCutOff(const string& line) {
		for(const auto when : { STATE_PROTOCOL, STATE_IDENTIFY, STATE_NORMAL }) {
			for(size_t length = 1; length <= line.size(); ++length) {
				state = when;
				emulateCommand(line.substr(0, length));
			}
		}
		state = STATE_NORMAL;
	}
};

class NmdcExtensionTest : public ::testing::Test, public ConnectionManagerListener, public UserConnectionListener {
public:
	using ConnectionManagerListener::on;
	using UserConnectionListener::on;

	void SetUp() override {
#ifdef _WIN32
		WSADATA data;
		ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
#endif
		Text::initialize();
		realSockets = false;
		configPath = (std::filesystem::temp_directory_path() / ("dcpp-nmdc-ext-" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string() + PATH_SEPARATOR;
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = configPath;
		paths[Util::PATH_NOTEPAD] = configPath + "Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		auto settings = SettingsManager::getInstance();
		settings->set(SettingsManager::NICK, "Me");
		settings->set(SettingsManager::DONT_DL_ALREADY_SHARED, false);
		settings->set(SettingsManager::BIND_ADDRESS, "127.0.0.1");
		settings->set(SettingsManager::BIND_ADDRESS6, "::1");
		settings->set(SettingsManager::TCP_PORT, 0);
		settings->set(SettingsManager::TLS_PORT, 0);
		setPassive(false);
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

		// TLS counts as usable without certificate files; no handshake is made.
		CryptoManager::getInstance()->certsLoaded = true;
		CryptoManager::getInstance()->keyprint.resize(32);
		manager = ConnectionManager::getInstance();
		manager->addListener(this);

		ASSERT_NO_THROW(capture.start());
	}

	void TearDown() override {
		for(auto& peer: peers) {
			peer->fire(UserConnectionListener::Failed(), peer.get(), string("Test shutdown"));
			manager->putConnection(peer.get());
		}
		peers.clear();
		// The connections that the manager made itself are deleted by their own socket threads.
		manager->removeListener(this);
		manager->shutdown();
		closeHub();
		ConnectionManager::deleteInstance();
		BufferedSocket::waitShutdown();

		UserMatchManager::deleteInstance();
		capture.stop();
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

	static void setPassive(bool passive) {
		SettingsManager::getInstance()->set(SettingsManager::INCOMING_CONNECTIONS,
			passive ? SettingsManager::INCOMING_PASSIVE : SettingsManager::INCOMING_ACTIVE);
	}

	ExtensionHub& openHub(const string& url = hubUrl) {
		hub.reset(new ExtensionHub(url));
		{
			auto cm = ClientManager::getInstance();
			Lock l(cm->cs);
			cm->clients.insert(hub.get());
		}
		hub->login();
		return *hub;
	}

	void closeHub() {
		if(!hub)
			return;
		{
			auto cm = ClientManager::getInstance();
			Lock l(cm->cs);
			cm->clients.erase(hub.get());
		}
		hub.reset();
	}

	OnlineUser& addUser(const string& nick, char flags) {
		hub->emulateCommand(myInfo(nick, flags));
		return *hub->findUser(nick);
	}

	/** A connection with an (unconnected) socket, TLS if asked. */
	UserConnection* connection(bool secure, bool incoming) {
		auto uc = manager->getConnection(true, secure);
		peers.emplace_back(uc);
		uc->socket = BufferedSocket::getSocket('|');
		uc->socket->setSocket(unique_ptr<Socket>(secure ?
			new SSLSocket(CryptoManager::SSL_SERVER, true, Util::emptyString, Util::emptyString) : new Socket(Socket::TYPE_TCP)));
		uc->addListener(this);
		uc->setState(UserConnection::STATE_SUPNICK);
		uc->setLastActivity(GET_TICK());
		if(incoming) {
			uc->setFlag(UserConnection::FLAG_INCOMING);
		} else {
			uc->setHubUrl(hubUrl);
			uc->setEncoding(Text::utf8);
			uc->setToken("Me");
		}
		return uc;
	}

	size_t connectionCount() {
		Lock l(manager->cs);
		return manager->userConnections.size();
	}

	/** Certificates and listening sockets, for both ends of a connection in this process. */
	void useRealSockets() {
		auto settings = SettingsManager::getInstance();
		settings->set(SettingsManager::TLS_CERTIFICATE_FILE, configPath + "local.crt");
		settings->set(SettingsManager::TLS_PRIVATE_KEY_FILE, configPath + "local.key");
		CryptoManager::getInstance()->loadCertificates();
		ASSERT_TRUE(CryptoManager::getInstance()->TLSOk());
		manager->listen();
		ASSERT_FALSE(manager->getSecurePort().empty());
		realSockets = true;
		capture.capturePeers(false);
	}

	static string freePort() {
		Socket socket(Socket::TYPE_TCP);
		socket.setLocalIp4("127.0.0.1");
		socket.setV4only(true);
		return socket.listen("0");
	}

	bool waitFor(const std::function<bool()>& done) {
		std::unique_lock<std::mutex> l(eventMutex);
		return events.wait_for(l, std::chrono::seconds(20), done);
	}

	bool waitForNoConnections() {
		for(int i = 0; i < 100 && connectionCount() > 0; ++i) {
			Thread::sleep(100);
		}
		return connectionCount() == 0;
	}

	/** Both ends report the channel, and what one end says arrives at the other. */
	void expectWorkingChannel() {
		ASSERT_TRUE(waitFor([this] { return connections.size() == 2; }));
		EXPECT_EQ((vector<ConnectionType> { CONNECTION_TYPE_PM, CONNECTION_TYPE_PM }), connectedTypes);
		const auto first = connections[0], second = connections[1];
		EXPECT_TRUE(first->isSecure() && second->isSecure());
		EXPECT_TRUE(first->pm("from the first"));
		EXPECT_TRUE(second->pm("from the second"));
		// Each end shows what it says and what it hears.
		ASSERT_TRUE(waitFor([this] { return messages.size() == 4; }));
		for(const auto connection: { first, second }) {
			const string text = connection == first ? "from the second" : "from the first";
			EXPECT_EQ(1, std::count_if(messages.begin(), messages.end(), [&](const ChatMessage& message) {
				return message.from == connection->getUser() && message.message.find(text) != string::npos;
			}));
		}
	}

	static bool sent(const StringList& lines, const string& line) {
		return std::find(lines.begin(), lines.end(), line) != lines.end();
	}
	/** Whether a line that starts and ends like this was sent; for those with a port number in them. */
	static bool sentLike(const StringList& lines, const string& start, const string& end) {
		return std::any_of(lines.begin(), lines.end(), [&](const string& line) {
			return line.size() >= start.size() + end.size() && line.compare(0, start.size(), start) == 0 &&
				line.compare(line.size() - end.size(), end.size(), end) == 0;
		});
	}
	static string print(const StringList& lines) { return ::testing::PrintToString(lines); }

	// These also come from socket threads.
	void on(ConnectionManagerListener::Connected, ConnectionQueueItem* cqi, UserConnection* uc) noexcept override {
		if(realSockets) {
			uc->addListener(this);
		}
		std::lock_guard<std::mutex> l(eventMutex);
		connectedTypes.push_back(cqi->getType());
		connections.push_back(uc);
		events.notify_all();
	}
	void on(ConnectionManagerListener::Failed, ConnectionQueueItem* cqi, const string& error) noexcept override {
		std::lock_guard<std::mutex> l(eventMutex);
		failures.emplace_back(cqi->getToken(), error);
	}
	void on(UserConnectionListener::PrivateMessage, UserConnection*, const ChatMessage& message) noexcept override {
		std::lock_guard<std::mutex> l(eventMutex);
		messages.push_back(message);
		events.notify_all();
	}

	string configPath;
	ConnectionManager* manager = nullptr;
	unique_ptr<ExtensionHub> hub;
	vector<unique_ptr<UserConnection>> peers;
	LineCapture capture;
	StringList& hubOut = capture.hubOut;
	StringList& peerOut = capture.peerOut;
	vector<ConnectionType> connectedTypes;
	vector<StringPair> failures;
	vector<ChatMessage> messages;
	vector<UserConnection*> connections;
	std::atomic_bool realSockets { false };
	std::mutex eventMutex;
	std::condition_variable events;
};

TEST(testnmdcextensions, MyInfoFlagIsTheLastByteOfTheConnection) {
	EXPECT_EQ(0x31, NmdcHub::myInfoFlag(myInfo("Bob", withTlsAndNat)));
	EXPECT_EQ(0x01, NmdcHub::myInfoFlag(myInfo("Bob", plain)));
	// A byte above 0x7f is one byte of the line, whatever the hub's encoding.
	EXPECT_EQ(0x91, NmdcHub::myInfoFlag(myInfo("Bob", '\x91')));
	EXPECT_EQ(0, NmdcHub::myInfoFlag("$MyINFO $ALL Bob description$ $$$0$"));
	EXPECT_EQ(0, NmdcHub::myInfoFlag("$MyINFO $ALL Bob"));
	EXPECT_EQ(0, NmdcHub::myInfoFlag("$MyINFO $ALL Bob description$"));
}

TEST(testnmdcextensions, ConnectPortForms) {
	NmdcHub::ConnectPort port;
	ASSERT_TRUE(NmdcHub::parseConnectPort("412", port));
	EXPECT_EQ("412", port.port);
	EXPECT_FALSE(port.secure || port.channel || port.nat);

	ASSERT_TRUE(NmdcHub::parseConnectPort("412S", port));
	EXPECT_TRUE(port.secure);
	ASSERT_TRUE(NmdcHub::parseConnectPort("412NS Bob", port));
	EXPECT_EQ('N', port.nat);
	EXPECT_EQ("Bob", port.sender);
	ASSERT_TRUE(NmdcHub::parseConnectPort("412R", port));
	EXPECT_EQ('R', port.nat);
	ASSERT_TRUE(NmdcHub::parseConnectPort("412PS Bob", port));
	EXPECT_TRUE(port.channel);
	ASSERT_TRUE(NmdcHub::parseConnectPort("412RPS Bob", port));
	EXPECT_TRUE(port.channel);
	EXPECT_EQ('R', port.nat);

	// A channel needs TLS and a sender; a name only comes with "N" and "P".
	for(const auto field: { "412P Bob", "412PS", "412N", "412 Bob", "412S Bob", "412R Bob", "412NS Bob Carl",
		"", "S", "4123456", "412x", "-1" })
	{
		EXPECT_FALSE(NmdcHub::parseConnectPort(field, port)) << field;
	}
}

TEST(testnmdcextensions, UnansweredTlsRequestsAreMadeAgainWithout) {
	const auto retry = ExpectedMap::SECURE_RETRY;
	ExpectedMap expected;
	EXPECT_TRUE(expected.add("Bob", "Me", hubUrl, 1000, true));
	// Asked again soon: as before.
	EXPECT_TRUE(expected.add("Bob", "Me", hubUrl, 1000 + retry - 1, true));
	// Nothing came: without TLS, and if that isn't answered either, with it again.
	EXPECT_FALSE(expected.add("Bob", "Me", hubUrl, 1000 + retry, true));
	EXPECT_TRUE(expected.add("Bob", "Me", hubUrl, 1000 + 2 * retry, true));
	EXPECT_FALSE(expected.add("Bob", "Me", hubUrl, 1000 + 3 * retry, true));
	// The request without TLS was answered: this peer is asked that way for a while.
	EXPECT_EQ(hubUrl, expected.remove("Bob").second);
	const auto answered = 1000 + 3 * retry;
	EXPECT_FALSE(expected.add("Bob", "Me", hubUrl, answered + 1, true));
	expected.remove("Bob");
	EXPECT_TRUE(expected.add("Bob", "Me", hubUrl, answered + ExpectedMap::PLAIN_PEER_EXPIRY, true));
	expected.remove("Bob");

	// A chat channel is expected beside a file connection, and never without TLS.
	EXPECT_FALSE(expected.add("Carl", "Me", hubUrl, 0, false));
	EXPECT_TRUE(expected.add("Carl", "Me", hubUrl, 0, true, true));
	EXPECT_EQ(2u, expected.count("Carl"));
	EXPECT_TRUE(expected.add("Carl", "Me", hubUrl, 10 * retry, true, true));
}

TEST(testnmdcextensions, ConnectionsToOneAddressAreLimited) {
	ConnectLimiter limiter;
	for(size_t i = 0; i < ConnectLimiter::PER_ENDPOINT; ++i) {
		ASSERT_EQ(ConnectLimiter::ALLOWED, limiter.add("198.51.100.1", "412", false, 1000));
	}
	EXPECT_EQ(ConnectLimiter::REFUSED_FIRST, limiter.add("198.51.100.1", "412", false, 1000));
	EXPECT_EQ(ConnectLimiter::REFUSED, limiter.add("198.51.100.1", "412", false, 1000));
	// Other ports of the address still count towards its own limit.
	size_t allowed = 0;
	for(int port = 1000; port < 1100; ++port) {
		if(limiter.add("198.51.100.1", std::to_string(port), false, 1000) == ConnectLimiter::ALLOWED) {
			++allowed;
		}
	}
	EXPECT_EQ(ConnectLimiter::PER_ADDRESS - ConnectLimiter::PER_ENDPOINT, allowed);
	// Another address is not affected, and the window passes.
	EXPECT_EQ(ConnectLimiter::ALLOWED, limiter.add("198.51.100.2", "412", false, 1000));
	EXPECT_EQ(ConnectLimiter::ALLOWED, limiter.add("198.51.100.1", "412", false, 1000 + ConnectLimiter::WINDOW));

	for(size_t i = 0; i < ConnectLimiter::NAT_PER_ADDRESS; ++i) {
		ASSERT_EQ(ConnectLimiter::ALLOWED, limiter.add("198.51.100.3", std::to_string(1000 + i), true, 1000));
	}
	EXPECT_NE(ConnectLimiter::ALLOWED, limiter.add("198.51.100.3", "2000", true, 1000));
	EXPECT_EQ(ConnectLimiter::ALLOWED, limiter.add("198.51.100.3", "2000", false, 1000));
}

TEST_F(NmdcExtensionTest, SupportsAndMyInfoStateWhatIsEnabled) {
	auto& h = openHub();
	auto lock = [&] {
		hubOut.clear();
		h.receiveLock();
	};
	auto info = [&] {
		hubOut.clear();
		h.myInfo(true);
		return hubOut.empty() ? uint8_t(0) : NmdcHub::myInfoFlag(hubOut.back());
	};

	lock();
	EXPECT_TRUE(sentLike(hubOut, "$Supports ", "ZPipe0 FailOver TLS CCPM |")) << print(hubOut);
	EXPECT_EQ(0x11, info());
	setPassive(true);
	EXPECT_EQ(0x31, info());

	SettingsManager::getInstance()->set(SettingsManager::ENABLE_CCPM, false);
	lock();
	EXPECT_TRUE(sentLike(hubOut, "$Supports ", "FailOver TLS |")) << print(hubOut);

	SettingsManager::getInstance()->set(SettingsManager::ENABLE_CCPM, true);
	SettingsManager::getInstance()->set(SettingsManager::NMDC_TLS, false);
	lock();
	EXPECT_TRUE(sentLike(hubOut, "$Supports ", "ZPipe0 FailOver |")) << print(hubOut);
	EXPECT_EQ(0x21, info());
	setPassive(false);
	EXPECT_EQ(0x01, info());
}

TEST_F(NmdcExtensionTest, ACommandThatEndsTooEarlyIsHarmless) {
	auto& h = openHub();
	addUser("Bob", withTlsAndNat);
	// ("$Lock" alone as the first line ended the program.)
	const string lines[] = {
		"$Lock EXTENDEDPROTOCOLABC Pk=hub", "$Hello Bob", "$Quit Nobody", "$MyINFO $ALL Bob words<x V:1,M:A,H:1/2/3,S:4>$ $LAN(T3)\x01$a@b$100$", "$Search Hub:Bob F?T?0?1?word",
		"$Search 192.0.2.1:412 T?F?5?2?two$words", "$SR Bob dir\\file.txt\x05" "100 1/2\x05TTH:" + string(39, 'A') + " (192.0.2.1:411)", "$SR Bob dir 1/2\x05The hub (192.0.2.1:411)\x05Me", "$HubName The hub - with a topic",
		"$Supports UserCommand NoGetINFO UserIP2 CCPM", "$UserCommand 1 3 menu\\item$<%[mynick]> !command&#124;", "$UserCommand 255 7", "$UserIP Bob 192.0.2.1$$Me 192.0.2.2$$", "$NickList Bob$$Me$$", "$OpList Bob$$",
		"$To: Me From: Bob $<Bob> a word", "$FailOver 192.0.2.1:411,192.0.2.2", "$CCPM Bob unreachable", "$RevConnectToMe Bob Me P", "<Bob> a word", "<Bob> is kicking Me because: no", "a line of the hub"
	};
	for(const auto& line : lines) {
		h.receiveCutOff(line);
	}
	h.emulateCommand("$HubName Still here");
	EXPECT_EQ("Still", h.getHubName());
}

TEST_F(NmdcExtensionTest, MyInfoSaysWhatAUserSupports) {
	openHub();
	auto& bob = addUser("Bob", withTlsAndNat);
	EXPECT_TRUE(bob.getUser()->isSet(User::TLS));
	EXPECT_TRUE(bob.getUser()->isSet(User::NAT));
	EXPECT_EQ("LAN(T3)", bob.getIdentity().get("CO"));
	addUser("Bob", plain);
	EXPECT_FALSE(bob.getUser()->isSet(User::TLS));
	EXPECT_FALSE(bob.getUser()->isSet(User::NAT));
	// Our own user is shared by every hub and keeps its flags.
	addUser("Me", withTlsAndNat);
	EXPECT_FALSE(ClientManager::getInstance()->getMe()->isSet(User::NAT));
}

TEST_F(NmdcExtensionTest, UsersWithTlsAreAskedForIt) {
	manager->listen();
	ASSERT_FALSE(manager->getPort().empty());
	ASSERT_FALSE(manager->getSecurePort().empty());
	auto& h = openHub();
	auto& bob = addUser("Bob", withTls);
	auto& old = addUser("Old", plain);

	h.connectToMe(bob);
	EXPECT_TRUE(sent(hubOut, "$ConnectToMe Bob " + myAddress + ":" + manager->getSecurePort() + "S|")) << print(hubOut);
	h.connectToMe(old);
	EXPECT_TRUE(sent(hubOut, "$ConnectToMe Old " + myAddress + ":" + manager->getPort() + "|")) << print(hubOut);

	SettingsManager::getInstance()->set(SettingsManager::NMDC_TLS, false);
	hubOut.clear();
	h.connectToMe(bob);
	EXPECT_TRUE(sent(hubOut, "$ConnectToMe Bob " + myAddress + ":" + manager->getPort() + "|")) << print(hubOut);
}

TEST_F(NmdcExtensionTest, OnlyNumericAddressesAreConnectedTo) {
	auto& h = openHub();
	h.emulateCommand("$ConnectToMe Me localhost:412");
	h.emulateCommand("$ConnectToMe Me 127.1:412");
	h.emulateCommand("$ConnectToMe Me 127.0.0.1:412x");
	EXPECT_EQ(0u, connectionCount());
	SettingsManager::getInstance()->set(SettingsManager::NMDC_TLS, false);
	h.emulateCommand("$ConnectToMe Me 127.0.0.1:1S");
	EXPECT_EQ(0u, connectionCount());
	h.emulateCommand("$ConnectToMe Me 127.0.0.1:1");
	EXPECT_EQ(1u, connectionCount());
}

TEST_F(NmdcExtensionTest, TwoPassiveUsersConnectByNatTraversal) {
	setPassive(true);
	auto& h = openHub();
	auto& bob = addUser("Bob", withTlsAndNat);
	addUser("Old", withTls);

	// Bob asks us; with NAT traversal we tell Bob where to connect.
	h.emulateCommand("$RevConnectToMe Bob Me");
	EXPECT_TRUE(sentLike(hubOut, "$ConnectToMe Bob " + myAddress + ":", "NS Me|")) << print(hubOut);
	EXPECT_TRUE(bob.getUser()->isSet(User::PASSIVE));
	EXPECT_FALSE(NmdcHub::isUnreachable(*bob.getUser()));

	// Without it, nothing changed: we say once that we are passive too.
	hubOut.clear();
	h.emulateCommand("$RevConnectToMe Old Me");
	EXPECT_TRUE(sent(hubOut, "$RevConnectToMe Me Old|")) << print(hubOut);
	EXPECT_TRUE(NmdcHub::isUnreachable(*h.findUser("Old")->getUser()));

	// Active, the ordinary request is answered as before.
	setPassive(false);
	manager->listen();
	hubOut.clear();
	h.emulateCommand("$RevConnectToMe Bob Me");
	EXPECT_TRUE(sent(hubOut, "$ConnectToMe Bob " + myAddress + ":" + manager->getSecurePort() + "S|")) << print(hubOut);
}

TEST_F(NmdcExtensionTest, AnNatOfferIsAnsweredAndAReplyIsOnlyTakenWhenAskedFor) {
	setPassive(true);
	auto& h = openHub();
	addUser("Bob", withTlsAndNat);

	// An "R" that nothing asked for is left alone.
	h.emulateCommand("$ConnectToMe Me 127.0.0.1:1RS");
	EXPECT_EQ(0u, connectionCount());

	h.emulateCommand("$ConnectToMe Me 127.0.0.1:1NS Bob");
	EXPECT_TRUE(sentLike(hubOut, "$ConnectToMe Bob " + myAddress + ":", "RS|")) << print(hubOut);
	EXPECT_EQ(1u, connectionCount());

	// We asked Bob, and then the reply is taken, once.
	h.emulateCommand("$RevConnectToMe Bob Me");
	h.emulateCommand("$ConnectToMe Me 127.0.0.1:2RS");
	EXPECT_EQ(2u, connectionCount());
	h.emulateCommand("$ConnectToMe Me 127.0.0.1:3RS");
	EXPECT_EQ(2u, connectionCount());
}

TEST_F(NmdcExtensionTest, ChatChannelsNeedTheHub) {
	manager->listen();
	auto& h = openHub();
	auto& bob = addUser("Bob", withTlsAndNat);

	h.connect(bob, "attempt", CONNECTION_TYPE_PM);
	h.emulateCommand("$RevConnectToMe Bob Me P");
	h.emulateCommand("$ConnectToMe Me 127.0.0.1:1PS Bob");
	EXPECT_TRUE(hubOut.empty()) << print(hubOut);
	EXPECT_EQ(0u, connectionCount());

	h.emulateCommand("$Supports NoGetINFO CCPM");
	EXPECT_TRUE(h.supportsDirectChat());

	// Active: we give our address.
	h.connect(bob, "attempt", CONNECTION_TYPE_PM);
	EXPECT_TRUE(sent(hubOut, "$ConnectToMe Bob " + myAddress + ":" + manager->getSecurePort() + "PS|")) << print(hubOut);
	hubOut.clear();
	h.emulateCommand("$RevConnectToMe Bob Me P");
	EXPECT_TRUE(sent(hubOut, "$ConnectToMe Bob " + myAddress + ":" + manager->getSecurePort() + "PS|")) << print(hubOut);

	// Passive: we ask to be connected to, or use NAT traversal when both are passive.
	setPassive(true);
	hubOut.clear();
	h.connect(bob, "attempt", CONNECTION_TYPE_PM);
	EXPECT_TRUE(sent(hubOut, "$RevConnectToMe Me Bob P|")) << print(hubOut);
	hubOut.clear();
	h.emulateCommand("$RevConnectToMe Bob Me P");
	EXPECT_TRUE(sentLike(hubOut, "$ConnectToMe Bob " + myAddress + ":", "NPS Me|")) << print(hubOut);

	// Ignored users get no channel.
	bob.getIdentity().setNoChat(true);
	hubOut.clear();
	h.emulateCommand("$RevConnectToMe Bob Me P");
	EXPECT_TRUE(hubOut.empty()) << print(hubOut);
}

TEST_F(NmdcExtensionTest, ARefusedChannelFailsTheAttempt) {
	setPassive(true);
	auto& h = openHub();
	auto& bob = addUser("Bob", withTls);
	h.emulateCommand("$Supports CCPM");
	h.connect(bob, "attempt", CONNECTION_TYPE_PM);
	h.emulateCommand("$CCPM Bob denied");
	ASSERT_EQ(1u, failures.size());
	EXPECT_EQ("attempt", failures.front().first);
	h.emulateCommand("$CCPM Bob denied");
	EXPECT_EQ(1u, failures.size());
}

TEST_F(NmdcExtensionTest, TheSideThatConnectsAnnouncesTheChannel) {
	openHub();
	auto& bob = addUser("Bob", withTls);
	auto uc = connection(true, false);
	uc->setFlag(UserConnection::FLAG_PM);
	uc->setChannelRole(UserConnection::CHANNEL_CONNECTOR);
	uc->setChannelPeer("Bob");

	manager->on(UserConnectionListener::MyNick(), uc, string("Bob"));
	ASSERT_EQ(bob.getUser(), uc->getUser());
	manager->on(UserConnectionListener::CLock(), uc, string("EXTENDEDPROTOCOLABCABCABCABCABCABC"), string("peer"));
	EXPECT_TRUE(sentLike(peerOut, "$Supports ", "CCPM |")) << print(peerOut);
	EXPECT_TRUE(sentLike(peerOut, "$Direction PM ", "|")) << print(peerOut);
	// The waiting side's own direction and key.
	manager->on(UserConnectionListener::Direction(), uc, string("Upload"), string("1"));
	manager->on(UserConnectionListener::Key(), uc, string("key"));
	EXPECT_EQ(UserConnection::STATE_CHANNEL_WAIT, uc->getState());
	EXPECT_TRUE(connectedTypes.empty());

	// The lone "|" opens it.
	uc->on(BufferedSocketListener::Line(), Util::emptyString);
	ASSERT_EQ(vector<ConnectionType> { CONNECTION_TYPE_PM }, connectedTypes);
	EXPECT_EQ(UserConnection::STATE_CMD, uc->getState());

	uc->on(BufferedSocketListener::Line(), string("$MSG Hi &#36;5 &#124; more"));
	ASSERT_EQ(1u, messages.size());
	EXPECT_NE(string::npos, messages.back().message.find("Hi $5 | more")) << messages.back().message;
	EXPECT_EQ(bob.getUser(), messages.back().from);

	peerOut.clear();
	EXPECT_TRUE(uc->pm("a|b$c"));
	EXPECT_TRUE(sent(peerOut, "$MSG a&#124;b&#36;c|")) << print(peerOut);
	ASSERT_EQ(2u, messages.size());

	// A file offered in the chat is shown as a magnet link to get it by.
	uc->on(BufferedSocketListener::Line(), "$FILE " + string(39, 'A') + " 34567 my picture&#124;1.jpg");
	ASSERT_EQ(3u, messages.size());
	EXPECT_NE(string::npos, messages.back().message.find("magnet:?xt=urn:tree:tiger:" + string(39, 'A') + "&xl=34567&dn="))
		<< messages.back().message;
	for(const auto offer: { "$FILE short 1 a.txt", "$FILE", "$FILE  1 a.txt" }) {
		uc->on(BufferedSocketListener::Line(), string(offer));
	}
	EXPECT_EQ(3u, messages.size());

	// Files don't go over a channel.
	peerOut.clear();
	uc->on(BufferedSocketListener::Line(), string("$ADCGET file TTH/x 0 -1"));
	EXPECT_TRUE(sentLike(peerOut, "$Error ", "|")) << print(peerOut);
}

TEST_F(NmdcExtensionTest, WhatTheirClientSaysAboutItselfIsKept) {
	openHub();
	auto& bob = addUser("Bob", withTls);
	PeerProtocol peer;
	EXPECT_FALSE(manager->getPeerProtocol(bob.getUser(), peer));
	EXPECT_FALSE(manager->getPeerProtocol(UserPtr(), peer));

	auto uc = connection(true, false);
	uc->setFlag(UserConnection::FLAG_PM);
	uc->setChannelRole(UserConnection::CHANNEL_CONNECTOR);
	uc->setChannelPeer("Bob");
	manager->on(UserConnectionListener::MyNick(), uc, string("Bob"));
	manager->on(UserConnectionListener::CLock(), uc, string("EXTENDEDPROTOCOLABCABCABCABCABCABC"),
		string("DCPLUSPLUS0.883Ref=") + hubUrl);
	ASSERT_TRUE(manager->getPeerProtocol(bob.getUser(), peer));
	EXPECT_FALSE(peer.adc);
	EXPECT_EQ("EXTENDEDPROTOCOLABCABCABCABCABCABC", peer.lock);
	EXPECT_EQ("DCPLUSPLUS0.883", peer.pk);
	EXPECT_EQ(hubUrl, peer.referrer);
	EXPECT_TRUE(peer.supports.empty());

	manager->on(UserConnectionListener::Supports(), uc, StringList { "MiniSlots", "ADCGet", "TTHF", "bad\r\nfeature" });
	ASSERT_TRUE(manager->getPeerProtocol(bob.getUser(), peer));
	EXPECT_EQ((vector<string> { "MiniSlots", "ADCGet", "TTHF", "bad??feature" }), peer.supports);
	EXPECT_NE(0, peer.seen);

	// Another connection starts over: a client without extensions has no features.
	auto second = connection(true, false);
	second->setFlag(UserConnection::FLAG_PM);
	second->setChannelRole(UserConnection::CHANNEL_CONNECTOR);
	second->setChannelPeer("Bob");
	manager->on(UserConnectionListener::MyNick(), second, string("Bob"));
	manager->on(UserConnectionListener::CLock(), second, string("NOTEXTENDED"), string("Other"));
	ASSERT_TRUE(manager->getPeerProtocol(bob.getUser(), peer));
	EXPECT_EQ("Other", peer.pk);
	EXPECT_EQ("", peer.referrer);
	EXPECT_TRUE(peer.supports.empty());
}

TEST_F(NmdcExtensionTest, TheSideThatAskedTakesTheChannel) {
	openHub();
	auto& bob = addUser("Bob", withTls);
	manager->nmdcExpectChannel("Bob", "Me", hubUrl, "attempt");

	auto uc = connection(true, true);
	manager->on(UserConnectionListener::MyNick(), uc, string("Bob"));
	ASSERT_EQ(bob.getUser(), uc->getUser());
	manager->on(UserConnectionListener::CLock(), uc, string("EXTENDEDPROTOCOLABCABCABCABCABCABC"), string("peer"));
	peerOut.clear();
	manager->on(UserConnectionListener::Direction(), uc, string("PM"), string("2"));
	manager->on(UserConnectionListener::Key(), uc, string("key"));
	ASSERT_EQ(vector<ConnectionType> { CONNECTION_TYPE_PM }, connectedTypes);
	EXPECT_EQ(StringList { "|" }, peerOut);
	EXPECT_TRUE(uc->isSet(UserConnection::FLAG_PM));
	EXPECT_FALSE(uc->isSet(UserConnection::FLAG_UPLOAD) || uc->isSet(UserConnection::FLAG_DOWNLOAD));
}

TEST_F(NmdcExtensionTest, AChannelNobodyAskedForOrWithoutTlsIsNotTaken) {
	openHub();
	addUser("Bob", withTls);
	for(const bool secure: { false, true }) {
		// Expected for a file; only the second time also asked for a channel, but without TLS.
		manager->nmdcExpect("Bob", "Me", hubUrl);
		if(!secure) {
			manager->nmdcRequestChannel("Bob", hubUrl, "attempt");
		}
		auto uc = connection(secure, true);
		manager->on(UserConnectionListener::MyNick(), uc, string("Bob"));
		manager->on(UserConnectionListener::CLock(), uc, string("EXTENDEDPROTOCOLABCABCABCABCABCABC"), string("peer"));
		peerOut.clear();
		manager->on(UserConnectionListener::Direction(), uc, string("PM"), string("2"));
		manager->on(UserConnectionListener::Key(), uc, string("key"));
		EXPECT_TRUE(connectedTypes.empty());
		EXPECT_EQ(!secure, sent(peerOut, "$Error CCPM needs TLS|")) << print(peerOut);
		NmdcChannelRequests& requests = manager->channelRequests;
		string token;
		requests.take("Bob", hubUrl, GET_TICK(), token);
	}
}

TEST_F(NmdcExtensionTest, TheUploadQueuePositionGoesWithTheNoSlotsReply) {
	auto uc = connection(false, false);
	uc->maxedOut(3);
	uc->maxedOut();
	EXPECT_EQ((StringList { "$MaxedOut 3|", "$MaxedOut|" }), peerOut);
}

// In the two tests below this process is both "Bob" and "Carl", who have a direct chat.

TEST_F(NmdcExtensionTest, TheTwoEndsOfADirectChatChannelUnderstandEachOther) {
	useRealSockets();
	openHub();
	addUser("Bob", withTls);
	addUser("Carl", withTls);
	// Bob sent Carl the address that Bob listens on, and waits.
	manager->nmdcExpectChannel("Carl", "Bob", hubUrl, "attempt");
	NmdcConnectOptions carl;
	carl.secure = true;
	carl.channelPeer = "Bob";
	ASSERT_TRUE(manager->nmdcConnect("127.0.0.1", manager->getSecurePort(), "Carl", hubUrl, Text::utf8, carl));
	expectWorkingChannel();
}

TEST_F(NmdcExtensionTest, ADirectChatChannelByNatTraversal) {
	useRealSockets();
	openHub();
	addUser("Bob", withTlsAndNat);
	addUser("Carl", withTlsAndNat);
	const auto bobPort = freePort(), carlPort = freePort();

	// Bob, who got "R" from Carl, connects to Carl from Bob's own port and waits for the channel.
	manager->nmdcRequestChannel("Carl", hubUrl, "attempt");
	NmdcConnectOptions bob;
	bob.secure = true;
	bob.natRole = BufferedSocket::NAT_SERVER;
	bob.localPort = bobPort;
	ASSERT_TRUE(manager->nmdcConnect("127.0.0.1", carlPort, "Bob", hubUrl, Text::utf8, bob));
	// Carl, who got "N", does the same towards Bob and announces the channel.
	NmdcConnectOptions carl;
	carl.secure = true;
	carl.natRole = BufferedSocket::NAT_CLIENT;
	carl.localPort = carlPort;
	carl.channelPeer = "Bob";
	ASSERT_TRUE(manager->nmdcConnect("127.0.0.1", bobPort, "Carl", hubUrl, Text::utf8, carl));
	expectWorkingChannel();
	ASSERT_FALSE(HasFatalFailure());

	// A file transfer between the two needs the same ports: one end asks the other to give them up,
	// after which both are free at once for the next connection.
	manager->nmdcYieldChannel(connections.front()->getUser());
	ASSERT_TRUE(waitForNoConnections());
	{
		std::lock_guard<std::mutex> l(eventMutex);
		connections.clear();
		connectedTypes.clear();
		messages.clear();
	}
	manager->nmdcRequestChannel("Carl", hubUrl, "attempt");
	ASSERT_TRUE(manager->nmdcConnect("127.0.0.1", carlPort, "Bob", hubUrl, Text::utf8, bob));
	ASSERT_TRUE(manager->nmdcConnect("127.0.0.1", bobPort, "Carl", hubUrl, Text::utf8, carl));
	expectWorkingChannel();
}

TEST_F(NmdcExtensionTest, HubFailoverAddressesDoNotReplaceTheUsersOrGiveUpEncryption) {
	const string secureUrl = "nmdcs://ext.example.invalid:411";
	FavoriteHubEntry entry;
	entry.setServer(secureUrl);
	FavoriteManager::getInstance()->addFavorite(entry);
	auto& h = openHub(secureUrl);
	auto favorite = FavoriteManager::getInstance()->getFavoriteHubEntry(secureUrl);
	ASSERT_TRUE(favorite);

	h.emulateCommand("$FailOver dchub://plain.example.com:411,backup.example.com:412,nmdcs://10.0.0.1:411,http://web.example.com:80,zero.example.com:0");
	EXPECT_EQ(StringList { "nmdcs://backup.example.com:412" }, h.hubFailoverUrls);
	EXPECT_EQ(StringList { "nmdcs://backup.example.com:412" }, favorite->getFailoverServers());

	// The hub's list replaces its own earlier one, not the saved addresses.
	h.emulateCommand("$FailOver nmdcs://other.example.com:413");
	EXPECT_EQ(StringList { "nmdcs://other.example.com:413" }, h.hubFailoverUrls);
	EXPECT_EQ(StringList { "nmdcs://backup.example.com:412" }, favorite->getFailoverServers());
	h.emulateCommand("$FailOver ");
	EXPECT_TRUE(h.hubFailoverUrls.empty());

	EXPECT_TRUE(h.isDowngrade("dchub://elsewhere.example.com:411"));
	EXPECT_TRUE(h.isDowngrade("elsewhere.example.com"));
	EXPECT_FALSE(h.isDowngrade("NMDCS://elsewhere.example.com:411"));
}

} // namespace
