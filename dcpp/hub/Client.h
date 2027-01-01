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

#ifndef DCPLUSPLUS_DCPP_CLIENT_H
#define DCPLUSPLUS_DCPP_CLIENT_H

#include <dcpp/core/header/compiler.h>

#include <dcpp/connection/socket/BufferedSocketListener.h>
#include <dcpp/hub/ClientListener.h>
#include <dcpp/connection/ConnectionType.h>
#include <dcpp/forward.h>
#include <dcpp/settings/HubSettings.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/plugins/PluginIds.h>
#include <dcpp/core/Speaker.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/header/typedefs.h>

#include <atomic>

namespace dcpp {

/** Yes, this should probably be called a Hub */
class Client :
	public Speaker<ClientListener>,
	public BufferedSocketListener,
	protected TimerManagerListener
{
public:
	Client(const Client&) = delete;
	Client& operator=(const Client&) = delete;

	virtual void connect();
	void connectWithCredentials(const string& nick, const string& password);
	virtual void disconnect(bool graceless);

	virtual void connect(const OnlineUser& user, const string& token, ConnectionType type) = 0;
	virtual bool hubMessage(const string& aMessage, bool thirdPerson = false,
		bool explicitRichText = false) = 0;
	virtual bool privateMessage(const OnlineUser& user, const string& aMessage, bool thirdPerson = false,
		bool echo = true, bool explicitRichText = false) = 0;
	/** Whether this hub route has negotiated support for ADC RTF0 messages. */
	virtual bool supportsRichText() const noexcept { return false; }
	/** Whether an NMDC hub lets its users open direct chat channels (CCPM) with each other; ADC users say
	so themselves. */
	virtual bool supportsDirectChat() const noexcept { return false; }
	virtual void sendUserCmd(const UserCommand& command, const ParamMap& params) = 0;
	virtual void search(int aSizeMode, int64_t aSize, int aFileType, const string& aString, const string& aToken, const StringList& aExtList, const string& aKey) = 0;
	virtual void password(const string& pwd) = 0;
	/** Send new information about oneself. Thread-safe. */
	void info(Holder h = nullptr);
	/** A file is shared for a while with everyone on this hub. */
	virtual void tempShareAdded() { }

	virtual size_t getUserCount() const = 0;
	/** The users now in the hub (the objects live as long as the hub is connected; use them on the hub's callbacks). */
	OnlineUserList getOnlineUsers() const { return getUsers(); }
	virtual int64_t getAvailable() const = 0;

	/** Handle a line as if the hub had sent it. Only on the hub's own thread (see callAsync): what the hub object keeps
	about the connection is not for other threads. */
	virtual void emulateCommand(const string& cmd) = 0;
	/** Run something on the thread of this hub's socket, where its lines are handled; later, and not at all if the hub has no
	connection or is going away. Thread-safe. Closing the hub waits for a function that is running, so it may use the hub. */
	void callAsync(std::function<void ()> f);
	virtual void send(const AdcCommand& command) = 0;

	/** Whether the last connection was refused because the hub's certificate didn't have the expected keyprint. */
	bool isKeyprintMismatch() const noexcept { return keyprintMismatch; }
	/** The features the hub announced (ADC's four letter names); none for NMDC. */
	virtual StringList getHubSupports() const { return StringList(); }

	bool isConnected() const;
	bool isSecure() const;
	bool isTrusted() const;
	string getCipherName() const;
	string getTlsInfo() const;
	ByteVector getKeyprint() const;

	bool isOp() const { return getMyIdentity().isOp(); }

	/* All threads ask for the texts below (and get copies) while the hub connects again on another one. */
	string getPort() const { Lock l(stateCS); return port; }
	string getAddress() const { Lock l(stateCS); return address; }

	string getIp() const { Lock l(stateCS); return connection.ip; }
	string getIpPort() const { Lock l(stateCS); return connection.ip + ':' + port; }

	/** What the settings, the group of the favorite hub and the favorite hub itself say for this hub. They are read again each
	time our information is sent, on whatever thread that is. (Const, as assigning to a copy would do nothing: see set.) */
	const string get(HubSettings::HubStrSetting setting) const { Lock l(stateCS); return settings.get(setting); }
	const tribool get(HubSettings::HubBoolSetting setting) const { Lock l(stateCS); return settings.get(setting); }
	int get(HubSettings::HubIntSetting setting) const { Lock l(stateCS); return settings.get(setting); }
	/** Choose something else for this hub: a nick holds until the next connection, whether joins are shown until the settings change. */
	void set(HubSettings::HubStrSetting setting, const string& value) { Lock l(stateCS); settings.get(setting) = value; }
	void set(HubSettings::HubBoolSetting setting, tribool value) { Lock l(stateCS); settings.get(setting) = value; }

	/** Send a ClientListener::Updated signal for every connected user. */
	void updateUsers();

	static string getCounts();

	void setActive();
	void reconnect();
	void shutdown();
	bool isActive() const;
	bool isActiveV4() const;
	bool isActiveV6() const;

	void send(const string& aMessage) { send(aMessage.c_str(), aMessage.length()); }
	/** @param binary whether the bytes are not a text line (plugins are told) */
	void send(const char* aMessage, size_t aLen, bool binary = false);

	/** The ID plugins know this hub by (see PluginIds.h): fixed for the life of the object and never reused. */
	const uint64_t pluginId;
	/** The byte that ends a command of this hub's protocol ('|' for NMDC, a newline for ADC). */
	char getSeparator() const noexcept { return separator; }

	string getMyNick() const { return getMyIdentity().getNick(); }
	string getHubName() const { return getHubIdentity().getNick().empty() ? getHubUrl() : getHubIdentity().getNick(); }
	string getHubDescription() const { return getHubIdentity().getDescription(); }

	// Keep the logical hub identity stable while a failover endpoint is active.
	const string& getHubUrl() const { return hubUrl; }
	string getConnectionUrl() const { Lock l(stateCS); return connectionUrl; }
	bool isUsingFailover() const { return usingFailover; }
	/** Validate a failover URL without changing client state. requirePublic is for the ones a hub names: they may not lead
	to this computer or into the local network (Util::isPublicHost). */
	static bool isValidFailoverUrl(const string& url, bool adcClient, bool requirePublic = false);
	/** Whether a hub address asks for an encrypted connection (adcs:// or nmdcs://). */
	static bool isEncryptedUrl(const string& url) noexcept;
	/** Whether going to target, at this hub's request, would give up the encryption of its address or of
	the connection to it. */
	bool isDowngrade(const string& target) const noexcept;
	/** The addresses that the hub itself names for when it can't be reached (NMDC $FailOver); they are tried
	after the user's own, and saved in the favorite hub when the user gave none. An empty list removes them. */
	void setHubFailovers(const StringList& urls);

	GETSET(Identity, hubIdentity, HubIdentity);
	Identity& getHubIdentity() { return hubIdentity; }

	// break this GETSET up to add a setSelf call.
private:
	Identity myIdentity;
public:
	const Identity& getMyIdentity() const { return myIdentity; }
	template<typename GetSetT> void setMyIdentity(GetSetT&& myIdentity) {
		myIdentity.setSelf();
		this->myIdentity = std::forward<GetSetT>(myIdentity);
	}

	GETSET(uint32_t, uniqueId, UniqueId);
	string getPassword() const { Lock l(stateCS); return defpassword; }
	void setPassword(const string& value) { Lock l(stateCS); defpassword = value; }
	uint32_t getReconnDelay() const noexcept { return reconnDelay; }
	void setReconnDelay(uint32_t value) noexcept { reconnDelay = value; }
	uint64_t getLastActivity() const noexcept { return lastActivity.load(std::memory_order_relaxed); }
	void setLastActivity(uint64_t value) noexcept { lastActivity.store(value, std::memory_order_relaxed); }
	bool getRegistered() const noexcept { return registered; }
	void setRegistered(bool value) noexcept { registered = value; }
	bool getAutoReconnect() const noexcept { return autoReconnect; }
	void setAutoReconnect(bool value) noexcept { autoReconnect = value; }
	string getEncoding() const { Lock l(stateCS); return encoding; }
	void setEncoding(const string& value) { Lock l(stateCS); encoding = value; }

protected:
	friend class ClientManager;
	Client(const string& hubURL, char separator, bool secure_);
	virtual ~Client();

	enum CountType {
		COUNT_NORMAL,
		COUNT_REGISTERED,
		COUNT_OP,
		COUNT_UNCOUNTED,
	};

	static std::atomic_long counts[COUNT_UNCOUNTED];

	enum State {
		STATE_CONNECTING,	///< Waiting for socket to connect
		STATE_PROTOCOL,		///< Protocol setup
		STATE_IDENTIFY,		///< Nick setup
		STATE_VERIFY,		///< Checking password
		STATE_NORMAL,		///< Running
		STATE_DISCONNECTED,	///< Nothing in particular
	};
	std::atomic<State> state;

	/** The connection, or the last one. Callbacks of the socket, on its own thread, use it as it is: it only changes once they have
	ended (see releaseSocket). All others need withSocket. */
	BufferedSocket *sock;

	/** For sock and for what other threads ask for while the hub connects again: the settings and the texts.
	Nothing that waits, and no callback, runs with this lock held. */
	mutable CriticalSection stateCS;

	/** Use the connection on any thread; f does not run when there is none. Keep it to what the socket does on its own thread later. */
	template<typename F>
	void withSocket(F&& f) const {
		Lock l(stateCS);
		if(sock) {
			f(*sock);
		}
	}
	bool hasSocket() const { Lock l(stateCS); return sock; }

	/** What is known of the connection once it is made. The socket itself is not to be asked by other threads: its own can end
	the connection, and with it all that TLS knows, at any moment. */
	struct ConnectionInfo {
		string ip;
		string localIp;
		uint16_t localPort = 0;
		bool v6 = false;
		bool secure = false;
		bool trusted = false;
		string cipherName;
		string tlsInfo;
		ByteVector keyprint;
	};
	ConnectionInfo getConnection() const { Lock l(stateCS); return connection; }
	/** Take these from the socket: on its thread, when it is connected. */
	void noteConnection();
	/** Update hub counts. Thread-safe. */
	void updateCounts(bool aRemove);
	void updateActivity() noexcept { setLastActivity(GET_TICK()); }

	void updated(OnlineUser& user);
	void updated(OnlineUserList& users);

	/** A hub can list users without end, and each one takes some memory here. No hub has as many as this. */
	static constexpr size_t MAX_USERS = 100000;
	/** To call with the number of users after one was added: a hub that lists more than that is left, and not connected again by itself. */
	void checkCrowd(size_t count) noexcept;

	/** Reload details from favmanager or settings */
	void reloadSettings(bool updateNick);
	/// Get the external IP the user has defined for this hub, if any.
	string getUserIp4() const;
	string getUserIp6() const;

	virtual void checkNick(string& nick) = 0;

	// TimerManagerListener
	virtual void on(Second, uint64_t aTick) noexcept;

	// BufferedSocketListener
	virtual void on(Connecting) noexcept { fire(ClientListener::Connecting(), this); }
	virtual void on(Connected) noexcept;
	virtual void on(Line, const string& aLine) noexcept;
	virtual void on(Failed, const string&) noexcept;

	virtual bool v4only() const = 0;

private:
	std::atomic<uint64_t> lastActivity;
	std::atomic<bool> keyprintMismatch { false };
	/** Connecting (the user, the timer, the socket when it goes on to the next address) and closing: one at a time. The user waits for
	it; the callbacks of the timer and of the socket don't, as the one who has it may be waiting for them to end. */
	CriticalSection connectCS;
	/** Give the connection back; needs connectCS. */
	void releaseSocket();
	bool setConnectionUrl(const string& hubURL, bool validateProtocol = true);
	void setFailoverUrls(const StringList& urls);
	bool advanceFailoverUrl();
	void connectImpl(bool resetAttemptedHubUrls, const string* nick = nullptr, const string* password = nullptr);
	void markHubUrlAttempted(const string& connectionURL);
	bool hasAttemptedHubUrl(const string& hubURL) const;

	virtual OnlineUserList getUsers() const = 0;
	virtual void infoImpl() = 0;

	const string hubUrl;
	string connectionUrl;
	string address;
	string keyprint;
	string port;
	ConnectionInfo connection;
	HubSettings settings;
	string defpassword;
	string encoding;
	std::atomic<uint32_t> reconnDelay;
	std::atomic<bool> registered;
	std::atomic<bool> autoReconnect;
	char separator;
	bool secure;
	StringList failoverUrls;
	/** See setHubFailovers; kept while the client lives, across reconnects. */
	StringList hubFailoverUrls;
	StringSet attemptedHubUrls;
	size_t failoverIndex;
	std::atomic<bool> usingFailover;
	CountType countType;
	/** What the settings said of these two when they were last read; the window of the hub can choose otherwise (/showjoins). */
	tribool settingsShowJoins { indeterminate };
	tribool settingsFavShowJoins { indeterminate };
};

} // namespace dcpp

#endif // !defined(CLIENT_H)
