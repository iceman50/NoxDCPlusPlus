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
#include <dcpp/hub/Client.h>

#include <dcpp/connection/socket/BufferedSocket.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/header/format.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/plugins/PluginManager.h>

#include <dcpp/hub/AdcHub.h> // for dynamic_cast

namespace dcpp {

std::atomic_long Client::counts[COUNT_UNCOUNTED];

static std::atomic<uint32_t> idCounter { 0 };

Client::Client(const string& hubURL, char separator_, bool secure_) :
	pluginId(newPluginId(PluginIdKind::Hub)),
	myIdentity(ClientManager::getInstance()->getMe(), 0), uniqueId(++idCounter),
	state(STATE_DISCONNECTED), sock(0), lastActivity(GET_TICK()),
	hubUrl(hubURL), connectionUrl(hubURL), encoding(Text::systemCharset),
	reconnDelay(120), registered(false), autoReconnect(false), separator(separator_),
	secure(secure_), failoverIndex(0), usingFailover(false), countType(COUNT_UNCOUNTED)
{
	string file, proto, query, fragment;
	Util::decodeUrl(hubURL, proto, address, port, file, query, fragment);
	keyprint = Util::decodeQuery(query)["kp"];

	TimerManager::getInstance()->addListener(this);
}

Client::~Client() {
	dcassert(!sock);

	// In case we were deleted before we Failed
	FavoriteManager::getInstance()->removeUserCommand(getHubUrl());
	TimerManager::getInstance()->removeListener(this);
	updateCounts(true);
}

void Client::reconnect() {
	connect();
}

void Client::shutdown() {
	// First of all no more automatic reconnects: one could make a new connection while this one is given back.
	TimerManager::getInstance()->removeListener(this);

	Lock l(connectCS);
	releaseSocket();
}

void Client::releaseSocket() {
	// (Without a lock: only this and connectImpl change it, and both have connectCS.)
	if(auto* const old = sock) {
		// Waits for a callback that is running, which may use the socket until it ends.
		old->removeListeners();
		{
			Lock l(stateCS);
			sock = nullptr;
		}
		// From here on it can be gone at any moment.
		BufferedSocket::putSocket(old);
	}
}

void Client::reloadSettings(bool updateNick) {
	// Put together apart: other threads go on reading the settings meanwhile.
	auto next = SettingsManager::getInstance()->getHubSettings();
	StringList failovers;

	// Start from the default so clearing a favorite's encoding takes effect.
	string newEncoding = SETTING(NMDC_ENCODING);
	if(newEncoding.empty())
		newEncoding = Text::systemCharset;

	string password;
	FavoriteManager::getInstance()->readFavoriteHub(getHubUrl(), [&](const FavoriteHubEntry& fav) {
		FavoriteManager::getInstance()->mergeHubSettings(fav, next);

		password = fav.getPassword();

		if(!fav.getEncoding().empty())
			newEncoding = fav.getEncoding();

		failovers = fav.getFailoverServers();
	});
	if(!password.empty())
		setPassword(password);
	setFailoverUrls(failovers);

	if(updateNick)
		checkNick(next.get(HubSettings::Nick));

	Lock l(stateCS);
	/// @todo update the nick in ADC hubs?
	if(!updateNick)
		next.get(HubSettings::Nick) = settings.get(HubSettings::Nick);

	// What /showjoins and /favshowjoins chose in the window of the hub lasts until the settings change: this runs
	// each time our information is sent, once a minute at least.
	const auto keepChoice = [&](HubSettings::HubBoolSetting setting, tribool& before) {
		const auto now = next.get(setting);
		if(toInt(now) == toInt(before))
			next.get(setting) = settings.get(setting);
		before = now;
	};
	keepChoice(HubSettings::ShowJoins, settingsShowJoins);
	keepChoice(HubSettings::FavShowJoins, settingsFavShowJoins);

	settings = std::move(next);
	encoding = std::move(newEncoding);
}

string Client::getUserIp4() const {
	const auto ip = get(HubSettings::UserIp);
	return ip.empty() ? CONNSETTING(EXTERNAL_IP) : ip;
}

string Client::getUserIp6() const {
	const auto ip = get(HubSettings::UserIp6);
	return ip.empty() ? CONNSETTING(EXTERNAL_IP6) : ip;
}

bool Client::isActive() const {
	return isActiveV4() || isActiveV6();
}

bool Client::isActiveV4() const {
	return get(HubSettings::Connection) != SettingsManager::INCOMING_PASSIVE && get(HubSettings::Connection) != SettingsManager::INCOMING_DISABLED;
}

bool Client::isActiveV6() const {
	return !v4only() && get(HubSettings::Connection6) != SettingsManager::INCOMING_PASSIVE && get(HubSettings::Connection6) != SettingsManager::INCOMING_DISABLED;
}

void Client::connect() {
	Lock l(connectCS);
	connectImpl(true);
}

void Client::connectWithCredentials(const string& nick, const string& password) {
	Lock l(connectCS);
	connectImpl(true, &nick, &password);
}

/** Needs connectCS. */
void Client::connectImpl(bool resetAttemptedHubUrls, const string* nick, const string* password) {
	// The previous connection goes first: its callbacks use what is changed below.
	releaseSocket();

	if(resetAttemptedHubUrls) {
		attemptedHubUrls.clear();
		setConnectionUrl(hubUrl, false);
		usingFailover = false;
	}
	markHubUrlAttempted(connectionUrl);
	updateActivity();
	keyprintMismatch = false;

	// The previous session no longer contributes while reconnecting or failing over.
	state = STATE_CONNECTING;
	updateCounts(true);

	setAutoReconnect(true);
	setReconnDelay(120 + Util::rand(0, 60));
	reloadSettings(true);
	if(nick && !nick->empty()) set(HubSettings::Nick, *nick);
	if(password) setPassword(*password);
	setRegistered(false);
	setMyIdentity(Identity(ClientManager::getInstance()->getMe(), 0));
	setHubIdentity(Identity());

	try {
		// (Others see it only when it is on its way.)
		Lock l(stateCS);
		sock = BufferedSocket::getSocket(separator, v4only());
		sock->addListener(this);
		sock->connect(address, port, secure, SETTING(ALLOW_UNTRUSTED_HUBS), true, keyprint);
	} catch(const Exception& e) {
		state = STATE_DISCONNECTED;
		fire(ClientListener::Failed(), this, e.getError());
	}
}

void Client::setFailoverUrls(const StringList& urls) {
	failoverUrls.clear();
	failoverIndex = 0;

	for(auto& url: urls) {
		if(url.empty())
			continue;
		if(Util::stricmp(url, hubUrl) == 0)
			continue;
		bool duplicate = false;
		for(auto& existing: failoverUrls) {
			if(Util::stricmp(existing, url) == 0) {
				duplicate = true;
				break;
			}
		}
		if(!duplicate)
			failoverUrls.push_back(url);
	}
}

bool Client::isValidFailoverUrl(const string& url, bool adcClient, bool requirePublicNumeric) {
	string protocol, host, candidatePort, file, query, fragment;
	Util::decodeUrl(url, protocol, host, candidatePort, file, query, fragment);
	protocol = Text::toLower(protocol);

	const bool validProtocol = adcClient ? (protocol == "adc" || protocol == "adcs") :
		(protocol == "dchub" || protocol == "nmdcs");
	if(!validProtocol || host.empty() || candidatePort.empty() || candidatePort.size() > 5) {
		return false;
	}

	unsigned portValue = 0;
	for(const auto ch: candidatePort) {
		if(ch < '0' || ch > '9') {
			return false;
		}
		portValue = portValue * 10 + static_cast<unsigned>(ch - '0');
	}
	if(portValue == 0 || portValue > 65535) {
		return false;
	}

	if(requirePublicNumeric) {
		in_addr address4 = {};
		in6_addr address6 = {};
		if(::inet_pton(AF_INET, host.c_str(), &address4) == 1 && !Util::isPublicIp(host, false)) {
			return false;
		}
		if(::inet_pton(AF_INET6, host.c_str(), &address6) == 1 && !Util::isPublicIp(host, true)) {
			return false;
		}
	}

	return true;
}

bool Client::isEncryptedUrl(const string& url) noexcept {
	return Util::strnicmp(url.c_str(), "adcs://", 7) == 0 || Util::strnicmp(url.c_str(), "nmdcs://", 8) == 0;
}

bool Client::isDowngrade(const string& target) const noexcept {
	return (isEncryptedUrl(hubUrl) || isEncryptedUrl(getConnectionUrl())) && !isEncryptedUrl(target);
}

void Client::setHubFailovers(const StringList& urls) {
	// A hub that lists more than this is not to be followed through all of them.
	constexpr size_t maxHubFailovers = 10;

	const bool adcClient = dynamic_cast<AdcHub*>(this) != nullptr;
	StringList accepted;
	for(const auto& url: urls) {
		if(accepted.size() < maxHubFailovers && isValidFailoverUrl(url, adcClient, true) && !isDowngrade(url) &&
			Util::stricmp(url, hubUrl) != 0 &&
			std::none_of(accepted.begin(), accepted.end(), [&](const string& other) { return Util::stricmp(other, url) == 0; }))
		{
			accepted.push_back(url);
		}
	}
	hubFailoverUrls = accepted;

	if(!accepted.empty()) {
		bool none = false;
		FavoriteManager::getInstance()->readFavoriteHub(getHubUrl(), [&none](const FavoriteHubEntry& fav) { none = fav.getFailoverServers().empty(); });
		if(none) {
			FavoriteManager::getInstance()->setFailoverServers(getHubUrl(), accepted);
		}
	}
}

bool Client::setConnectionUrl(const string& hubURL, bool validateProtocol) {
	const bool adcClient = dynamic_cast<AdcHub*>(this) != nullptr;
	if(validateProtocol && !isValidFailoverUrl(hubURL, adcClient)) {
		return false;
	}

	string proto, file, query, fragment;
	string address_, port_;
	Util::decodeUrl(hubURL, proto, address_, port_, file, query, fragment);

	if(address_.empty() || port_.empty())
		return false;

	Lock l(stateCS);
	connectionUrl = hubURL;
	address = address_;
	port = port_;
	if(!query.empty()) {
		auto params = Util::decodeQuery(query);
		keyprint = params["kp"];
	} else {
		keyprint.clear();
	}

	secure = Util::stricmp(proto, adcClient ? "adcs" : "nmdcs") == 0;
	return true;
}

bool Client::advanceFailoverUrl() {
	// The user's addresses first, then those the hub named.
	while(failoverIndex < failoverUrls.size() + hubFailoverUrls.size()) {
		const auto i = failoverIndex++;
		const string url = i < failoverUrls.size() ? failoverUrls[i] : hubFailoverUrls[i - failoverUrls.size()];
		if(hasAttemptedHubUrl(url)) {
			continue;
		}
		if(setConnectionUrl(url)) {
			usingFailover = true;
			return true;
		}
	}
	return false;
}

void Client::markHubUrlAttempted(const string& connectionURL) {
	attemptedHubUrls.insert(Text::toLower(connectionURL));
}

bool Client::hasAttemptedHubUrl(const string& hubURL) const {
	return attemptedHubUrls.find(Text::toLower(hubURL)) != attemptedHubUrls.end();
}

void Client::info(Holder h) {
	if(isConnected()) {
		callAsync([this, h = std::move(h)] { infoImpl(); });
	}
}

void Client::callAsync(std::function<void ()> f) {
	withSocket([this, &f](BufferedSocket& connection) {
		// The function runs as a callback of this hub, like the lines of the hub do: closing the hub (shutdown) waits for it,
		// and it is not run once the hub has stopped listening to its socket, so it may use the hub.
		connection.callAsync([socket = &connection, this, f = std::move(f)] { socket->callListener(this, f); });
	});
}

void Client::send(const char* aMessage, size_t aLen, bool binary) {
	// (The connection can end at any moment, whatever the caller found out just before.)
	if(!isConnected()) {
		return;
	}

	// Plugins may change or keep back what is sent (a line that a plugin sends itself does not come this way
	// to its interceptors, see PluginSuppress).
	if(auto* plugins = PluginManager::getInstance(); plugins->wants(DCAPI2_EV_NET_HUB_OUT)) {
		const auto verdict = plugins->hubLine(*this, true, aMessage, aLen, binary);
		if(verdict.consumed())
			return;
		if(verdict.replaced()) {
			updateActivity();
			withSocket([&verdict](BufferedSocket& socket) { socket.write(verdict.data.data(), verdict.data.size()); });
			return;
		}
	}

	updateActivity();
	withSocket([aMessage, aLen](BufferedSocket& socket) { socket.write(aMessage, aLen); });
}

void Client::noteConnection() {
	ConnectionInfo now;
	now.ip = sock->getIp();
	now.localIp = sock->getLocalIp();
	now.localPort = sock->getLocalPort();
	now.v6 = sock->isV6Valid();
	now.secure = sock->isSecure();
	now.trusted = sock->isTrusted();
	now.cipherName = sock->getCipherName();
	now.tlsInfo = sock->getTlsInfo();
	now.keyprint = sock->getKeyprint();

	Lock l(stateCS);
	connection = std::move(now);
}

void Client::on(Connected) noexcept {
	updateActivity();
	noteConnection();

	fire(ClientListener::Connected(), this);
	state = STATE_PROTOCOL;

	// A hub whose certificate has expired but whose keyprint is the one saved for it is let through (the keyprint says
	// it is the certificate that was trusted); the user should know, and the hub's owner should hear of it.
	time_t expired = 0;
	if(secure && keyprint.compare(0, 7, "SHA256/") == 0 && sock->getExpiredCertificate(expired)) {
		const auto message = str(F_("This hub's certificate expired on %1%. Its keyprint matches the one saved for this hub, "
			"so the connection was allowed; please tell the hub's owner to renew the certificate.") % Util::formatTime("%Y-%m-%d", expired));
		LogManager::getInstance()->message(hubUrl + ": " + message, LogMessage::SEV_WARNING, _("Certificates"));
		fire(ClientListener::StatusMessage(), this, message, ClientListener::FLAG_NORMAL);
	}
}

void Client::on(Failed, const string& aLine) noexcept {
	keyprintMismatch = sock && sock->isKeyprintMismatch();
	state = STATE_DISCONNECTED;
	updateCounts(true);
	updateActivity();
	FavoriteManager::getInstance()->removeUserCommand(getHubUrl());
	{
		// (Somebody who is just connecting or closing the hub may be waiting for this to end.)
		std::unique_lock<CriticalSection> l(connectCS, std::try_to_lock);
		if(l && getAutoReconnect() && advanceFailoverUrl()) {
			connectImpl(false);
			return;
		}
	}
	fire(ClientListener::Failed(), this, aLine);
}

void Client::disconnect(bool graceLess) {
	withSocket([graceLess](BufferedSocket& socket) { socket.disconnect(graceLess); });
}

bool Client::isConnected() const {
	State s = state;
	return s != STATE_CONNECTING && s != STATE_DISCONNECTED;
}

bool Client::isSecure() const {
	Lock l(stateCS);
	return isConnected() && connection.secure;
}

bool Client::isTrusted() const {
	Lock l(stateCS);
	return isConnected() && connection.trusted;
}

string Client::getCipherName() const {
	Lock l(stateCS);
	return isConnected() ? connection.cipherName : Util::emptyString;
}

string Client::getTlsInfo() const {
	Lock l(stateCS);
	return isConnected() ? connection.tlsInfo : Util::emptyString;
}

ByteVector Client::getKeyprint() const {
	Lock l(stateCS);
	return isConnected() ? connection.keyprint : ByteVector();
}

void Client::updateCounts(bool aRemove) {
	// We always remove the count and then add the correct one if requested...
	if(countType != COUNT_UNCOUNTED) {
		--counts[countType];
		countType = COUNT_UNCOUNTED;
	}

	if(!aRemove && state == STATE_NORMAL) {
		if(getMyIdentity().isOp()) {
			countType = COUNT_OP;
		} else if(getMyIdentity().isRegistered()) {
			countType = COUNT_REGISTERED;
		} else {
			countType = COUNT_NORMAL;
		}
		++counts[countType];
	}
}

string Client::getCounts() {
	char buf[128];
	return string(buf, snprintf(buf, sizeof(buf), "%ld/%ld/%ld",
		counts[COUNT_NORMAL].load(), counts[COUNT_REGISTERED].load(), counts[COUNT_OP].load()));
}

void Client::updateUsers() {
	// this is a public call, can come from any thread. bring it to this hub's thread.
	callAsync([this] { auto users = getUsers(); updated(users); });
}

void Client::checkCrowd(size_t count) noexcept {
	// (Only once: until the connection ends, what came with it can add a few more.)
	if(count == MAX_USERS + 1) {
		setAutoReconnect(false);
		fire(ClientListener::StatusMessage(), this, str(F_("This hub lists more than %1% users. No real hub has as many, so the connection was closed; "
			"automatic reconnect has been disabled.") % MAX_USERS), ClientListener::FLAG_NORMAL);
		disconnect(false);
	}
}

void Client::updated(OnlineUser& user) {
	UserMatchManager::getInstance()->match(user);

	fire(ClientListener::UserUpdated(), this, user);
}

void Client::updated(OnlineUserList& users) {
	std::for_each(users.begin(), users.end(), [](OnlineUser* user) { UserMatchManager::getInstance()->match(*user); });

	fire(ClientListener::UsersUpdated(), this, users);
}

void Client::on(Line, const string& aLine) noexcept {
	updateActivity();
}

void Client::on(Second, uint64_t aTick) noexcept {
	if(state == STATE_DISCONNECTED && getAutoReconnect() && (aTick > (getLastActivity() + getReconnDelay() * 1000)) ) {
		// Try to reconnect... unless somebody is doing it at this moment.
		std::unique_lock<CriticalSection> l(connectCS, std::try_to_lock);
		if(l && state == STATE_DISCONNECTED) {
			connect();
		}
	}
}


} // namespace dcpp
