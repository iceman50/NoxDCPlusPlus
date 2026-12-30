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

#ifndef DCPLUSPLUS_DCPP_NMDC_HUB_H
#define DCPLUSPLUS_DCPP_NMDC_HUB_H

#include <list>
#include <vector>

#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/settings/SettingsManager.h>

#include <dcpp/forward.h>
#include <dcpp/core/thread/CriticalSection.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/hub/Client.h>

namespace dcpp {

using std::list;

class NmdcHub : public Client, private Flags
{
public:
	using Client::send;
	using Client::connect;

	virtual void connect(const OnlineUser& aUser, const string&, ConnectionType);

	virtual bool hubMessage(const string& aMessage, bool /*thirdPerson*/ = false,
		bool /*explicitRichText*/ = false);
	virtual bool privateMessage(const OnlineUser& aUser, const string& aMessage, bool /*thirdPerson*/ = false,
		bool echo = true, bool /*explicitRichText*/ = false);
	virtual void sendUserCmd(const UserCommand& command, const ParamMap& params);
	virtual void search(int aSizeType, int64_t aSize, int aFileType, const string& aString, const string& aToken, const StringList& aExtList, const string& aKey = Util::emptyString);
	// Escaped like chat: hubs store passwords set through chat commands as the client sent them,
	// and a raw "|" would end the command early.
	virtual void password(const string& aPass) { send("$MyPass " + fromUtf8(escape(aPass)) + "|"); }
	virtual void infoImpl() { myInfo(false); }

	virtual size_t getUserCount() const { Lock l(cs); return users.size(); }
	virtual int64_t getAvailable() const;

	static string escape(const string& str) { return validateMessage(str, false); }
	static string unescape(const string& str) { return validateMessage(str, true); }

	enum StatusFrameType {
		STATUS_FRAME_NORMAL,
		STATUS_FRAME_SPOOF,
		STATUS_FRAME_DESYNC
	};

	/** Classify hub status frames that could impersonate local client output. */
	static StatusFrameType classifyStatusFrame(const string& line) noexcept;
	/** Preserve normal hub banner layout; render forged local-status text single-line safe. */
	static string sanitizeStatusMessage(const string& line);

	void emulateCommand(const string& cmd) { onLine(cmd); }
	virtual void send(const AdcCommand&) { dcassert(0); }

	static string validateMessage(string tmp, bool reverse);

	/** Bits of the status byte at the end of the connection field of a $MyINFO. */
	enum MyInfoFlags {
		MYINFO_NORMAL = 0x01,
		MYINFO_TLS = 0x10,
		MYINFO_NAT = 0x20
	};

	/** The status byte of a $MyINFO line as received; 0 when it has none. */
	static uint8_t myInfoFlag(const string& line) noexcept;

	/** What follows "ip:" in a $ConnectToMe: the port with its flags, and the sender's nick. */
	struct ConnectPort {
		string port;
		/** "S": use TLS. */
		bool secure = false;
		/** "P": a direct chat channel. */
		bool channel = false;
		/** "N" or "R" of a NAT traversal between two passive users; 0 without one. */
		char nat = 0;
		/** Named after the address in the "N" and "P" forms. */
		string sender;
	};
	/** @return false when the text is none of the forms, and ret is not to be used */
	static bool parseConnectPort(const string& field, ConnectPort& ret) noexcept;

	/** Whether to use TLS with other NMDC users. */
	static bool useTls();
	/** Whether to use direct chat channels (CCPM). */
	static bool useChannels();
	/** Whether we are passive in a way that NAT traversal can help with. */
	static bool canTraverseNat();
	/** Whether no connection can be made with this user: both sides are passive, without NAT traversal. */
	static bool isUnreachable(const User& user);
	/** Whether this hub lets us ask its users for direct chat channels. */
	virtual bool supportsDirectChat() const noexcept { return (supportFlags & SUPPORTS_CCPM) != 0; }

private:
	friend class ClientManager;
	enum SupportFlags {
		SUPPORTS_USERCOMMAND = 0x01,
		SUPPORTS_NOGETINFO = 0x02,
		SUPPORTS_USERIP2 = 0x04,
		SUPPORTS_CCPM = 0x08
	};

	/** A passive user that we sent the "N" form and whose "R" reply we await. */
	struct NatRequest {
		string nick;
		bool channel;
		bool secure;
		uint64_t tick;
	};
	static constexpr uint64_t NAT_EXPIRY = 30 * 1000;
	static constexpr size_t MAX_NAT_REQUESTS = 50;
	/** Only used on the thread of the hub's socket. */
	std::vector<NatRequest> natRequests;

	mutable CriticalSection cs;

	unordered_map<string, OnlineUser*, noCaseStringHash, noCaseStringEq> users;

	/** Whether a search's seeker is ignored: the user of a passive search ("Hub:nick"), or for an
	 * active one, which names only an address, every user of the hub at that IP (if any is). */
	bool isIgnoredSeeker(const string& seeker) const;

	/** Changed on the hub's own thread, read by all. */
	std::atomic<int> supportFlags;

	uint64_t lastUpdate;
	string lastMyInfoA;
	string lastMyInfoB;
	string lastMyInfoC;
	string lastMyInfoD;
	/** Our address as this hub's users reach it; the timer renews it (with stateCS). */
	string localIp;
	string getLocalIp() const { Lock l(stateCS); return localIp; }

	// The second is a tick in milliseconds; 32 bits wrap after 49.7 days, after which every entry looked expired and flood detection stopped.
	typedef list<pair<string, uint64_t> > FloodMap;
	typedef FloodMap::iterator FloodIter;
	FloodMap seekers;
	FloodMap flooders;
	static constexpr size_t MAX_SEEKERS = 5000;

	/** No hub lets anybody in with a longer nick (in bytes). */
	static constexpr size_t MAX_NICK = 1024;
	/** Whether the hub lists more users than a hub can have (see Client::checkCrowd). */
	bool isCrowded() const;

	NmdcHub(const string& aHubURL, bool secure = false);
	virtual ~NmdcHub();

	void clearUsers();
	void onLine(const string& aLine, int statusFlags = ClientListener::FLAG_NORMAL) noexcept;

	/** Advisory only: tells the user when the text this hub sends doesn't fit the encoding it is set
	to use. The bytes are never decoded using the guess. */
	void checkEncoding(const string& aLine) noexcept;
	string encodingChecked;
	int encodingChecks;

	OnlineUser& getUser(const string& aNick);
	OnlineUser* findUser(const string& aNick);
	void putUser(const string& aNick);

	string toUtf8(const string& str) const { return Text::nmdcToUtf8(str, getEncoding()); }
	string fromUtf8(const string& str) const { return Text::fromUtf8(str, getEncoding()); }

	void privateMessage(const string& nick, const string& aMessage);
	void validateNick(const string& aNick) { send("$ValidateNick " + fromUtf8(aNick) + "|"); }
	void key(const string& aKey) { send("$Key " + aKey + "|"); }
	void version() { send("$Version 1,0091|"); }
	void getNickList() { send("$GetNickList|"); }
	void connectToMe(const OnlineUser& aUser);
	void revConnectToMe(const OnlineUser& aUser);
	/** Ask a user for a direct chat channel; aToken is the attempt that waits for it. */
	void connectChannel(const OnlineUser& aUser, const string& aToken);
	/** Start a NAT traversal with a passive user by sending the "N" form. */
	void connectNat(const OnlineUser& aUser, bool channel);
	void onConnectToMe(const string& param);
	void onRevConnectToMe(const string& param);
	void onFailOver(const string& param);
	void myInfo(bool alwaysSend);
	void supports(const StringList& feat);
	void clearFlooders(uint64_t tick);
	bool isProtectedIP(const string& ip);

	void updateFromTag(Identity& id, const string& tag);
	void refreshLocalIp() noexcept;

	/** split an "IP:port" string in 2. */
	static pair<string, string> parseIpPort(const string& aIpPort);

	virtual void checkNick(string& nick);
	virtual bool v4only() const { return true; }

	// TimerManagerListener
	virtual void on(Second, uint64_t aTick) noexcept;
	virtual void on(Minute, uint64_t aTick) noexcept;

	virtual void on(Connected) noexcept;
	virtual void on(Line, const string& l) noexcept;
	virtual void on(Failed, const string&) noexcept;

	OnlineUserList getUsers() const;
};

} // namespace dcpp

#endif // !defined(NMDC_HUB_H)
