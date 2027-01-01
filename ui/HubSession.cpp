/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "HubSession.h"

#include "Core.h"
#include "ChatConvert.h"
#include "Convert.h"
#include "PrivateChats.h"
#include "WorkQueue.h"

#include <ctime>

#include <QMetaObject>

#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/core/geo/GeoManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/AdcHub.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientListener.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/hub/user_command/UserCommand.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/message/RichText.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/text/Text.h>

namespace nox {

using namespace dcpp;

namespace {

/** A color of the core (0x00BBGGRR) as 0xRRGGBB; -1 stays -1. */
int rgbOf(int colorRef) {
	return colorRef < 0 ? -1 : ((colorRef & 0xff) << 16) | (colorRef & 0xff00) | ((colorRef >> 16) & 0xff);
}

/** The most that is shown of a name and of a description that a hub or a user gives. Lists measure the text each time they draw it,
and nothing in the protocols says how long it may be. */
constexpr qsizetype MaxName = 256, MaxDescription = 1024;

QString shortened(const string& text, qsizetype most) {
	const auto whole = qs(text);
	return whole.size() <= most ? whole : whole.left(most) + QChar(0x2026);
}

UserRow rowOf(const OnlineUser& user) {
	const Identity& id = user.getIdentity();
	UserRow row;
	row.sid = id.getSID();
	row.nick = shortened(id.getNick(), MaxName);
	row.description = shortened(id.getDescription(), MaxDescription);
	row.tag = shortened(id.getTag(), MaxDescription);
	row.connection = shortened(id.getConnection(), MaxName);
	row.email = shortened(id.getEmail(), MaxName);
	// Where we connect to: the IPv6 address only when we take IPv6 connections (as the Windows window does).
	const auto ip = CONNSTATE(INCOMING_CONNECTIONS6) ? id.getIp() : id.getIp4();
	row.ip = qs(ip);
	const auto location = GeoManager::getInstance()->lookup(ip);
	row.countryCode = qs(location.code).toUpper();
	row.country = qs(location.format(SETTING(COUNTRY_FORMAT)));
	if(row.country.isEmpty()) {
		row.country = qs(id.getCountry());
	}
	if(user.getUser()) {
		row.cid = qs(user.getUser()->getCID().toBase32());
	}
	row.shared = std::max<int64_t>(id.getBytesShared(), 0);
	row.op = id.isOp();
	row.bot = id.isBot() || id.isHub();
	row.away = id.isAway();
	row.self = id.isSelf();
	row.hidden = id.isHidden();
	if(user.getUser()) {
		row.favorite = FavoriteManager::getInstance()->isFavoriteUser(user.getUser());
	}
	// Users we cannot connect to: we are passive, so they must be active (or able to traverse a NAT).
	row.noConnect = CONNSETTING(INCOMING_CONNECTIONS) == SettingsManager::INCOMING_PASSIVE && !id.isBot() &&
		!id.isTcpActive() && !id.supports(AdcHub::NAT0_FEATURE);
	const auto freeSlots = id.get("FS");
	row.noSlot = !freeSlots.empty() && Util::toUInt(freeSlots) == 0;
	const auto style = UserMatchManager::getInstance()->resolveStyle(id.getStyle());
	row.textColor = rgbOf(style.textColor);
	row.bgColor = rgbOf(style.bgColor);
	row.font = qs(style.font);
	return row;
}

} // namespace

/** The core's side. Its calls come from the core's threads and only hand values over. */
class HubSession::Listener : public ClientListener {
public:
	explicit Listener(HubSession* owner) : owner(owner) { }

	void on(Connecting, Client* c) noexcept override {
		// The address that is tried: the hub's own, or the one it gave for when it cannot be reached.
		const auto text = tr("Connecting to %1...").arg(bracketed(c->getConnectionUrl()));
		own(ChatLine::Status, text);
		state(Connecting_, text);
	}

	void on(Connected, Client* c) noexcept override {
		const auto text = tr("Connected");
		own(ChatLine::Status, text);
		if(c->isUsingFailover()) {
			own(ChatLine::Status, tr("Connected to failover hub address %1").arg(bracketed(c->getConnectionUrl())));
		}
		state(Connected_, text);
		info(c);
	}

	void on(UserUpdated, Client*, const OnlineUser& user) noexcept override {
		UserOp op;
		op.kind = UserOp::Upsert;
		op.row = rowOf(user);
		op.announce = true;
		push({ op });
	}

	void on(UsersUpdated, Client*, const OnlineUserList& list) noexcept override {
		QVector<UserOp> ops;
		ops.reserve(static_cast<qsizetype>(list.size()));
		for(const auto user: list) {
			UserOp op;
			op.kind = UserOp::Upsert;
			op.row = rowOf(*user);
			ops.push_back(std::move(op));
		}
		push(std::move(ops));
	}

	void on(UserRemoved, Client*, const OnlineUser& user) noexcept override {
		UserOp op;
		op.kind = UserOp::Remove;
		op.row.sid = user.getIdentity().getSID();
		if(user.getUser()) {
			op.row.cid = qs(user.getUser()->getCID().toBase32());
		}
		op.announce = true;
		push({ op });
	}

	void on(Redirect, Client* c, const string& target) noexcept override {
		if(ClientManager::getInstance()->isConnected(target)) {
			line(ChatLine::Error, tr("Redirect request received to a hub that's already connected"));
			return;
		}
		// A hub on an encrypted address is not followed to an unencrypted one without asking.
		string clean = target;
		Util::sanitizeUrl(clean);
		const bool downgrade = c->isDowngrade(clean);
		const auto text = qs(target);
		owner->queue->addLine(string(), target.size(), [owner = owner, text, downgrade] { Q_EMIT owner->redirectRequested(text, downgrade); });
	}

	void on(Failed, Client*, const string& reason) noexcept override {
		UserOp clear;
		clear.kind = UserOp::Clear;
		push({ clear });
		const auto text = qs(reason);
		own(ChatLine::Error, text);
		state(Disconnected_, text);
	}

	void on(GetPassword, Client*) noexcept override {
		owner->queue->addLast("password", [owner = owner] { Q_EMIT owner->passwordNeeded(); });
	}

	void on(HubUpdated, Client* c) noexcept override {
		info(c);
	}

	void on(Message, Client* c, const ChatMessage& message) noexcept override {
		if(message.to && message.replyTo) {
			// A private message that came through the hub (or one the user wrote, which the hub sends back).
			auto event = pmEvent(message, c->getHubUrl(), false);
			if(!event.cid.isEmpty()) {
				owner->queue->addLine(string(), lengthOf(event.line), [owner = owner, event] { owner->deliverPrivate(event); });
			}
			return;
		}
		show(chatLine(message, message.from && message.from == c->getMyIdentity().getUser()));
	}

	void on(StatusMessage, Client*, const string& text, int flags) noexcept override {
		line(ChatLine::Status, qs(text), (flags & ClientListener::FLAG_IS_SPAM) != 0, (flags & ClientListener::FLAG_IS_PROTOCOL_SPOOF) != 0);
	}

	void on(HubFull, Client*) noexcept override {
		line(ChatLine::Error, tr("The hub is full."));
	}

	void on(NickTaken, Client*) noexcept override {
		line(ChatLine::Error, tr("Your nick was already taken, please change to something else!"));
	}

	void on(SearchFlood, Client*, const string& text) noexcept override {
		line(ChatLine::Status, tr("Search spam detected from %1").arg(qs(text)), true);
	}

	void on(ClientLine, Client*, const string& text, int type) noexcept override {
		// A line a plugin puts into the window of the hub. The older Windows program draws the three kinds differently (as chat, as
		// a system message, as a status line in the style of spam notices); this window has one style for what the program
		// says, so all three are status lines, and the one in the style of spam notices is left out when the user filters those.
		line(ChatLine::Status, qs(text), type == ClientListener::LINE_STATUS);
	}

private:
	// The names of the states, apart from the ClientListener events of the same name.
	static constexpr State Connecting_ = HubSession::Connecting;
	static constexpr State Connected_ = HubSession::Connected;
	static constexpr State Disconnected_ = HubSession::Disconnected;

	static QString tr(const char* text) { return HubSession::tr(text); }

	void state(State s, const QString& text) {
		owner->queue->add([owner = owner, s, text] {
			owner->current = s;
			Q_EMIT owner->stateChanged(s, text);
		});
	}

	void info(Client* c) {
		const auto name = shortened(c->getHubName(), MaxName);
		const auto description = shortened(c->getHubDescription(), MaxDescription);
		owner->queue->addLast("info", [owner = owner, name, description] {
			owner->name = name;
			owner->description = description;
			Q_EMIT owner->infoChanged(name, description);
		});
	}

	static QString bracketed(const string& url) { return qs(Util::addBrackets(url)); }

	static ChatLine made(ChatLine::Kind kind, const QString& text) {
		ChatLine l;
		l.kind = kind;
		l.text = text;
		l.time = static_cast<qint64>(time(nullptr));
		return l;
	}

	static size_t lengthOf(const ChatLine& l) { return static_cast<size_t>(l.nick.size() + l.text.size() + l.markup.size()); }

	/** What the program says of the connection. */
	void own(ChatLine::Kind kind, const QString& text) {
		owner->queue->add([owner = owner, l = made(kind, text)] { Q_EMIT owner->chat(l); });
	}

	/** What comes from the hub and its users, or because of them, and can be more than there is time to show. */
	void show(const ChatLine& l) {
		owner->queue->addLine(string(), lengthOf(l), [owner = owner, l] { Q_EMIT owner->chat(l); });
	}

	void line(ChatLine::Kind kind, const QString& text, bool spam = false, bool inert = false) {
		auto l = made(kind, text);
		l.spam = spam;
		l.inert = inert;
		show(l);
	}

	void push(QVector<UserOp> ops) {
		bool start = false;
		{
			std::lock_guard<std::mutex> lock(owner->pendingMutex);
			owner->pending += ops;
			start = !owner->deliveryQueued;
			owner->deliveryQueued = true;
		}
		if(start) {
			owner->queue->add([owner = owner] { owner->deliverUsers(); });
		}
	}

	HubSession* owner;
};

HubSession::HubSession(const QString& url, QObject* parent) : QObject(parent), address(url), queue(new WorkQueue(this)) {
	connect(queue, &WorkQueue::linesLeftOut, this, [this](const QString&, quint64 count) {
		ChatLine line;
		line.kind = ChatLine::Error;
		line.text = tr("%1 lines are left out here: they came faster than they can be shown").arg(count);
		line.time = static_cast<qint64>(time(nullptr));
		Q_EMIT chat(line);
	});
	listener = std::make_unique<Listener>(this);
	client = ClientManager::getInstance()->getClient(ss(url));
	client->addListener(listener.get());
	client->connect();
}

HubSession::~HubSession() {
	// Waits for a call of the core that is under way, so that none reaches this object afterwards.
	client->removeListener(listener.get());
	client->disconnect(false);
	ClientManager::getInstance()->putClient(client);
}

QString HubSession::myNick() const {
	return qs(client->getMyNick());
}

QString HubSession::encryption() const {
	return client->isSecure() ? qs(client->getTlsInfo()) : QString();
}

bool HubSession::isTrusted() const {
	return client->isTrusted();
}

bool HubSession::say(const QString& text, bool thirdPerson) {
	if(!client->isConnected()) {
		return false;
	}
	return client->hubMessage(ss(text), thirdPerson);
}

QString HubSession::clientUrl() const {
	return qs(client->getHubUrl());
}

bool HubSession::supportsRichText() const {
	return client->isConnected() && client->supportsRichText();
}

namespace {

/** Whether emoji get through a hub. Those of ADC are UTF-8; the conversion of the others is tried, as the character set may be that of
 * the system, or GB18030, which has them too. */
bool takesEmoji(const Client& client) {
	if(Util::isAdcUrl(client.getHubUrl()) || Util::isAdcsUrl(client.getHubUrl())) {
		return true;
	}
	const auto charset = client.getEncoding();
	const string emoji("\U0001F600");
	return Text::toUtf8(Text::fromUtf8(emoji, charset), charset) == emoji;
}

QString noteFor(bool taken) {
	return taken ? QString()
		: HubSession::tr("The character set of this hub has no emoji, so the others will not see them. Where the others use UTF-8, choose it in the properties of the favorite hub.");
}

} // namespace

QString HubSession::emojiNote() const {
	return noteFor(takesEmoji(*client));
}

QString HubSession::emojiNote(const QString& hubUrl) {
	auto* manager = ClientManager::getInstance();
	const auto address = ss(hubUrl);
	const auto lock = manager->lock();
	const auto& clients = manager->getClients();
	return noteFor(std::all_of(clients.begin(), clients.end(), [&address](const Client* each) { return each->getHubUrl() != address || takesEmoji(*each); }));
}

HubSession::RichResult HubSession::sayRich(const QString& text) {
	if(!SETTING(ENABLE_RICH_TEXT) || !supportsRichText()) {
		return RichResult::Unsupported;
	}
	auto message = ss(text);
	if(!dcpp::RichText::prepareOutgoingMessage(message, true, client->getHubUrl())) {
		return RichResult::Invalid;
	}
	return client->hubMessage(message, false, true) ? RichResult::Sent : RichResult::Failed;
}

void HubSession::refreshUsers() {
	QVector<UserOp> ops;
	for(const auto* user: client->getOnlineUsers()) {
		UserOp op;
		op.kind = UserOp::Upsert;
		op.row = rowOf(*user);
		ops.push_back(std::move(op));
	}
	if(!ops.isEmpty()) {
		Q_EMIT usersChanged(ops);
	}
}

void HubSession::reconnect() {
	client->reconnect();
}

void HubSession::sendPassword(const QString& password) {
	// Kept for the session (a reconnect sends it again), as the Windows window's /password and login box do.
	client->setPassword(ss(password));
	client->password(ss(password));
}

void HubSession::login(const QString& nick, const QString& password) {
	client->set(HubSettings::Nick, ss(nick));
	sendPassword(password);
}

int HubSession::rank() const {
	const auto& me = client->getMyIdentity();
	return !client->isConnected() ? 0 : me.isOp() ? 2 : me.isRegistered() ? 1 : 0;
}

void HubSession::sendCommand(const UserCommand& command, const QHash<QString, QString>& lineParams) {
	ParamMap params;
	for(auto i = lineParams.begin(); i != lineParams.end(); ++i) {
		params[ss(i.key())] = ss(i.value());
	}
	client->getMyIdentity().getParams(params, "my", true);
	client->getHubIdentity().getParams(params, "hub", false);
	client->sendUserCmd(command, params);
}

void HubSession::disconnectNow() {
	client->disconnect(true);
}

bool HubSession::redirect(const QString& target, QString& reason) {
	string url = ss(target);
	Util::sanitizeUrl(url);
	if(url.empty()) {
		reason = tr("Redirect request to an empty hub address");
		return false;
	}
	if(ClientManager::getInstance()->isConnected(url)) {
		reason = tr("Redirect request received to a hub that's already connected");
		return false;
	}
	// What the old hub reported comes first.
	deliverUsers();
	// The client is dead, long live the client! Nothing is signaled between the two: the windows ask the client
	// (the join/part settings, the address) when they are told of the users.
	client->removeListener(listener.get());
	ClientManager::getInstance()->putClient(client);
	address = qs(url);
	client = ClientManager::getInstance()->getClient(url);
	client->addListener(listener.get());
	{
		// The list is emptied for the new hub.
		UserOp clear;
		clear.kind = UserOp::Clear;
		Q_EMIT usersChanged({ clear });
	}
	client->connect();
	return true;
}

bool HubSession::showJoins() const {
	return static_cast<bool>(client->get(HubSettings::ShowJoins));
}

bool HubSession::favShowJoins() const {
	return static_cast<bool>(client->get(HubSettings::FavShowJoins));
}

void HubSession::setShowJoins(bool on) {
	client->set(HubSettings::ShowJoins, on);
}

void HubSession::setFavShowJoins(bool on) {
	client->set(HubSettings::FavShowJoins, on);
}

QStringList HubSession::info(int users) const {
	QStringList lines;
	lines << tr("Hub address: %1").arg(address);
	lines << tr("Hub IP & port: %1").arg(qs(client->getIpPort()));
	lines << tr("Online users: %1").arg(users);
	lines << tr("Shared: %1").arg(qs(Util::formatBytes(client->getAvailable())));
	lines << tr("Nick: %1").arg(qs(client->get(HubSettings::Nick)));
	lines << tr("Description: %1").arg(qs(client->get(HubSettings::Description)));
	lines << tr("Email: %1").arg(qs(client->get(HubSettings::Email)));
	lines << tr("External / WAN IP: %1").arg(qs(client->get(HubSettings::UserIp)));
	return lines;
}

QString HubSession::addressWithKeyprint() const {
	if(client->isSecure() && Util::isAdcsUrl(client->getHubUrl()) && client->getHubUrl().find("?kp=") == string::npos) {
		return address + QStringLiteral("/?kp=") + qs(CryptoManager::getInstance()->keyprintToString(client->getKeyprint()));
	}
	return QString();
}

bool HubSession::isAdc() const {
	return Util::isAdcUrl(client->getHubUrl()) || Util::isAdcsUrl(client->getHubUrl());
}

bool HubSession::pluginCommand(const QString& line) {
	return PluginManager::getInstance()->onChatCommand(client, ss(line));
}

QString HubSession::password() const {
	return qs(client->getPassword());
}

void HubSession::setPassword(const QString& password) {
	client->setPassword(ss(password));
}

void HubSession::setAutoReconnect(bool on) {
	client->setAutoReconnect(on);
}

QString HubSession::logPath(bool status) const {
	ParamMap params;
	params["hubNI"] = [this] { return client->getHubName(); };
	params["hubURL"] = [this] { return client->getHubUrl(); };
	params["myNI"] = [this] { return client->getMyNick(); };
	return qs(Util::validateFileName(LogManager::getInstance()->getPath(status ? LogManager::STATUS : LogManager::CHAT, params)));
}

bool HubSession::logsMainChat() const {
	return static_cast<bool>(client->get(HubSettings::LogMainChat));
}

void HubSession::setLogMainChat(bool on) {
	client->set(HubSettings::LogMainChat, on);
}

void HubSession::log(bool status, const QString& text) const {
	const auto message = ss(text);
	ParamMap params;
	params["message"] = [&message, status] { return status ? message : Text::toDOS(message); };
	client->getHubIdentity().getParams(params, "hub", false);
	params["hubURL"] = [this] { return client->getHubUrl(); };
	client->getMyIdentity().getParams(params, "my", true);
	LogManager::getInstance()->log(status ? LogManager::STATUS : LogManager::CHAT, params);
}

void HubSession::deliverPrivate(PmEvent event) {
	PrivateChats::complete(event);
	Q_EMIT privateMessage(event);
}

void HubSession::deliverUsers() {
	QVector<UserOp> ops;
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		ops.swap(pending);
		deliveryQueued = false;
	}
	if(ops.isEmpty()) {
		return;
	}
	Q_EMIT usersChanged(ops);
}

} // namespace nox
