/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef DCPLUSPLUS_DCPP_CONNECTION_MANAGER_H
#define DCPLUSPLUS_DCPP_CONNECTION_MANAGER_H

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include <dcpp/connection/socket/BufferedSocket.h>
#include <dcpp/connection/ConnectionManagerListener.h>
#include <dcpp/connection/ConnectionType.h>
#include <dcpp/core/thread/CriticalSection.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/connection/MCN.h>
#include <dcpp/core/Singleton.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/connection/UserConnectionListener.h>
#include <dcpp/protocol/PeerProtocol.h>

namespace dcpp {

using std::unique_ptr;
using std::unordered_map;
using std::vector;

class SocketException;

/** How to open the connection that an NMDC $ConnectToMe asks for. */
struct NmdcConnectOptions {
	/** Use TLS (the port was given with an "S"). */
	bool secure = false;
	/** For the NAT traversal of two passive users: our part of it, and the port to connect from. */
	BufferedSocket::NatRoles natRole = BufferedSocket::NAT_NONE;
	string localPort;
	/** For a direct chat channel (NMDC CCPM) that a user asked for: that user's nick, as the hub knows
	it. Empty for a file connection. */
	string channelPeer;
};

/** The direct chat channels (NMDC CCPM) that we asked a user for, or whose request we answered. A channel
is only taken from a user that is listed here. */
class NmdcChannelRequests {
public:
	/** How long a user has to answer. */
	static constexpr uint64_t EXPIRY = 60 * 1000;

	/** @param aToken the connection attempt that waits for this channel; empty when the user asked for it */
	void add(const string& aNick, const string& aHubUrl, const string& aToken, uint64_t now) {
		Lock l(cs);
		auto i = find(aNick, aHubUrl);
		if(i != requests.end()) {
			i->tick = now;
			if(!aToken.empty()) {
				i->token = aToken;
			}
			return;
		}
		requests.push_back({ aNick, aHubUrl, aToken, now });
	}

	/** Forget the request for aNick on the hub. @return whether there was one; aToken receives its attempt */
	bool take(const string& aNick, const string& aHubUrl, uint64_t now, string& aToken) {
		Lock l(cs);
		auto i = find(aNick, aHubUrl);
		if(i == requests.end() || now >= i->tick + EXPIRY) {
			return false;
		}
		aToken = i->token;
		requests.erase(i);
		return true;
	}

	/** Forget the attempt, which its user gave up. */
	void cancel(const string& aToken) {
		if(aToken.empty()) {
			return;
		}
		Lock l(cs);
		requests.erase(std::remove_if(requests.begin(), requests.end(), [&](const Request& r) { return r.token == aToken; }), requests.end());
	}

	/** Forget the requests nobody answered. */
	void expire(uint64_t now) {
		Lock l(cs);
		requests.erase(std::remove_if(requests.begin(), requests.end(), [&](const Request& r) { return now >= r.tick + EXPIRY; }),
			requests.end());
	}

private:
	struct Request {
		string nick;
		string hubUrl;
		string token;
		uint64_t tick;
	};

	vector<Request>::iterator find(const string& aNick, const string& aHubUrl) {
		return std::find_if(requests.begin(), requests.end(), [&](const Request& r) {
			return r.nick == aNick && r.hubUrl == aHubUrl;
		});
	}

	vector<Request> requests;
	CriticalSection cs;
};

/** Limits how many connections hubs and their users can make us open to one address, so that a hub
can't use its users to flood somebody else; also how often the users of a hub (the address) may ask us. */
class ConnectLimiter {
public:
	/** Connections to one address and port, and to one address, that may be opened in a WINDOW. */
	static constexpr size_t PER_ENDPOINT = 10;
	static constexpr size_t PER_ADDRESS = 40;
	/** NAT traversal attempts, which each try to connect many times, per address. */
	static constexpr size_t NAT_PER_ADDRESS = 10;
	static constexpr uint64_t WINDOW = 60 * 1000;

	enum Result {
		ALLOWED,
		/** Refused, and the first refusal for this address in the window: worth logging. */
		REFUSED_FIRST,
		REFUSED
	};

	Result add(const string& ip, const string& port, bool nat, uint64_t now, size_t perEndpoint = PER_ENDPOINT, size_t perAddress = PER_ADDRESS) {
		Lock l(cs);
		auto& address = entry(ip, now);
		// (The port is only noted when the address has not had its share: a hub can name all of them.)
		auto* endpoint = address.count >= perAddress || (nat && address.nat >= NAT_PER_ADDRESS) ? nullptr : &entry(ip + ':' + port, now);
		if(!endpoint || endpoint->count >= perEndpoint) {
			if(address.logged) {
				return REFUSED;
			}
			address.logged = true;
			return REFUSED_FIRST;
		}
		++address.count;
		++endpoint->count;
		if(nat) {
			++address.nat;
		}
		return ALLOWED;
	}

	/** Whether an address has had its share; nothing is noted. */
	bool isFull(const string& ip, uint64_t now, size_t perAddress) {
		Lock l(cs);
		const auto i = entries.find(ip);
		return i != entries.end() && now < i->second.start + WINDOW && i->second.count >= perAddress;
	}

	void expire(uint64_t now) {
		Lock l(cs);
		for(auto i = entries.begin(); i != entries.end();) {
			if(now >= i->second.start + WINDOW) {
				i = entries.erase(i);
			} else {
				++i;
			}
		}
	}

private:
	struct Entry {
		uint64_t start = 0;
		size_t count = 0;
		size_t nat = 0;
		bool logged = false;
	};

	Entry& entry(const string& key, uint64_t now) {
		auto& ret = entries[key];
		if(ret.count == 0 || now >= ret.start + WINDOW) {
			ret = Entry();
			ret.start = now;
		}
		return ret;
	}

	// A reference to one entry stays valid while another is added.
	unordered_map<string, Entry> entries;
	CriticalSection cs;
};

class ConnectionQueueItem {
public:
	enum State {
		CONNECTING,					// Recently sent request to connect
		WAITING,					// Waiting to send request to connect
		NO_DOWNLOAD_SLOTS,			// Not needed right now
		ACTIVE						// In one up/downmanager
	};

	ConnectionQueueItem(const HintedUser& user, ConnectionType type, const string& token = Util::emptyString);

	GETSET(string, token, Token);
	// Peer-supplied ADC token, retained for duplicate connection detection.
	GETSET(string, protocolToken, ProtocolToken);
	GETSET(string, pmRank, PMRank);
	GETSET(string, lastError, LastError);
	GETSET(uint64_t, lastAttempt, LastAttempt);
	GETSET(int, errors, Errors); // Number of connection errors, or -1 after a protocol error
	GETSET(State, state, State);
	GETSET(ConnectionType, type, Type);
	GETSET(MCNDownloadType, downloadType, DownloadType);
	GETSET(bool, mcn, MCN);
	GETSET(bool, running, Running);
	GETSET(int, maxRemoteConnections, MaxRemoteConnections);

	const HintedUser& getUser() const { return user; }

	bool operator==(const ConnectionQueueItem& rhs) const;
	bool operator==(const UserPtr& user) const;

private:
	HintedUser user;
};

/** The NMDC connections asked for with $ConnectToMe, by the nick that will connect. One nick may be
expected from several hubs at once: many users have the same nick on several hubs, and each of those
hubs gets its own $ConnectToMe. */
class ExpectedMap {
public:
	/** How long a $ConnectToMe waits for its connection; a peer that never connects leaves no entry for good. */
	static constexpr uint64_t EXPIRY = 3 * 60 * 1000;
	/** A request for a TLS connection that stayed unanswered this long is made again without TLS: the
	peer's encrypted port may be unreachable while its other port is open. */
	static constexpr uint64_t SECURE_RETRY = 30 * 1000;
	/** For how long a peer that only answered without TLS is asked without it. */
	static constexpr uint64_t PLAIN_PEER_EXPIRY = 60 * 60 * 1000;

	/** @param aSecure whether TLS could be used for the connection
	@param aChannel a direct chat channel, which is expected beside a file connection from the same user
	@return whether to ask for TLS */
	bool add(const string& aNick, const string& aMyNick, const string& aHubUrl, uint64_t now, bool aSecure = false, bool aChannel = false) {
		Lock l(cs);
		auto range = expectedConnections.equal_range(aNick);
		for(auto i = range.first; i != range.second; ++i) {
			auto& e = i->second;
			if(e.myNick == aMyNick && e.channel == aChannel && hubHintsEqual(e.hubUrl, aHubUrl)) {
				// Asked again: it waits from now, behind the hubs asked in the meantime.
				e.tick = now;
				e.order = ++lastOrder;
				if(!aSecure) {
					e.secure = false;
					e.fellBack = false;
					return false;
				}
				// A channel never goes without TLS; a file connection alternates while nothing answers.
				if(!aChannel && now >= e.since + SECURE_RETRY) {
					e.fellBack = e.secure;
					e.secure = !e.secure;
					e.since = now;
				}
				return e.secure;
			}
		}

		bool secure = aSecure;
		if(secure && !aChannel) {
			auto i = plainPeers.find(peerKey(aNick, aHubUrl));
			if(i != plainPeers.end()) {
				if(now < i->second + PLAIN_PEER_EXPIRY) {
					secure = false;
				} else {
					plainPeers.erase(i);
				}
			}
		}
		expectedConnections.emplace(aNick, Expectation { aMyNick, aHubUrl, now, ++lastOrder, now, secure, false, aChannel });
		return secure;
	}

	size_t count(const string& aNick) const {
		Lock l(cs);
		return expectedConnections.count(aNick);
	}

	/** Take the expectation that a connection from aNick answers: the one from the hub the peer names in
	its $Lock (aReferrer, which it may leave out), or else the one asked for first. The others stay for the
	peer's other connections. @return myNick, hubUrl; both empty when nothing is expected from aNick */
	StringPair remove(const string& aNick, const string& aReferrer = Util::emptyString) {
		Lock l(cs);
		auto range = expectedConnections.equal_range(aNick);
		if(range.first == range.second)
			return make_pair(Util::emptyString, Util::emptyString);

		auto chosen = range.second;
		if(!aReferrer.empty()) {
			chosen = std::find_if(range.first, range.second, [&](const ExpectMap::value_type& i) {
				return isSameHub(i.second.hubUrl, aReferrer);
			});
		}
		if(chosen == range.second) {
			chosen = std::min_element(range.first, range.second, [](const ExpectMap::value_type& a, const ExpectMap::value_type& b) {
				return a.second.order < b.second.order;
			});
		}

		StringPair tmp(chosen->second.myNick, chosen->second.hubUrl);
		if(chosen->second.fellBack) {
			// It answered the request without TLS after ignoring the one with it: ask it that way for a while.
			plainPeers[peerKey(aNick, chosen->second.hubUrl)] = chosen->second.tick;
		}
		expectedConnections.erase(chosen);
		return tmp;
	}

	void expire(uint64_t now) {
		Lock l(cs);
		for(auto i = expectedConnections.begin(); i != expectedConnections.end();) {
			if(now >= i->second.tick + EXPIRY) {
				i = expectedConnections.erase(i);
			} else {
				++i;
			}
		}
		for(auto i = plainPeers.begin(); i != plainPeers.end();) {
			if(now >= i->second + PLAIN_PEER_EXPIRY) {
				i = plainPeers.erase(i);
			} else {
				++i;
			}
		}
	}

	/** Whether a hub address that a peer gives (the Ref= of its $Lock: a hub URL, or only its host and port)
	is the hub at hubUrl. The letter case, the protocol and NMDC's default port 411 don't matter. */
	static bool isSameHub(const string& hubUrl, const string& referrer);

private:
	struct Expectation {
		string myNick;
		string hubUrl;
		uint64_t tick;
		uint64_t order;
		/** When it was last chosen whether to ask for TLS. */
		uint64_t since;
		bool secure;
		/** Asked without TLS because the request with it wasn't answered. */
		bool fellBack;
		bool channel;
	};

	static string peerKey(const string& aNick, const string& aHubUrl) { return aNick + '|' + aHubUrl; }

	typedef std::unordered_multimap<string, Expectation> ExpectMap;
	ExpectMap expectedConnections;
	/** The peers that only answered without TLS, and when. */
	unordered_map<string, uint64_t> plainPeers;
	uint64_t lastOrder = 0;

	mutable CriticalSection cs;
};

/** Incoming NMDC connections that no hub asked for, by the hub that their $Lock names (Ref=). A hub
that floods an address with connections sends users who name it, so each hub is logged at its first
refused connection, then once a minute with how many more came. */
class RefusedConnections {
public:
	/** Hubs counted apart at once; connections that name yet other hubs are counted together. */
	static constexpr size_t MAX_HUBS = 50;
	/** Connections in a minute that make a hub's count a warning. */
	static constexpr size_t FLOOD = 10;
	/** A hub that sends no connection for this long is logged again at its next one. */
	static constexpr uint64_t QUIET = 2 * 60 * 1000;
	/** The key of the connections that name yet other hubs. */
	static const string OTHER_HUBS;

	/** Counts a connection that names hub (empty when it names none).
	@return whether to log it now: the first from that hub for a while */
	bool add(const string& hub, uint64_t now) {
		Lock l(cs);
		auto i = hubs.find(hub);
		if(i == hubs.end() && hubs.size() >= MAX_HUBS) {
			i = hubs.find(OTHER_HUBS);
			if(i == hubs.end()) {
				i = hubs.emplace(OTHER_HUBS, Entry()).first;
			}
			++i->second.pending;
			i->second.lastSeen = now;
			return false;
		}
		if(i != hubs.end()) {
			++i->second.pending;
			i->second.lastSeen = now;
			return false;
		}
		hubs[hub].lastSeen = now;
		return true;
	}

	/** The hubs that sent connections since they were last logged, and how many; forgets quiet hubs. */
	vector<std::pair<string, size_t>> flush(uint64_t now) {
		vector<std::pair<string, size_t>> ret;
		Lock l(cs);
		for(auto i = hubs.begin(); i != hubs.end();) {
			if(i->second.pending > 0) {
				ret.emplace_back(i->first, i->second.pending);
				i->second.pending = 0;
				++i;
			} else if(now - i->second.lastSeen >= QUIET) {
				i = hubs.erase(i);
			} else {
				++i;
			}
		}
		std::sort(ret.begin(), ret.end());
		return ret;
	}

private:
	struct Entry {
		size_t pending = 0;
		uint64_t lastSeen = 0;
	};
	unordered_map<string, Entry> hubs;

	mutable CriticalSection cs;
};

class ConnectionManager :
	public Singleton<ConnectionManager>,
	public Speaker<ConnectionManagerListener>,
	private TimerManagerListener,
	private UserConnectionListener
{
public:
	string makeToken() const;
	void addToken(const string& token, const OnlineUser& user, ConnectionType type);
	static constexpr uint64_t PM_CONNECT_TIMEOUT = 30 * 1000;
	void cancelPMConnect(const HintedUser& user, const string& token);

	/** Note that a user was asked to connect to us. @param aSecure whether TLS could be used
	@return whether to ask for TLS */
	bool nmdcExpect(const string& aNick, const string& aMyNick, const string& aHubUrl, bool aSecure = false) {
		return expectedConnections.add(aNick, aMyNick, aHubUrl, GET_TICK(), aSecure);
	}

	/** A direct chat channel (NMDC CCPM) is asked for, with the connection attempt aToken, or answered,
	without one. */
	void nmdcRequestChannel(const string& aNick, const string& aHubUrl, const string& aToken) {
		channelRequests.add(aNick, aHubUrl, aToken, GET_TICK());
	}
	/** As nmdcRequestChannel, and the user is to connect to us. */
	void nmdcExpectChannel(const string& aNick, const string& aMyNick, const string& aHubUrl, const string& aToken) {
		expectedConnections.add(aNick, aMyNick, aHubUrl, GET_TICK(), true, true);
		nmdcRequestChannel(aNick, aHubUrl, aToken);
	}
	/** The hub refused the channel we asked aNick for. */
	void nmdcChannelRefused(const string& aNick, const UserPtr& aUser, const string& aHubUrl, const string& aReason);

	/** Ask the chat channel that NAT traversal made with a user to make way for a file transfer: only one
	connection fits between the ports of two passive users. */
	void nmdcYieldChannel(const UserPtr& aUser);

	/** @return whether the connection was started */
	bool nmdcConnect(const string& aServer, const string& aPort, const string& aMyNick, const string& hubUrl, const string& encoding,
		const NmdcConnectOptions& options = NmdcConnectOptions());

	/** Outgoing connections (of NMDC, and of ADC) that have not finished their handshake, above which no more are started for others. */
	static constexpr size_t MAX_PENDING = 200;
	/** The requests of others: the longest token, how many one hub and its users have in a minute, and how long we wait for the user. */
	static constexpr size_t MAX_TOKEN = 256, MAX_REQUESTS = 2000;
	static constexpr uint64_t REQUEST_TIMEOUT = 3 * 60 * 1000;
	/** Whether a user of an ADC hub may ask us once more to be connected with (each request is kept until the user connects). */
	bool mayAsk(const OnlineUser& aUser, const string& aToken);
	/** The packets with search results that go to one address in a minute, and those for the users of one hub. */
	static constexpr size_t MAX_ANSWERS = 400, MAX_HUB_ANSWERS = 20000;
	/** Whether one more goes to an address that a hub has given to us, which can be that of somebody who has not asked for anything. */
	bool mayAnswer(const string& ip, const string& hubUrl);
	/** Whether we connect once more to what an ADC hub says is its other address (any public one, so the hub could mean somebody else). */
	bool mayValidate(const string& ip, const string& port, const string& hubUrl);
	void adcConnect(const OnlineUser& aUser, const string& aPort, const string& aToken, bool secure);
	void adcConnect(const OnlineUser& aUser, const string& aPort, const string& localPort, BufferedSocket::NatRoles natRole, const string& aToken, bool secure);

	void getDownloadConnection(const HintedUser& aUser, bool smallSlot = false);
	void onDownloadStarted(const UserConnection& connection);
	void onDownloadIdle(const UserConnection& connection);
	void force(const UserPtr& aUser);

	void disconnect(const UserPtr& user); // disconnect all transfers for the user
	void disconnect(const UserPtr& user, ConnectionType type);
	void disconnectUploads(const string& hubUrl);
	/** Close the uploads on the hubs the predicate picks; it is called without the lock held. */
	void disconnectUploads(const std::function<bool (const string& hubUrl)>& matches);
	/** Whether to refuse a connection an ignored user asks for (the Experimental option to block
	 * them): unless we download from them, it would only serve their downloads. */
	static bool refusesIgnored(const OnlineUser& user);
	void disconnectExtraMCNUpload(const UserPtr& user, const UserConnection* except = nullptr);
	void disconnectAll(); // disconnect all transfers for all users

	// Used when handing a parked CCPM connection to a newly registered
	// listener. The check is serialized with PM queue removal so a successful
	// result guarantees that any later Removed event can reach that listener.
	bool isPMConnectionActive(const UserPtr& user, const string& token) const noexcept;

	void shutdown();

	/** Find a suitable port to listen on, and start doing it */
	void listen();
	void disconnect() noexcept;

	string getPort() const;
	string getSecurePort() const;

	/** What a user's client said about itself when it connected to us or we to it; false when it hasn't. */
	bool getPeerProtocol(const UserPtr& user, PeerProtocol& peer) const;

	/** Run f on the connection that plugins know by this ID (UserConnection::pluginId), with the list of
	connections locked, so that it cannot be deleted meanwhile. Keep f short and don't call back into this class.
	@return whether there is such a connection */
	bool withConnection(uint64_t pluginId, const std::function<void (UserConnection&)>& f) const;

private:

	class Server : public Thread {
	public:
		Server(bool secure, const string& port_, const string& ipv4, const string& ipv6);
		virtual ~Server() { die = true; join(); }

		string getPort() const;

	private:
		virtual int run() noexcept;

		Socket sock;
		string port; ///< only the thread of the server changes it
		mutable CriticalSection portCS;
		bool secure;
		std::atomic_bool die;
	};

	friend class Server;

	mutable CriticalSection cs;
	// Serialize CCPM admission and its notifications without holding cs across listeners.
	CriticalSection pmAdmissionCS;

	/** All ConnectionQueueItems */
	vector<ConnectionQueueItem> cqis[CONNECTION_TYPE_LAST],
		&downloads; // shortcut

	/** All active connections */
	UserConnectionList userConnections;

	/** What the clients of the users who connected to us said about themselves. */
	PeerProtocols peerProtocols;

	struct TokenInfo {
		CID cid;
		ConnectionType type;
		string hubUrl;
		uint64_t created = GET_TICK();
	};
	using TokenMap = std::unordered_multimap<string, TokenInfo>;
	TokenMap tokens;
	// Callers hold cs. Protocol tokens are scoped to the peer that supplied them.
	TokenMap::iterator findToken(const string& token, const CID& cid);
	void eraseToken(const string& token, const CID& cid);
	struct RemovedDownloadInfo {
		CID cid;
		uint64_t tick;
	};
	unordered_map<string, RemovedDownloadInfo> removedDownloadTokens;
	uint64_t nextPMConnectionId = 0;

	ExpectedMap expectedConnections;
	RefusedConnections refusedConnections;
	NmdcChannelRequests channelRequests;
	ConnectLimiter connectLimiter;
	/** The same for all requests of a hub, and for each user of an ADC hub; and for what the log says about a hub. */
	ConnectLimiter requestLimiter, logLimiter;
	/** The packets with search results. */
	ConnectLimiter answerLimiter;
	/** Something that a hub asks for and doesn't get: some of it in a minute goes to the log. */
	void logBlocked(const string& hubUrl, const string& text);
	std::atomic_bool pendingLimitLogged { false };
	/** Whether we open a connection that a hub, or a user of it, asks us for. */
	bool mayConnect(const string& ip, const string& port, bool nat, const string& hubUrl, bool nmdc);
	bool hasShare(const string& ip, const string& port, bool nat, const string& hubUrl, size_t perEndpoint);
	/** How many connections one user may ask for in a minute: as many as a download in segments may need. */
	static size_t perUser();

	struct IncomingFloodState {
		uint64_t windowStart = 0;
		size_t attempts = 0;
	};
	unordered_map<string, IncomingFloodState> incomingFlood;
	unordered_set<string> hubsBlockingCC;

	unique_ptr<Server> server;
	unique_ptr<Server> secureServer;
	/// For these two: every thread asks for the ports, while a change of the settings replaces the servers.
	mutable CriticalSection serverCS;
	void replaceServer(unique_ptr<Server>& server, unique_ptr<Server> next);

	std::atomic_bool shuttingDown;

	friend class Singleton<ConnectionManager>;
	ConnectionManager();

	virtual ~ConnectionManager() { shutdown(); }

	UserConnection* getConnection(bool aNmdc, bool secure) noexcept;
	void putConnection(UserConnection* aConn);

	void addDownloadConnection(UserConnection* uc);
	void addNewConnection(UserConnection* uc, ConnectionType type);
	/** Find the user an NMDC connection is from, by its $MyNick (and, for one we asked for, the hub its $Lock names). */
	void identifyNmdc(UserConnection* aSource, const string& aNick, const string& aReferrer);
	/** Turn an NMDC connection into the direct chat channel that its peer announced with "$Direction PM". */
	void takeNmdcChannel(UserConnection* aSource);
	/** Logs an incoming NMDC connection that no hub asked for, with the hub it names (see RefusedConnections). */
	void logRefused(UserConnection* aSource, const string& aNick, const string& aReferrer);
	void logRefusedCounts(uint64_t aTick);

	ConnectionQueueItem& getCQI(const HintedUser& user, ConnectionType type, const string& token = Util::emptyString);
	void putCQI(ConnectionQueueItem& cqi);

	void accept(const Socket& sock, bool secure) noexcept;
	bool allowIncomingConnection(const string& remoteIp, uint64_t now);

	bool checkKeyprint(UserConnection* aSource);
	pair<bool, ConnectionType> checkToken(UserConnection* uc);
	bool checkDownload(const UserConnection* uc) const;
	bool wasRemovedDownload(const string& token, const CID& cid) const;
	bool allowNewMCN(const HintedUser& user, bool smallSlot) const;
	StringList getDownloadRoutes(const HintedUser& user, MCNDownloadType type) const;
	void removeExtraMCN(ConnectionQueueItem& current, unique_ptr<ConnectionQueueItem>& removedEvent);

	void failed(UserConnection* aSource, const string& aError, bool protocolError);

	bool checkHubCCBlock(const string& aServer, const string& aPort, const string& aHubUrl);

	// UserConnectionListener
	virtual void on(Connected, UserConnection*) noexcept;
	virtual void on(Failed, UserConnection*, const string&) noexcept;
	virtual void on(ProtocolError, UserConnection*, const string&) noexcept;
	virtual void on(CLock, UserConnection*, const string&, const string&) noexcept;
	virtual void on(Key, UserConnection*, const string&) noexcept;
	virtual void on(Direction, UserConnection*, const string&, const string&) noexcept;
	virtual void on(MyNick, UserConnection*, const string&) noexcept;
	virtual void on(Supports, UserConnection*, const StringList&) noexcept;
	virtual void on(ChannelConfirmed, UserConnection*) noexcept;

	virtual void on(AdcCommand::SUP, UserConnection*, const AdcCommand&) noexcept;
	virtual void on(AdcCommand::INF, UserConnection*, const AdcCommand&) noexcept;
	virtual void on(AdcCommand::STA, UserConnection*, const AdcCommand&) noexcept;

	// TimerManagerListener
	virtual void on(TimerManagerListener::Second, uint64_t aTick) noexcept;
	virtual void on(TimerManagerListener::Minute, uint64_t aTick) noexcept;

};

} // namespace dcpp

#endif // !defined(CONNECTION_MANAGER_H)
