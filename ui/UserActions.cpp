/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "UserActions.h"

#include "Core.h"
#include "Convert.h"

#include <QCoreApplication>

#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/user/User.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {
namespace useractions {

using namespace dcpp;

namespace {
std::function<void ()> ownListOpener;

void logFailure(const std::string& text) {
	LogManager::getInstance()->message(text, LogMessage::SEV_ERROR, ss(QCoreApplication::translate("nox::useractions", "File lists")));
}
} // namespace

UserState state(const QString& cidText, const QString& hubText) {
	UserState result;
	auto* cm = ClientManager::getInstance();
	const CID cid(ss(cidText));
	const auto user = cm->findUser(cid);
	if(!user) {
		return result;
	}
	result.nmdc = user->isNMDC();
	result.favorite = FavoriteManager::getInstance()->isFavoriteUser(user);

	auto lock = cm->lock();
	if(const auto online = cm->findOnlineUserHint(cid, ss(hubText))) {
		result.online = true;
		result.ignored = online->getIdentity().noChat();
	}
	return result;
}

QString nicks(const QString& cid) {
	return qs(Text::toDisplayName(Util::toString(ClientManager::getInstance()->getNicks(CID(ss(cid))))));
}

QString hubNames(const QString& cid) {
	const auto names = ClientManager::getInstance()->getHubNames(CID(ss(cid)));
	return names.empty() ? QCoreApplication::translate("nox::useractions", "Offline") : qs(Text::toDisplayName(Util::toString(names)));
}

void setFavorite(const QString& cid, bool favorite) {
	const auto user = ClientManager::getInstance()->findUser(CID(ss(cid)));
	if(!user) {
		return;
	}
	if(favorite) {
		FavoriteManager::getInstance()->addFavoriteUser(user);
	} else {
		FavoriteManager::getInstance()->removeFavoriteUser(user);
	}
	// The user lists show favorites first and in their own style: hand them the user again to say so.
	ClientManager::getInstance()->updateUsers();
}

void setIgnored(const QString& cid, const QString& hub, bool ignored) {
	const auto user = ClientManager::getInstance()->findUser(CID(ss(cid)));
	if(user) {
		UserMatchManager::getInstance()->ignoreChat(HintedUser(user, ss(hub)), ignored);
	}
}

void grantSlot(const QString& cid, const QString& hub) {
	const auto user = ClientManager::getInstance()->findUser(CID(ss(cid)));
	if(user) {
		UploadManager::getInstance()->reserveSlot(HintedUser(user, ss(hub)));
	}
}

void getList(const QString& cid, const QString& hub, bool browse) {
	const auto user = ClientManager::getInstance()->findUser(CID(ss(cid)));
	if(!user || (browse && !user->getCID())) {
		return;
	}
	try {
		QueueManager::getInstance()->addList(HintedUser(user, ss(hub)), QueueItem::FLAG_CLIENT_VIEW | (browse ? QueueItem::FLAG_PARTIAL_LIST : 0));
	} catch(const QueueSelfException&) {
		if(ownListOpener) {
			ownListOpener();
		}
	} catch(const Exception& e) {
		logFailure(e.getError());
	}
}

void matchQueue(const QString& cid, const QString& hub) {
	const auto user = ClientManager::getInstance()->findUser(CID(ss(cid)));
	if(!user) {
		return;
	}
	try {
		QueueManager::getInstance()->addList(HintedUser(user, ss(hub)), QueueItem::FLAG_MATCH_QUEUE);
	} catch(const Exception& e) {
		LogManager::getInstance()->message(e.getError(), LogMessage::SEV_ERROR, ss(QCoreApplication::translate("nox::useractions", "Queue")));
	}
}

void removeFromQueue(const QString& cid) {
	const auto user = ClientManager::getInstance()->findUser(CID(ss(cid)));
	if(user) {
		QueueManager::getInstance()->removeSource(user, QueueItem::Source::FLAG_REMOVED);
	}
}

void setOwnListOpener(std::function<void ()> opener) {
	ownListOpener = std::move(opener);
}

} // namespace useractions
} // namespace nox
