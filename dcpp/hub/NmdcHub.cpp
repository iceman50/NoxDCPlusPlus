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

#include "stdinc.h"
#include <dcpp/hub/NmdcHub.h>

#include <dcpp/hub/ProtectedIps.h>
#include <dcpp/hub/AdcHub.h> // the NAT0 name, as users' features are listed
#include <dcpp/message/ChatMessage.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/protocol/ProtocolFeatures.h>
#include <dcpp/core/header/format.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/util/text/StringTokenizer.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/connection/ThrottleManager.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/hub/user_command/UserCommand.h>
#include <dcpp/core/version.h>

namespace dcpp {

namespace {

bool findStarredStatusPrefix(const string& line, size_t& contentStart) noexcept {
	size_t start = 0;
	while(start < line.size() && static_cast<unsigned char>(line[start]) <= 0x20) {
		++start;
	}
	if(line.compare(start, 3, "***") != 0) {
		return false;
	}

	contentStart = start + 3;
	while(contentStart < line.size() && static_cast<unsigned char>(line[contentStart]) <= 0x20) {
		++contentStart;
	}
	return true;
}

bool hasEmbeddedNmdcCommand(const string& line, size_t start) noexcept {
	static const char* const commands[] = {
		"$Search", "$MyINFO", "$Quit", "$ConnectToMe", "$RevConnectToMe", "$SR",
		"$HubName", "$Supports", "$UserCommand", "$Lock", "$Hello", "$ForceMove",
		"$HubIsFull", "$ValidateDenide", "$UserIP", "$NickList", "$OpList", "$To:",
		"$GetPass", "$BadPass", "$ZOn", "$ValidateNick", "$MyPass", "$Version", "$Key",
		"$GetNickList", "$FailOver", "$CCPM"
	};

	for(const auto command: commands) {
		auto pos = line.find(command, start);
		while(pos != string::npos) {
			const auto end = pos + strlen(command);
			const auto commandPosition = pos == start || static_cast<unsigned char>(line[pos - 1]) > 0x20;
			if(commandPosition &&
				(end == line.size() || static_cast<unsigned char>(line[end]) <= 0x20 || line[end] == '|'))
			{
				return true;
			}
			pos = line.find(command, pos + 1);
		}
	}
	return false;
}

string escapeStatusData(const string& data, bool preserveLayout) {
	static const char hex[] = "0123456789ABCDEF";
	const auto validUtf8 = Text::validateUtf8(data);
	const auto length = std::min(data.size(), size_t { 4096 });
	string escaped;
	escaped.reserve(length);

	for(size_t i = 0; i < length; ++i) {
		const auto c = static_cast<uint8_t>(data[i]);
		switch(c) {
		case '\\': escaped += "\\\\"; break;
		case '\r': escaped += preserveLayout ? "\r" : "\\r"; break;
		case '\n': escaped += preserveLayout ? "\n" : "\\n"; break;
		case '\t': escaped += preserveLayout ? "\t" : "\\t"; break;
		default:
			if(c < 0x20 || c == 0x7f || (!validUtf8 && c >= 0x80)) {
				escaped += "\\x";
				escaped += hex[c >> 4];
				escaped += hex[c & 0x0f];
			} else {
				escaped += static_cast<char>(c);
			}
		}
	}

	if(length < data.size()) {
		escaped += "... (truncated, ";
		escaped += Util::toString(static_cast<int64_t>(data.size()));
		escaped += " bytes total)";
	}
	return escaped;
}

// Shared by every hub: the addresses are the same whichever hub asks, and one lookup is enough.
ProtectedIps& protectedIps() {
	// Never destroyed: its worker may still be inside a name lookup when the process ends.
	static ProtectedIps* const list = new ProtectedIps(
		{ "dchublist.org", "hublist.pwiam.com", "dcbase.org" },
		[](const string& host) { return Socket::resolve(host, AF_INET); });
	return *list;
}

} // unnamed namespace

NmdcHub::NmdcHub(const string& aHubURL, bool secure) :
Client(aHubURL, '|', secure),
supportFlags(0),
lastUpdate(0),
encodingChecks(0)
{
}

NmdcHub::~NmdcHub() {
	clearUsers();
}


#define checkstate() if(state != STATE_NORMAL) return

void NmdcHub::connect(const OnlineUser& aUser, const string& token, ConnectionType type) {
	checkstate();
	dcdebug("NmdcHub::connect %s\n", aUser.getIdentity().getNick().c_str());
	if(type == CONNECTION_TYPE_PM) {
		connectChannel(aUser, token);
		return;
	}
	if(ClientManager::getInstance()->isActive()) {
		connectToMe(aUser);
	} else {
		if(canTraverseNat() && aUser.getUser()->isSet(User::PASSIVE) && aUser.getUser()->isSet(User::NAT)) {
			// The transfer will be made by NAT traversal, through the ports that a chat channel may hold.
			ConnectionManager::getInstance()->nmdcYieldChannel(aUser.getUser());
		}
		revConnectToMe(aUser);
	}
}

int64_t NmdcHub::getAvailable() const {
	Lock l(cs);
	int64_t x = 0;
	for(auto& i: users) {
		x = Util::addSizes(x, std::max<int64_t>(i.second->getIdentity().getBytesShared(), 0));
	}
	return x;
}

OnlineUser& NmdcHub::getUser(const string& aNick) {
	if(aNick.size() > MAX_NICK) {
		return getUser(aNick.substr(0, Text::fitting(aNick, MAX_NICK)));
	}

	OnlineUser* u = NULL;
	{
		Lock l(cs);

		auto i = users.find(aNick);
		if(i != users.end())
			return *i->second;
	}

	UserPtr p;
	if(aNick == get(HubSettings::Nick)) {
		p = ClientManager::getInstance()->getMe();
	} else {
		p = ClientManager::getInstance()->getUser(aNick, getHubUrl());
	}

	size_t count;
	{
		Lock l(cs);
		u = users.emplace(aNick, new OnlineUser(p, *this, 0)).first->second;
		count = users.size();
		u->getIdentity().setNick(aNick);
		if(u->getUser() == getMyIdentity().getUser()) {
			setMyIdentity(u->getIdentity());
		}
	}

	ClientManager::getInstance()->putOnline(u);
	checkCrowd(count);
	return *u;
}

bool NmdcHub::isCrowded() const {
	Lock l(cs);
	return users.size() > MAX_USERS;
}

void NmdcHub::supports(const StringList& feat) {
	string x;
	for(auto& i: feat) {
		x += i + ' ';
	}
	send("$Supports " + x + '|');
}

OnlineUser* NmdcHub::findUser(const string& aNick) {
	Lock l(cs);
	auto i = users.find(aNick);
	return i == users.end() ? NULL : i->second;
}

bool NmdcHub::isIgnoredSeeker(const string& seeker) const {
	Lock l(cs);
	if(seeker.compare(0, 4, "Hub:") == 0) {
		auto i = users.find(seeker.substr(4));
		return i != users.end() && i->second->getIdentity().noChat();
	}

	auto ip = parseIpPort(seeker).first;
	if(ip.size() > 2 && ip.front() == '[' && ip.back() == ']') {
		ip = ip.substr(1, ip.size() - 2);
	}
	if(ip.empty()) {
		return false;
	}
	auto at = [&ip](const Identity& identity) { return identity.getIp4() == ip || identity.getIp6() == ip; };
	bool found = false;
	for(const auto& user: users) {
		if(user.second->getIdentity().noChat() && at(user.second->getIdentity())) {
			found = true;
		}
	}
	if(!found) {
		return false;
	}
	// Users behind one address can't be told apart: answer if any of them isn't ignored.
	for(const auto& user: users) {
		if(!user.second->getIdentity().noChat() && at(user.second->getIdentity())) {
			return false;
		}
	}
	return true;
}

void NmdcHub::putUser(const string& aNick) {
	OnlineUser* ou = NULL;
	{
		Lock l(cs);
		auto i = users.find(aNick);
		if(i == users.end())
			return;
		ou = i->second;
		users.erase(i);
	}
	ClientManager::getInstance()->putOffline(ou);
	delete ou;
}

void NmdcHub::clearUsers() {
	decltype(users) u2;

	{
		Lock l(cs);
		u2.swap(users);
	}

	for(auto& i: u2) {
		ClientManager::getInstance()->putOffline(i.second);
		delete i.second;
	}
}

void NmdcHub::updateFromTag(Identity& id, const string& tag) {
	StringTokenizer<string> tok(tag, ',');
	for(auto& i: tok.getTokens()) {
		if(i.size() < 2)
			continue;

		if(i.compare(0, 2, "H:") == 0) {
			StringTokenizer<string> t(i.substr(2), '/');
			if(t.getTokens().size() != 3)
				continue;
			id.set("HN", t.getTokens()[0]);
			id.set("HR", t.getTokens()[1]);
			id.set("HO", t.getTokens()[2]);
		} else if(i.compare(0, 2, "S:") == 0) {
			id.set("SL", i.substr(2));
		} else if(i.find("V:") != string::npos) {
			string::size_type j = i.find("V:");
			i.erase(i.begin() + j, i.begin() + j + 2);
			id.set("VE", i);
		} else if(i.compare(0, 2, "M:") == 0) {
			if(i.size() == 3) {
				if(i[2] == 'A')
					id.getUser()->unsetFlag(User::PASSIVE);
				else
					id.getUser()->setFlag(User::PASSIVE);
			}
		}
	}
	/// @todo Think about this
	id.set("TA", '<' + tag + '>');
}

NmdcHub::StatusFrameType NmdcHub::classifyStatusFrame(const string& line) noexcept {
	size_t contentStart = 0;
	if(!findStarredStatusPrefix(line, contentStart)) {
		return STATUS_FRAME_NORMAL;
	}
	return hasEmbeddedNmdcCommand(line, contentStart) ? STATUS_FRAME_DESYNC : STATUS_FRAME_SPOOF;
}

string NmdcHub::sanitizeStatusMessage(const string& line) {
	size_t contentStart = 0;
	const auto starred = findStarredStatusPrefix(line, contentStart);
	auto display = escapeStatusData(line.substr(starred ? contentStart : 0), !starred);
	if(!starred) {
		// Keep banners readable, but mark continuation lines that could look
		// like a separate local status or chat message as quoted hub output.
		size_t pos = 0;
		while((pos = display.find_first_of("\r\n", pos)) != string::npos) {
			++pos;
			const auto start = display.find_first_not_of(" \t", pos);
			if(start != string::npos && (display[start] == '[' || display[start] == '<' ||
				display.compare(start, 3, "***") == 0))
			{
				display.insert(start, "- ");
			}
		}
	}
	return display;
}

void NmdcHub::checkEncoding(const string& aLine) noexcept {
	// Look at a handful of lines per encoding setting, so a correctly configured hub costs nothing.
	const int maxChecks = 20;
	const string encoding = getEncoding();
	if(encoding != encodingChecked) {
		encodingChecked = encoding;
		encodingChecks = 0;
	}
	if(encodingChecks >= maxChecks)
		return;
	if(std::none_of(aLine.begin(), aLine.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; }))
		return;

	++encodingChecks;
	const bool validUtf8 = Text::validateUtf8(aLine);
	const bool configuredUtf8 = Text::isUtf8Charset(encoding);
	if(validUtf8 == configuredUtf8)
		return;

	encodingChecks = maxChecks;
	if(validUtf8) {
		fire(ClientListener::StatusMessage(), this,
			_("This hub appears to send UTF-8 text, but it is set to use a different encoding, so accented and non-Latin "
			"characters may look garbled. Set its encoding to 65001 (UTF-8) in the hub's Favorite Hubs properties."), ClientListener::FLAG_NORMAL);
	} else {
		fire(ClientListener::StatusMessage(), this,
			_("This hub sent text that is not valid UTF-8, so it probably uses an older encoding that matches its language "
			"(for example 1251 for Cyrillic, 1250 for Central European, 1253 for Greek, 1254 for Turkish, 932 for Japanese, "
			"936 for Simplified Chinese, 949 for Korean, 950 for Traditional Chinese). Choose it in the hub's Favorite Hubs properties."),
			ClientListener::FLAG_NORMAL);
	}
}

void NmdcHub::onLine(const string& aLine, int statusFlags) noexcept {
	if(aLine.length() == 0)
		return;

	checkEncoding(aLine);

	if(aLine[0] != '$') {
		// Stop reconnecting when the hub says we are banned during login.
		if(state != STATE_NORMAL && Util::findSubString(aLine, "banned") != string::npos) {
			setAutoReconnect(false);
		}
		string line = toUtf8(aLine);
		auto fireStatus = [this, statusFlags](const string& text, int extraFlags = ClientListener::FLAG_NORMAL) {
			auto display = sanitizeStatusMessage(unescape(text));
			if(display.empty()) {
				display = _("(empty)");
			}
			fire(ClientListener::StatusMessage(), this,
				str(F_("Hub status: %1%") % display), statusFlags | extraFlags);
		};
		if(line[0] != '<') {
			fireStatus(line);
			return;
		}
		string::size_type i = line.find('>', 2);
		if(i == string::npos) {
			fireStatus(line);
			return;
		}
		string nick = line.substr(1, i-1);
		string message;
		if((line.length()-1) > i) {
			message = line.substr(i+2);
		} else {
			fireStatus(line);
			return;
		}

		if((line.find("Hub-Security") != string::npos) && (line.find("was kicked by") != string::npos)) {
			fireStatus(line, ClientListener::FLAG_IS_SPAM);
			return;
		} else if((line.find("is kicking") != string::npos) && (line.find("because:") != string::npos)) {
			fireStatus(line, ClientListener::FLAG_IS_SPAM);
			return;
		}

		auto from = findUser(nick);
		if(from && from->getIdentity().noChat())
			return;

		if(!from) {
			OnlineUser& o = getUser(nick);
			// Assume that messages from unknown users come from the hub
			o.getIdentity().setHub(true);
			o.getIdentity().setHidden(true);
			updated(o);
			from = &o;
		}

		auto chatMessage = unescape(message);
		if(PluginManager::getInstance()->chat(DCAPI2_EV_CHAT_IN, this, from, chatMessage))
			return;

		fire(ClientListener::Message(), this, ChatMessage(chatMessage, from));
		return;
	}

	string cmd;
	string param;
	string::size_type x;

	if( (x = aLine.find(' ')) == string::npos) {
		cmd = aLine;
	} else {
		cmd = aLine.substr(0, x);
		param = toUtf8(aLine.substr(x+1));
	}

	if(cmd == "$Search") {
		if(state != STATE_NORMAL) {
			return;
		}
		string::size_type i = 0;
		string::size_type j = param.find(' ', i);
		if(j == string::npos || i == j)
			return;

		string seeker = param.substr(i, j-i);

		const auto isPassive = seeker.size() > 4 && seeker.compare(0, 4, "Hub:") == 0;

		// Filter own searches
		if(!isPassive && ClientManager::getInstance()->isActive()) {
			if(seeker == getLocalIp() + ":" + SearchManager::getInstance()->getPort()) {
				return;
			}
		} else if(
			isPassive &&
			Util::stricmp(seeker.c_str() + 4 /* Hub:seeker */, getMyNick().c_str()) == 0
		) {
			return;
		}

		i = j + 1;

		uint64_t tick = GET_TICK();
		clearFlooders(tick);

		// First, check if it's a flooder
		for(auto& fi: flooders) {
			if(fi.first == seeker) {
				return;
			}
		}

		// (No hub passes on as many searches in five seconds.)
		if(seekers.size() >= MAX_SEEKERS || flooders.size() >= MAX_SEEKERS)
			return;
		seekers.emplace_back(seeker, tick);

		int count = 0;
		for(auto& fi: seekers) {
			if(fi.first == seeker)
				count++;

			if(count > 7) {
				if(seeker.compare(0, 4, "Hub:") == 0)
					fire(ClientListener::SearchFlood(), this, seeker.substr(4));
				else
					fire(ClientListener::SearchFlood(), this, str(F_("%1% (Nick unknown)") % seeker));

				flooders.emplace_back(seeker, tick);
				return;
			}
		}

		if (param.size() < i + 9)
			return;

		int a;
		if(param[i] == 'F') {
			a = SearchManager::SIZE_DONTCARE;
		} else if(param[i+2] == 'F') {
			a = SearchManager::SIZE_ATLEAST;
		} else {
			a = SearchManager::SIZE_ATMOST;
		}
		i += 4;
		j = param.find('?', i);
		if(j == string::npos || i == j)
			return;
		string size = param.substr(i, j-i);
		i = j + 1;
		j = param.find('?', i);
		if(j == string::npos || i == j)
			return;
		int type = std::max(Util::toInt(param.substr(i, j-i)), 0) - 1;
		i = j + 1;
		string terms = unescape(param.substr(i));

		// without terms, this is an invalid search.
		if(!terms.empty()) {

			if(isPassive) {
				// mark the user as passive.

				auto u = findUser(seeker.substr(4));
				if(!u) {
					return;
				}

				if(!u->getUser()->isSet(User::PASSIVE)) {
					u->getUser()->setFlag(User::PASSIVE);
					updated(*u);
				}
			}

			fire(ClientListener::NmdcSearch(), this, seeker, a, Util::toInt64(size), type, terms);
		}

	} else if(cmd == "$MyINFO") {
		string::size_type i, j;
		i = 5;
		j = param.find(' ', i);
		if( (j == string::npos) || (j == i) )
			return;
		string nick = param.substr(i, j-i);

		if(nick.empty())
			return;

		i = j + 1;

		OnlineUser& u = getUser(nick);

		// If he is already considered to be the hub (thus hidden), probably should appear in the UserList
		if(u.getIdentity().isHidden()) {
			u.getIdentity().setHidden(false);
			u.getIdentity().setHub(false);
		}

		j = param.find('$', i);
		if(j == string::npos)
			return;

		string tmpDesc = unescape(param.substr(i, j-i));
		// Look for a tag...
		if(!tmpDesc.empty() && tmpDesc[tmpDesc.size()-1] == '>') {
			x = tmpDesc.rfind('<');
			if(x != string::npos) {
				// Hm, we have something...disassemble it...
				updateFromTag(u.getIdentity(), tmpDesc.substr(x + 1, tmpDesc.length() - x - 2));
				tmpDesc.erase(x);
			}
		}
		u.getIdentity().setDescription(tmpDesc);

		i = j + 3;
		j = param.find('$', i);
		if(j == string::npos)
			return;

		string connection = param.substr(i, j-i-1);

		u.getIdentity().setBot(connection.empty()); // No connection = bot...
		u.getIdentity().setHub(false);

		// Our own user is shared by all hubs, so its flags are left alone.
		if(u.getUser() != ClientManager::getInstance()->getMe()) {
			const auto flags = myInfoFlag(aLine);
			if(flags & MYINFO_TLS) {
				u.getUser()->setFlag(User::TLS);
			} else {
				u.getUser()->unsetFlag(User::TLS);
			}
			if(flags & MYINFO_NAT) {
				u.getUser()->setFlag(User::NAT);
			} else {
				u.getUser()->unsetFlag(User::NAT);
			}
			u.getIdentity().set("SU", (flags & MYINFO_NAT) ? AdcHub::NAT0_FEATURE : Util::emptyString);
		}

		u.getIdentity().set("CO", connection); 
		i = j + 1;
		j = param.find('$', i);

		if(j == string::npos)
			return;

		u.getIdentity().setEmail(unescape(param.substr(i, j-i)));

		i = j + 1;
		j = param.find('$', i);
		if(j == string::npos)
			return;
		u.getIdentity().setBytesShared(param.substr(i, j-i));

		if(u.getUser() == getMyIdentity().getUser()) {
			setMyIdentity(u.getIdentity());
		}

		updated(u);

	} else if(cmd == "$Quit") {
		if(!param.empty()) {
			const string& nick = param;
			OnlineUser* u = findUser(nick);
			if(!u)
				return;

			fire(ClientListener::UserRemoved(), this, *u);

			putUser(nick);
		}
	} else if(cmd == "$ConnectToMe") {
		if(state != STATE_NORMAL) {
			return;
		}
		onConnectToMe(param);
	} else if(cmd == "$RevConnectToMe") {
		if(state != STATE_NORMAL) {
			return;
		}
		onRevConnectToMe(param);
	} else if(cmd == "$FailOver") {
		onFailOver(param);
	} else if(cmd == "$CCPM") {
		// The hub refused the direct chat channel that we asked a user for.
		const auto space = param.find(' ');
		if(state != STATE_NORMAL || space == string::npos || !(supportFlags & SUPPORTS_CCPM)) {
			return;
		}
		const auto nick = param.substr(0, space);
		const auto reason = param.substr(space + 1);
		const auto u = findUser(nick);
		ConnectionManager::getInstance()->nmdcChannelRefused(fromUtf8(nick), u ? u->getUser() : UserPtr(), getHubUrl(),
			reason == "unreachable" ? _("The hub says the two of you can't reach each other") :
			reason == "denied" ? _("The hub doesn't allow a direct channel between the two of you") :
			_("The user or the hub has direct channels turned off"));
	} else if(cmd == "$SR") {
		SearchManager::getInstance()->onData(aLine);
	} else if(cmd == "$HubName") {
		// If " - " found, the first part goes to hub name, rest to description
		// If no " - " found, first word goes to hub name, rest to description

		string::size_type i = param.find(" - ");
		if(i == string::npos) {
			i = param.find(' ');
			if(i == string::npos) {
				getHubIdentity().setNick(unescape(param));
				getHubIdentity().setDescription(Util::emptyString);
			} else {
				getHubIdentity().setNick(unescape(param.substr(0, i)));
				getHubIdentity().setDescription(unescape(param.substr(i+1)));
			}
		} else {
			getHubIdentity().setNick(unescape(param.substr(0, i)));
			getHubIdentity().setDescription(unescape(param.substr(i+3)));
		}
		fire(ClientListener::HubUpdated(), this);
	} else if(cmd == "$Supports") {
		StringTokenizer<string> st(param, ' ');
		StringList& sl = st.getTokens();
		for(auto& i: sl) {
			if(i == "UserCommand") {
				supportFlags |= SUPPORTS_USERCOMMAND;
			} else if(i == "NoGetINFO") {
				supportFlags |= SUPPORTS_NOGETINFO;
			} else if(i == "UserIP2") {
				supportFlags |= SUPPORTS_USERIP2;
			} else if(i == "CCPM") {
				supportFlags |= SUPPORTS_CCPM;
			}
		}
	} else if(cmd == "$UserCommand") {
		string::size_type i = 0;
		string::size_type j = param.find(' ');
		if(j == string::npos)
			return;

		int type = Util::toInt(param.substr(0, j));
		i = j+1;
 		if(type == UserCommand::TYPE_SEPARATOR || type == UserCommand::TYPE_CLEAR) {
			int ctx = Util::toInt(param.substr(i));
			fire(ClientListener::HubUserCommand(), this, type, ctx, Util::emptyString, Util::emptyString);
		} else if(type == UserCommand::TYPE_RAW || type == UserCommand::TYPE_RAW_ONCE) {
			j = param.find(' ', i);
			if(j == string::npos)
				return;
			int ctx = Util::toInt(param.substr(i));
			i = j+1;
			j = param.find('$');
			if(j == string::npos)
				return;
			string name = unescape(param.substr(i, j-i));
			// NMDC uses '\' as a separator but both ADC and our internal representation use '/'
			Util::replace("/", "//", name);
			Util::replace("\\", "/", name);
			i = j+1;
			string command = unescape(param.substr(i, param.length() - i));
			fire(ClientListener::HubUserCommand(), this, type, ctx, name, command);
		}
	} else if(cmd == "$Lock") {
		if(state != STATE_PROTOCOL) {
			return;
		}
		state = STATE_IDENTIFY;

		// Param must not be toUtf8'd... (A hub can send the command alone, without even the space.)
		param = x == string::npos ? string() : aLine.substr(x + 1);

		if(!param.empty()) {
			string::size_type j = param.find(" Pk=");
			string lock, pk;
			if( j != string::npos ) {
				lock = param.substr(0, j);
				pk = param.substr(j + 4);
			} else {
				// Workaround for faulty linux hubs...
				j = param.find(" ");
				if(j != string::npos)
					lock = param.substr(0, j);
				else
					lock = param;
			}

			if(CryptoManager::getInstance()->isExtended(lock)) {
				supports(ProtocolFeatures::nmdcHub());
			}

			key(CryptoManager::getInstance()->makeKey(lock));
			OnlineUser& ou = getUser(get(HubSettings::Nick));
			validateNick(ou.getIdentity().getNick());
		}
	} else if(cmd == "$Hello") {
		if(!param.empty()) {
			OnlineUser& u = getUser(param);

			if(u.getUser() == getMyIdentity().getUser()) {
				if(ClientManager::getInstance()->isActive())
					u.getUser()->unsetFlag(User::PASSIVE);
				else
					u.getUser()->setFlag(User::PASSIVE);
			}

			if(state == STATE_IDENTIFY && u.getUser() == getMyIdentity().getUser()) {
				state = STATE_NORMAL;
				updateCounts(false);

				version();
				getNickList();
				myInfo(true);
			}

			updated(u);
		}
	} else if(cmd == "$ForceMove") {
		// Sent elsewhere: don't come back through the other addresses that this hub named.
		setHubFailovers(StringList());
		disconnect(false);
		fire(ClientListener::Redirect(), this, param);
	} else if(cmd == "$HubIsFull") {
		fire(ClientListener::HubFull(), this);
	} else if(cmd == "$ValidateDenide") {		// Mind the spelling...
		disconnect(false);
		fire(ClientListener::NickTaken(), this);
	} else if(cmd == "$UserIP") {
		if(!param.empty()) {
			OnlineUserList v;
			StringTokenizer<string> t(param, "$$");
			StringList& l = t.getTokens();
			for(auto& it: l) {
				string::size_type j = 0;
				if((j = it.find(' ')) == string::npos)
					continue;
				if((j+1) == it.length())
					continue;

				OnlineUser* u = findUser(it.substr(0, j));

				if(!u)
					continue;

				u->getIdentity().setIp4(it.substr(j+1));
				if(u->getUser() == getMyIdentity().getUser()) {
					setMyIdentity(u->getIdentity());
					refreshLocalIp();
				}
				v.push_back(u);
			}

			updated(v);
		}
	} else if(cmd == "$NickList") {
		if(!param.empty()) {
			OnlineUserList v;
			StringTokenizer<string> t(param, "$$");
			StringList& sl = t.getTokens();

			for(auto& it: sl) {
				if(it.empty())
					continue;
				if(isCrowded())
					break;

				v.push_back(&getUser(it));
			}

			if(!(supportFlags & SUPPORTS_NOGETINFO)) {
				string tmp;
				// Let's assume 10 characters per nick...
				tmp.reserve(v.size() * (11 + 10 + getMyNick().length()));
				string n = ' ' + fromUtf8(getMyNick()) + '|';
				for(auto& i: v) {
					tmp += "$GetINFO ";
					tmp += fromUtf8(i->getIdentity().getNick());
					tmp += n;
				}
				if(!tmp.empty()) {
					send(tmp);
				}
			}

			updated(v);
		}
	} else if(cmd == "$OpList") {
		if(!param.empty()) {
			OnlineUserList v;
			StringTokenizer<string> t(param, "$$");
			StringList& sl = t.getTokens();
			for(auto& it: sl) {
				if(it.empty())
					continue;
				if(isCrowded())
					break;
				OnlineUser& ou = getUser(it);
				ou.getIdentity().setOp(true);
				if(ou.getUser() == getMyIdentity().getUser()) {
					setMyIdentity(ou.getIdentity());
				}
				v.push_back(&ou);
			}

			updated(v);
			updateCounts(false);

			// Special...to avoid op's complaining that their count is not correctly
			// updated when they log in (they'll be counted as registered first...)
			myInfo(false);
		}
	} else if(cmd == "$To:") {
		string::size_type i = param.find("From:");
		if(i == string::npos)
			return;

		i+=6;
		string::size_type j = param.find('$', i);
		if(j == string::npos)
			return;

		string rtNick = param.substr(i, j - 1 - i);
		if(rtNick.empty())
			return;
		i = j + 1;

		if(param.size() < i + 3 || param[i] != '<')
			return;

		j = param.find('>', i);
		if(j == string::npos)
			return;

		string fromNick = param.substr(i+1, j-i-1);
		if(fromNick.empty())
			return;

		if(param.size() < j + 2) {
			return;
		}

		auto from = findUser(fromNick);
		if(from && from->getIdentity().noChat())
			return;

		auto replyTo = findUser(rtNick);

		if(!replyTo || !from) {
			if(!replyTo) {
				// Assume it's from the hub
				OnlineUser& ou = getUser(rtNick);
				ou.getIdentity().setHub(true);
				ou.getIdentity().setHidden(true);
				updated(ou);
				replyTo = &ou;
			}
			if(!from) {
				// Assume it's from the hub
				OnlineUser& ou = getUser(fromNick);
				ou.getIdentity().setHub(true);
				ou.getIdentity().setHidden(true);
				updated(ou);
				from = &ou;
			}
		}

		auto chatMessage = unescape(param.substr(j + 2));
		if(PluginManager::getInstance()->chat(DCAPI2_EV_PM_IN, this, replyTo, chatMessage))
			return;

		fire(ClientListener::Message(), this, ChatMessage(chatMessage, from, &getUser(getMyNick()), replyTo));

	} else if(cmd == "$GetPass") {
		OnlineUser& ou = getUser(getMyNick());
		ou.getIdentity().set("RG", "1");
		setMyIdentity(ou.getIdentity());
		fire(ClientListener::GetPassword(), this);
	} else if(cmd == "$BadPass") {
		setPassword(Util::emptyString);
	} else if(cmd == "$ZOn") {
		try {
			withSocket([](BufferedSocket& socket) { socket.setMode(BufferedSocket::MODE_ZPIPE); });
		} catch (const Exception& e) {
			dcdebug("NmdcHub::onLine %s failed with error: %s\n", cmd.c_str(), e.getError().c_str());
		}
	} else {
		dcassert(cmd[0] == '$');
		dcdebug("NmdcHub::onLine Unknown command %s\n", aLine.c_str());
	}
}

void NmdcHub::checkNick(string& nick) {
	for(size_t i = 0, n = nick.size(); i < n; ++i) {
		if(static_cast<uint8_t>(nick[i]) <= 32 || nick[i] == '|' || nick[i] == '$' || nick[i] == '<' || nick[i] == '>') {
			nick[i] = '_';
		}
	}
}

void NmdcHub::connectToMe(const OnlineUser& aUser) {
	checkstate();
	dcdebug("NmdcHub::connectToMe %s\n", aUser.getIdentity().getNick().c_str());
	string nick = fromUtf8(aUser.getIdentity().getNick());
	const auto securePort = ConnectionManager::getInstance()->getSecurePort();
	const bool secure = ConnectionManager::getInstance()->nmdcExpect(nick, getMyNick(), getHubUrl(),
		useTls() && aUser.getUser()->isSet(User::TLS) && !securePort.empty());
	send("$ConnectToMe " + nick + " " + getLocalIp() + ":" + (secure ? securePort + "S" : ConnectionManager::getInstance()->getPort()) + "|");
}

void NmdcHub::connectChannel(const OnlineUser& aUser, const string& aToken) {
	if(!supportsDirectChat() || !useChannels() || !aUser.getUser()->isSet(User::TLS)) {
		return;
	}
	const auto nick = fromUtf8(aUser.getIdentity().getNick());
	if(ClientManager::getInstance()->isActive()) {
		const auto securePort = ConnectionManager::getInstance()->getSecurePort();
		if(securePort.empty()) {
			return;
		}
		ConnectionManager::getInstance()->nmdcExpectChannel(nick, getMyNick(), getHubUrl(), aToken);
		send("$ConnectToMe " + nick + " " + getLocalIp() + ":" + securePort + "PS|");
	} else {
		ConnectionManager::getInstance()->nmdcRequestChannel(nick, getHubUrl(), aToken);
		send("$RevConnectToMe " + fromUtf8(getMyNick()) + " " + nick + " P|");
	}
}

void NmdcHub::connectNat(const OnlineUser& aUser, bool channel) {
	const auto tick = GET_TICK();
	natRequests.erase(std::remove_if(natRequests.begin(), natRequests.end(), [&](const NatRequest& r) {
		return tick >= r.tick + NAT_EXPIRY || (r.nick == aUser.getIdentity().getNick() && r.channel == channel);
	}), natRequests.end());
	const auto localPort = getConnection().localPort;
	if(natRequests.size() >= MAX_NAT_REQUESTS || !localPort) {
		return;
	}

	const bool secure = channel || (useTls() && aUser.getUser()->isSet(User::TLS));
	natRequests.push_back({ aUser.getIdentity().getNick(), channel, secure, tick });
	// The connection will come from the port that we reach the hub from, which our router has open for it.
	send("$ConnectToMe " + fromUtf8(aUser.getIdentity().getNick()) + " " + getLocalIp() + ":" + std::to_string(localPort) +
		"N" + (channel ? "P" : "") + (secure ? "S" : "") + " " + fromUtf8(getMyNick()) + "|");
}

void NmdcHub::onConnectToMe(const string& param) {
	auto i = param.find(' ');
	if(i == string::npos || i + 1 >= param.size()) {
		return;
	}
	++i;
	const auto j = param.find(':', i);
	if(j == string::npos) {
		return;
	}
	// Only numeric addresses: a name that another user chose is not looked up.
	const auto server = param.substr(i, j - i);
	in_addr address = {};
	if(::inet_pton(AF_INET, server.c_str(), &address) != 1 || isProtectedIP(server)) {
		return;
	}
	if(j + 1 >= param.size()) {
		return;
	}

	ConnectPort to;
	if(!parseConnectPort(param.substr(j + 1), to)) {
		// Not a form that we know: the connection refuses the port, and logs it.
		to = ConnectPort();
		to.port = param.substr(j + 1);
	}
	if(to.secure && !useTls()) {
		return;
	}

	OnlineUser* sender = to.sender.empty() ? nullptr : findUser(to.sender);
	if(!to.sender.empty() && (!sender || sender->getUser() == ClientManager::getInstance()->getMe())) {
		return;
	}
	if(to.channel && (!supportsDirectChat() || !useChannels() || sender->getIdentity().noChat())) {
		return;
	}

	// For simplicity, we make the assumption that users on a hub have the same character encoding
	NmdcConnectOptions options;
	options.secure = to.secure;
	if(to.channel) {
		options.channelPeer = fromUtf8(to.sender);
	}

	if(to.nat == 'N') {
		// A passive user asks us, passive too, to connect from the port we reach the hub from.
		const auto localPort = getConnection().localPort;
		if(!canTraverseNat() || !localPort || (!to.channel && ConnectionManager::refusesIgnored(*sender))) {
			return;
		}
		options.natRole = BufferedSocket::NAT_CLIENT;
		options.localPort = std::to_string(localPort);
		if(ConnectionManager::getInstance()->nmdcConnect(server, to.port, getMyNick(), getHubUrl(), getEncoding(), options)) {
			send("$ConnectToMe " + fromUtf8(to.sender) + " " + getLocalIp() + ":" + options.localPort +
				"R" + (to.channel ? "P" : "") + (to.secure ? "S" : "") + "|");
		}
		return;
	}

	if(to.nat == 'R') {
		// The reply to an "N" that we sent; only the chat channel form says from whom.
		const auto tick = GET_TICK();
		const auto request = std::find_if(natRequests.begin(), natRequests.end(), [&](const NatRequest& r) {
			return tick < r.tick + NAT_EXPIRY && r.channel == to.channel && r.secure == to.secure &&
				(!to.channel || r.nick == to.sender);
		});
		const auto localPort = getConnection().localPort;
		if(request == natRequests.end() || !canTraverseNat() || !localPort) {
			return;
		}
		natRequests.erase(request);
		options.natRole = BufferedSocket::NAT_SERVER;
		options.localPort = std::to_string(localPort);
		// The one who receives "R" waits for the channel that the other end announces.
		options.channelPeer.clear();
		if(to.channel) {
			ConnectionManager::getInstance()->nmdcRequestChannel(fromUtf8(to.sender), getHubUrl(), Util::emptyString);
		}
	}

	ConnectionManager::getInstance()->nmdcConnect(server, to.port, getMyNick(), getHubUrl(), getEncoding(), options);
}

void NmdcHub::onRevConnectToMe(const string& param) {
	const auto j = param.find(' ');
	if(j == string::npos) {
		return;
	}

	OnlineUser* u = findUser(param.substr(0, j));
	if(u == NULL)
		return;

	const bool channel = param.size() >= 2 && param.compare(param.size() - 2, 2, " P") == 0;
	if(channel) {
		if(!supportsDirectChat() || !useChannels() || u->getIdentity().noChat() || !u->getUser()->isSet(User::TLS) ||
			u->getUser() == ClientManager::getInstance()->getMe())
		{
			return;
		}
		const auto nick = fromUtf8(u->getIdentity().getNick());
		if(ClientManager::getInstance()->isActive()) {
			const auto securePort = ConnectionManager::getInstance()->getSecurePort();
			if(!securePort.empty()) {
				ConnectionManager::getInstance()->nmdcExpectChannel(nick, getMyNick(), getHubUrl(), Util::emptyString);
				send("$ConnectToMe " + nick + " " + getLocalIp() + ":" + securePort + "PS|");
			}
		} else if(canTraverseNat() && u->getUser()->isSet(User::NAT)) {
			connectNat(*u, true);
		}
		return;
	}

	if(ConnectionManager::refusesIgnored(*u))
		return;

	if(ClientManager::getInstance()->isActive()) {
		connectToMe(*u);
	} else if(canTraverseNat() && u->getUser()->isSet(User::NAT)) {
		if(!u->getUser()->isSet(User::PASSIVE)) {
			u->getUser()->setFlag(User::PASSIVE);
			updated(*u);
		}
		connectNat(*u, false);
	} else {
		if(!u->getUser()->isSet(User::PASSIVE)) {
			u->getUser()->setFlag(User::PASSIVE);
			// Notify the user that we're passive too...
			revConnectToMe(*u);
			updated(*u);
		}
	}
}

void NmdcHub::onFailOver(const string& param) {
	StringList urls;
	// The tokenizer has to outlive the loop: getTokens refers into it.
	StringTokenizer<string> addresses(param, ',');
	for(auto address: addresses.getTokens()) {
		if(address.empty()) {
			continue;
		}
		// An address without a protocol is one of the kind we use now.
		if(address.find("://") == string::npos) {
			address = (Client::isEncryptedUrl(getHubUrl()) ? "nmdcs://" : "dchub://") + address;
		}
		urls.push_back(address);
	}
	setHubFailovers(urls);
}

uint8_t NmdcHub::myInfoFlag(const string& line) noexcept {
	// $MyINFO $ALL nick description$ $connection+flag$email$share$
	const auto all = line.find("$ALL ");
	if(all == string::npos) {
		return 0;
	}
	const auto description = line.find('$', all + 5);
	if(description == string::npos) {
		return 0;
	}
	const auto start = description + 3;
	const auto end = start < line.size() ? line.find('$', start) : string::npos;
	if(end == string::npos || end == start) {
		return 0;
	}
	return static_cast<uint8_t>(line[end - 1]);
}

bool NmdcHub::parseConnectPort(const string& field, ConnectPort& ret) noexcept {
	const auto space = field.find(' ');
	auto port = field.substr(0, space);
	ret.sender = space == string::npos ? string() : field.substr(space + 1);

	auto takeSuffix = [&port](char c) {
		if(port.empty() || port.back() != c) {
			return false;
		}
		port.pop_back();
		return true;
	};
	ret.secure = takeSuffix('S');
	ret.channel = takeSuffix('P');
	ret.nat = takeSuffix('N') ? 'N' : takeSuffix('R') ? 'R' : 0;
	ret.port = port;

	if(port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != string::npos) {
		return false;
	}
	// Channels go only over TLS. The hub names the sender of each of them, and "N" names its sender too.
	if(ret.channel && !ret.secure) {
		return false;
	}
	const bool named = ret.channel || ret.nat == 'N';
	return named ? !ret.sender.empty() && ret.sender.find(' ') == string::npos : ret.sender.empty();
}

bool NmdcHub::useTls() {
	return SETTING(NMDC_TLS) && CryptoManager::getInstance()->TLSOk();
}

bool NmdcHub::useChannels() {
	return SETTING(ENABLE_CCPM) && useTls();
}

bool NmdcHub::canTraverseNat() {
	return !ClientManager::getInstance()->isActive() && CONNSETTING(OUTGOING_CONNECTIONS) != SettingsManager::OUTGOING_SOCKS5;
}

bool NmdcHub::isUnreachable(const User& user) {
	return user.isSet(User::PASSIVE) && !ClientManager::getInstance()->isActive() &&
		!(user.isSet(User::NAT) && canTraverseNat());
}

void NmdcHub::revConnectToMe(const OnlineUser& aUser) {
	checkstate();
	dcdebug("NmdcHub::revConnectToMe %s\n", aUser.getIdentity().getNick().c_str());
	send("$RevConnectToMe " + fromUtf8(getMyNick()) + " " + fromUtf8(aUser.getIdentity().getNick()) + "|");
}

bool NmdcHub::hubMessage(const string& aMessage, bool thirdPerson, bool explicitRichText) {
	if(explicitRichText || state != STATE_NORMAL) return false;
	// Plugins may change or keep back what is said.
	string changed;
	const string* body = &aMessage;
	if(auto* plugins = PluginManager::getInstance(); plugins->wants(DCAPI2_EV_CHAT_OUT)) {
		changed = aMessage;
		if(plugins->chat(DCAPI2_EV_CHAT_OUT, this, nullptr, changed, thirdPerson ? DCAPI2_CHATF_THIRD_PERSON : 0u))
			return true;
		body = &changed;
	}
	send(fromUtf8( "<" + getMyNick() + "> " + escape(thirdPerson ? "/me " + *body : *body) + "|" ) );
	return true;
}

void NmdcHub::myInfo(bool alwaysSend) {
	checkstate();

	reloadSettings(false);

	string tmp1 = ";MnwCB**\x1fU9";
	string tmp2 = "+L9";
	string tmp3 = "+G9";
	string tmp4 = "+R9";
	string tmp5 = "+N9";
	string::size_type i;

	for(i = 0; i < tmp1.size(); i++) {
		tmp1[i]++;
	}
	for(i = 0; i < 3; i++) {
		tmp2[i]++; tmp3[i]++; tmp4[i]++; tmp5[i]++;
	}
	char modeChar = '?';
	if(CONNSETTING(OUTGOING_CONNECTIONS) == SettingsManager::OUTGOING_SOCKS5)
		modeChar = '5';
	else if(ClientManager::getInstance()->isActive())
		modeChar = 'A';
	else
		modeChar = 'P';

	string uploadSpeed;
	int upLimit = ThrottleManager::getInstance()->getUpLimit();
	if (upLimit > 0) {
		uploadSpeed = Util::toString(upLimit) + " KiB/s";
	} else {
		uploadSpeed = SETTING(UPLOAD_SPEED);
	}

	string uMin = (SETTING(MIN_UPLOAD_SPEED) == 0) ? Util::emptyString : tmp5 + Util::toString(SETTING(MIN_UPLOAD_SPEED));
	string myInfoA =
		"$MyINFO $ALL " + fromUtf8(getMyNick()) + " " + fromUtf8(escape(get(HubSettings::Description))) +
		tmp1 + versionString + tmp2 + modeChar + tmp3 + getCounts();
	string myInfoB = tmp4 + Util::toString(SETTING(SLOTS));
	const auto flags = static_cast<char>(MYINFO_NORMAL | (useTls() ? MYINFO_TLS : 0) | (canTraverseNat() ? MYINFO_NAT : 0));
	string myInfoC = uMin +
		">$ $" + uploadSpeed + flags + "$" + fromUtf8(escape(get(HubSettings::Email))) + '$';
	string myInfoD = std::to_string(ShareManager::getInstance()->getShareSizeForHub(getHubUrl())) + "$|";
	// we always send A and C; however, B (slots) and D (share size) can frequently change so we delay them if needed
 	if(lastMyInfoA != myInfoA || lastMyInfoC != myInfoC ||
		alwaysSend || ((lastMyInfoB != myInfoB || lastMyInfoD != myInfoD) && lastUpdate + 15*60*1000 < GET_TICK())) {
 		dcdebug("MyInfo %s...\n", getMyNick().c_str());
 		send(myInfoA + myInfoB + myInfoC + myInfoD);
 		lastMyInfoA = myInfoA;
 		lastMyInfoB = myInfoB;
		lastMyInfoC = myInfoC;
		lastMyInfoD = myInfoD;
 		lastUpdate = GET_TICK();
	}
}

void NmdcHub::search(int aSizeType, int64_t aSize, int aFileType, const string& aString, const string&, const StringList&, const string&) {
	checkstate();
	char c1 = (aSizeType == SearchManager::SIZE_DONTCARE) ? 'F' : 'T';
	char c2 = (aSizeType == SearchManager::SIZE_ATLEAST) ? 'F' : 'T';
	string tmp = ((aFileType == SearchManager::TYPE_TTH) ? "TTH:" + aString : fromUtf8(escape(aString)));
	string::size_type i;
	while((i = tmp.find(' ')) != string::npos) {
		tmp[i] = '$';
	}
	string tmp2;
	if(ClientManager::getInstance()->isActive()) {
		tmp2 = getLocalIp() + ':' + SearchManager::getInstance()->getPort();
	} else {
		tmp2 = "Hub:" + fromUtf8(getMyNick());
	}
	send("$Search " + tmp2 + ' ' + c1 + '?' + c2 + '?' + Util::toString(aSize) + '?' + Util::toString(aFileType+1) + '?' + tmp + '|');
}

string NmdcHub::validateMessage(string tmp, bool reverse) {
	if(reverse) {
		Util::replace("&#36;", "$", tmp);
		Util::replace("&#124;", "|", tmp);
		Util::replace("&amp;", "&", tmp);
	} else {
		Util::replace("&amp;", "&amp;amp;", tmp);
		Util::replace("&#36;", "&amp;#36;", tmp);
		Util::replace("&#124;", "&amp;#124;", tmp);
		Util::replace("$", "&#36;", tmp);
		Util::replace("|", "&#124;", tmp);
	}
	return tmp;
}

void NmdcHub::privateMessage(const string& nick, const string& message) {
	send("$To: " + fromUtf8(nick) + " From: " + fromUtf8(getMyNick()) + " $" + fromUtf8(escape("<" + getMyNick() + "> " + message)) + "|");
}

bool NmdcHub::privateMessage(const OnlineUser& aUser, const string& aMessage, bool /*thirdPerson*/, bool echo,
	bool explicitRichText)
{
	if(explicitRichText || state != STATE_NORMAL) return false;

	privateMessage(aUser.getIdentity().getNick(), aMessage);
	// Emulate a returning message...
	if(echo) {
		Lock l(cs);
		auto ou = findUser(getMyNick());
		if(ou) {
			fire(ClientListener::Message(), this, ChatMessage(aMessage, ou, &aUser, ou));
		}
	}
	return true;
}

void NmdcHub::sendUserCmd(const UserCommand& command, const ParamMap& params) {
	checkstate();
	string cmd = Util::formatParams(command.getCommand(), params, escape);
	if(command.isChat()) {
		if(command.getTo().empty()) {
			hubMessage(cmd);
		} else {
			privateMessage(command.getTo(), cmd);
		}
	} else {
		send(fromUtf8(cmd));
	}
}

void NmdcHub::clearFlooders(uint64_t aTick) {
	while(!seekers.empty() && seekers.front().second + (5 * 1000) < aTick) {
		seekers.pop_front();
	}

	while(!flooders.empty() && flooders.front().second + (120 * 1000) < aTick) {
		flooders.pop_front();
	}
}

bool NmdcHub::isProtectedIP(const string& ip) {
	if(protectedIps().contains(ip)) {
		fire(ClientListener::StatusMessage(), this, str(F_("This hub is trying to use your client to spam %1%, please urge hub owner to fix this") % ip));
		return true;
	}
	return false;
}

void NmdcHub::refreshLocalIp() noexcept {
	// (Other threads go on using the last one meanwhile.)
	string ip;
	if(!CONNSETTING(NO_IP_OVERRIDE) || getUserIp4().empty()) {
		// Best case - the server detected it
		ip = getMyIdentity().getIp();
	}
	if(ip.empty()) {
		ip = getUserIp4();
		if(!ip.empty()) {
			ip = Socket::resolve(ip, AF_INET);
		}
		if(ip.empty()) {
			ip = getConnection().localIp;
			if(ip.empty()) {
				ip = Util::getLocalIp(false);
			}
		}
	}

	Lock l(stateCS);
	localIp = move(ip);
}

pair<string, string> NmdcHub::parseIpPort(const string& aIpPort) {
	string ip, port;

	auto i = aIpPort.rfind(':');
	if (i == string::npos) {
		ip = aIpPort;
	} else {
		ip = aIpPort.substr(0, i);
		port = aIpPort.substr(i + 1);
	}

	return make_pair(move(ip), move(port));
}

void NmdcHub::on(Connected) noexcept {
	Client::on(Connected());

	if(state != STATE_PROTOCOL) {
		return;
	}

	supportFlags = 0;
	natRequests.clear();
	lastMyInfoA.clear();
	lastMyInfoB.clear();
	lastMyInfoC.clear();
	lastMyInfoD.clear();
	lastUpdate = 0;
	refreshLocalIp();
}

void NmdcHub::on(Line, const string& aLine) noexcept {
	Client::on(Line(), aLine);

	const auto frameType = classifyStatusFrame(aLine);
	if(frameType == STATUS_FRAME_DESYNC) {
		setAutoReconnect(false);
		fire(ClientListener::StatusMessage(), this,
			_("Blocked a suspicious NMDC status frame containing an embedded protocol command; automatic reconnect has been disabled."),
			ClientListener::FLAG_IS_PROTOCOL_SPOOF);
		disconnect(true);
		return;
	}

	if(frameType == STATUS_FRAME_SPOOF) {
		// Keep forged local-status text away from network plugins and render it as inert hub output.
		onLine(aLine, ClientListener::FLAG_IS_PROTOCOL_SPOOF);
		return;
	}

	// Plugins see the line as the hub sent it (in the hub's charset).
	if(auto* plugins = PluginManager::getInstance(); plugins->wants(DCAPI2_EV_NET_HUB_IN)) {
		const auto verdict = plugins->hubLine(*this, false, aLine.data(), aLine.size());
		if(verdict.consumed())
			return;
		if(verdict.replaced()) {
			if(!verdict.data.empty())
				onLine(verdict.data);
			return;
		}
	}

	onLine(aLine);
}

void NmdcHub::on(Failed, const string& aLine) noexcept {
	clearUsers();
	Client::on(Failed(), aLine);
}

void NmdcHub::on(Second, uint64_t aTick) noexcept {
	Client::on(Second(), aTick);

	if(state == STATE_NORMAL && (aTick > (getLastActivity() + 120*1000)) ) {
		send("|", 1);
	}
}

void NmdcHub::on(Minute, uint64_t aTick) noexcept {
	if(!hasSocket()) return;

	refreshLocalIp();

	// The first lookup used to wait until the program had run for a day, and ran here on the timer
	// thread. It now starts at the first Minute, on a worker thread.
	protectedIps().refreshIfDue(aTick);
}

OnlineUserList NmdcHub::getUsers() const {
	Lock l(cs);
	OnlineUserList ret;
	ret.reserve(users.size());
	for(auto& i: users)
		ret.push_back(i.second);
	return ret;
}

} // namespace dcpp
