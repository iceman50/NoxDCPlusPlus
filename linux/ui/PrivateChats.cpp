/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "PrivateChats.h"

#include "Core.h"
#include "ChatConvert.h"
#include "Convert.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <set>

#include <QMetaObject>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/ConnectionType.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/hub/AdcHub.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/private_chat/PrivateChatManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/text/Text.h>

namespace nox {

using namespace dcpp;

/** The core's side: called from the core's threads (and with the manager's lock held), so it only hands values over
and answers from its own small state. */
class PrivateChats::Listener : public PrivateChatManagerListener {
public:
	explicit Listener(PrivateChats* owner) : owner(owner) { }

	/** The direct channel the user has been seen on, to close it with the window. */
	void closeChannel(const UserPtr& user) {
		string token;
		{
			std::lock_guard<std::mutex> lock(mutex);
			const auto i = tokens.find(user->getCID().toBase32());
			if(i == tokens.end()) {
				return;
			}
			token = i->second;
			tokens.erase(i);
		}
		PrivateChatManager::getInstance()->releasePMConn(user, token, true);
	}

	void setOpen(const string& cid, bool open) {
		std::lock_guard<std::mutex> lock(mutex);
		if(open) {
			windows.insert(cid);
		} else {
			windows.erase(cid);
		}
	}

	bool isOpen(const UserPtr& user) {
		std::lock_guard<std::mutex> lock(mutex);
		return windows.count(user->getCID().toBase32()) > 0;
	}

private:
	void on(PrivateMessage, const ChatMessage& message, const HintedUser& user, const string& token, bool fromBot) noexcept override {
		if(user.user) {
			std::lock_guard<std::mutex> lock(mutex);
			tokens[user.user->getCID().toBase32()] = token;
		}
		auto event = pmEvent(message, user.hint, true);
		event.fromBot = fromBot;
		if(event.cid.isEmpty()) {
			return;
		}
		QMetaObject::invokeMethod(owner, [owner = owner, event] {
			auto complete = event;
			PrivateChats::complete(complete);
			Q_EMIT owner->direct(complete);
		}, Qt::QueuedConnection);
	}

	void on(PMConnection, const HintedUser& user, const string& token) noexcept override {
		if(user.user) {
			std::lock_guard<std::mutex> lock(mutex);
			tokens[user.user->getCID().toBase32()] = token;
		}
	}

	PrivateChats* owner;
	std::mutex mutex;
	/** The users that have a window, by CID. */
	std::set<string> windows;
	/** The token of the direct channel of each user, as the manager announced it. */
	std::map<string, string> tokens;
};

PrivateChats::PrivateChats(QObject* parent) : QObject(parent), listener(std::make_unique<Listener>(this)) {
	auto* manager = PrivateChatManager::getInstance();
	manager->setAcceptConnectionF([listener = listener.get()](const UserPtr& user) { return listener->isOpen(user); });
	manager->addListener(listener.get());
}

PrivateChats::~PrivateChats() {
	// Both wait for a call of the core that is under way, so that none reaches this object afterwards.
	auto* manager = PrivateChatManager::getInstance();
	manager->removeListener(listener.get());
	manager->setAcceptConnectionF(nullptr);
}

void PrivateChats::setOpen(const QString& cid, bool open) {
	listener->setOpen(ss(cid), open);
	if(!open) {
		if(const auto user = ClientManager::getInstance()->findUser(CID(ss(cid)))) {
			listener->closeChannel(user);
		}
	}
}

void PrivateChats::complete(PmEvent& event) {
	auto* cm = ClientManager::getInstance();
	const CID cid(ss(event.cid));
	const auto hub = ss(event.hub);
	if(event.nick.isEmpty()) {
		if(const auto user = cm->findUser(cid)) {
			event.nick = qs(cm->getNick(HintedUser(user, hub)));
		}
		if(event.nick.isEmpty()) {
			event.nick = event.cid.left(8);
		}
	}
	auto lock = cm->lock();
	if(const auto online = cm->findOnlineUserHint(cid, hub)) {
		event.fromHub = online->getIdentity().isHub();
		event.fromBot = online->getIdentity().isBot();
	}
}

PrivateChats::Where PrivateChats::whereTo(const PmEvent& event, bool windowOpen) {
	if(event.fromHub) {
		if(SETTING(IGNORE_HUB_PMS)) {
			return Where::Ignore;
		}
		return SETTING(POPUP_HUB_PMS) || windowOpen ? Where::Window : Where::HubChat;
	}
	if(event.fromBot) {
		if(SETTING(IGNORE_BOT_PMS)) {
			return Where::Ignore;
		}
		return SETTING(POPUP_BOT_PMS) || windowOpen ? Where::Window : Where::HubChat;
	}
	return SETTING(POPUP_PMS) || windowOpen || event.line.mine ? Where::Window : Where::HubChat;
}

int PrivateChats::maxWindows() {
	return SETTING(MAX_PM_WINDOWS);
}

PeerInfo PrivateChats::peer(const QString& cidText, const QString& hubText) {
	PeerInfo info;
	auto* cm = ClientManager::getInstance();
	const CID cid(ss(cidText));
	const auto user = cm->findUser(cid);
	if(!user) {
		return info;
	}
	const auto hub = ss(hubText);
	info.nick = qs(cm->getNick(HintedUser(user, hub)));

	const auto urls = cm->getHubUrls(cid);
	info.online = !urls.empty();
	for(const auto& name: cm->getHubNames(cid)) {
		info.hubNames << qs(name);
	}
	info.hub = hubText;
	if(!urls.empty() && std::none_of(urls.begin(), urls.end(), [&](const string& url) { return hubHintsEqual(url, hub); })) {
		info.hub = qs(urls.front());
	}
	if(!info.hub.isEmpty()) {
		info.direct = PrivateChatManager::getInstance()->outboxDirectMessage(HintedUser(user, ss(info.hub)), string(), false, true);
	}
	return info;
}

bool PrivateChats::send(const QString& cidText, const QString& hubText, const QString& text, bool thirdPerson, QString& reason) {
	auto* cm = ClientManager::getInstance();
	const auto user = cm->findUser(CID(ss(cidText)));
	if(!user) {
		reason = tr("The user is not known.");
		return false;
	}
	const auto message = ss(text);

	// The hub the chat is with first, then the others the user is in.
	StringList hubs;
	if(!hubText.isEmpty()) {
		hubs.push_back(ss(hubText));
	}
	for(const auto& url: cm->getHubUrls(user->getCID())) {
		if(std::none_of(hubs.begin(), hubs.end(), [&](const string& known) { return hubHintsEqual(known, url); })) {
			hubs.push_back(url);
		}
	}

	auto* manager = PrivateChatManager::getInstance();
	for(const auto& hub: hubs) {
		if(manager->outboxDirectMessage(HintedUser(user, hub), message, thirdPerson, false)) {
			return true;
		}
	}
	for(const auto& hub: hubs) {
		if(cm->privateMessage(HintedUser(user, hub), message, thirdPerson, true, false)) {
			return true;
		}
	}
	reason = hubs.empty() ? tr("The user is not in any of your hubs.") : tr("The message could not be sent: the user has left the hub, or the hub is not connected.");
	return false;
}

bool PrivateChats::openDirect(const QString& cidText, const QString& hubText, QString& reason) {
	if(!SETTING(ENABLE_CCPM)) {
		reason = tr("Direct encrypted channels are switched off in the settings.");
		return false;
	}
	auto* cm = ClientManager::getInstance();
	const auto user = cm->findUser(CID(ss(cidText)));
	if(!user) {
		reason = tr("The user is not known.");
		return false;
	}

	auto hub = ss(hubText);
	{
		auto lock = cm->lock();
		auto* online = hub.empty() ? cm->findOnlineUser(HintedUser(user, hub)) : cm->findOnlineUserHint(HintedUser(user, hub));
		if(!online) {
			// Another hub the user is in will do.
			for(const auto& url: cm->getHubUrls(user->getCID())) {
				if((online = cm->findOnlineUserHint(HintedUser(user, url)))) {
					hub = url;
					break;
				}
			}
		}
		if(!online) {
			reason = tr("The user is offline.");
			return false;
		}
		QString why;
		if(online->getUser()->isNMDC()) {
			if(!NmdcHub::useChannels()) {
				why = tr("On NMDC hubs this needs TLS with NMDC users, see the security settings.");
			} else if(!online->getClient().supportsDirectChat()) {
				why = tr("This hub does not support direct channels.");
			} else if(!online->getUser()->isSet(User::TLS)) {
				why = tr("The user does not support encrypted connections.");
			} else if(NmdcHub::isUnreachable(*online->getUser())) {
				why = tr("The two of you cannot reach each other, as both are passive.");
			}
		} else if(!online->getUser()->isSet(User::TLS)) {
			why = tr("The user does not support encrypted connections.");
		} else if(!online->getIdentity().supports(AdcHub::CCPM_FEATURE)) {
			why = tr("The user does not support direct channels (CCPM).");
		}
		if(!why.isEmpty()) {
			reason = why;
			return false;
		}
	}
	cm->connect(HintedUser(user, hub), ConnectionManager::getInstance()->makeToken(), CONNECTION_TYPE_PM);
	return true;
}

QString PrivateChats::logPath(const QString& cid, const QString& nick, const QString& hub) {
	auto* cm = ClientManager::getInstance();
	const auto user = cm->findUser(CID(ss(cid)));
	ParamMap params;
	params["hubNI"] = [&] { return user ? cm->getHubName(HintedUser(user, ss(hub))) : string(); };
	params["hubURL"] = [&] { return ss(hub); };
	params["userCID"] = [&] { return ss(cid); };
	params["userNI"] = [&] { return ss(nick); };
	params["myCID"] = [&] { return cm->getMe()->getCID().toBase32(); };
	return qs(Util::validateFileName(LogManager::getInstance()->getPath(LogManager::PM, params)));
}

void PrivateChats::log(const PmEvent& event) {
	if(!SETTING(LOG_PRIVATE_CHAT) || (event.direct && SETTING(DONT_LOG_CCPM))) {
		return;
	}
	auto* cm = ClientManager::getInstance();
	const auto user = cm->findUser(CID(ss(event.cid)));
	if(!user) {
		return;
	}
	const HintedUser hinted(user, ss(event.hub));
	const auto& line = event.line;
	// As in the chat of a window; the log adds the date and time itself.
	const auto text = ss(line.kind == ChatLine::ThirdPerson
		? QStringLiteral("* ") + line.nick + QLatin1Char(' ') + line.text
		: QStringLiteral("<") + line.nick + QStringLiteral("> ") + line.text);

	ParamMap params;
	params["message"] = [&text] { return Text::toDOS(text); };
	params["hubNI"] = [&] { return cm->getHubName(hinted); };
	params["hubURL"] = [&] { return hinted.hint; };
	params["userCID"] = [&] { return user->getCID().toBase32(); };
	params["userNI"] = [&] { return cm->getNick(hinted); };
	params["myCID"] = [&] { return cm->getMe()->getCID().toBase32(); };
	LOG(LogManager::PM, params);
}

} // namespace nox
