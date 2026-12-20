/*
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

// What the main window does for the web server (win32/MainWindow.cpp, where it is set up at startup): the hubs and private
// chats that the web API opens get tabs, as if the user had opened them; what the API changes in the settings is applied;
// "Shut down" closes the window.

#include "Core.h"
#include "MainWindow.h"

#include "Convert.h"
#include "HubWidget.h"
#include "PmWidget.h"

#include <QMetaObject>
#include <QPointer>
#include <QTabWidget>

#include <dcpp/connection/socket/Socket.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/classes/Exception.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/events/LogMessage.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>
#include <dcpp/web/WebServerManager.h>
#include <dcpp/web/modules/CoreSettings.h>
#include <dcpp/web/modules/SettingApi.h>

namespace nox {

using dcpp::HintedUser;
using dcpp::UserPtr;

namespace {

/** The user of a private chat, with the hub it is in. */
HintedUser hintedUser(const QString& cid, const QString& hub) {
	const auto user = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(cid)));
	return HintedUser(user, ss(hub));
}

}

bool MainWindow::openHubInBackground(const QString& address) {
	auto url = ss(address.trimmed());
	dcpp::Util::sanitizeUrl(url);
	if(url.empty()) {
		return false;
	}

	// openHub shows the tab it opens or finds; the tab that was in front goes back in front.
	const QPointer<QWidget> before(tabs->currentWidget());
	auto* hub = openHub(qs(url));
	if(!hub) {
		return false;
	}
	if(before && before != hub) {
		tabs->setCurrentWidget(before);
	}
	markTab(hub, dcpp::SettingsManager::BOLD_HUB);
	return true;
}

PmWidget* MainWindow::openPrivateInBackground(const QString& cid, const QString& hub) {
	const bool existing = privateTab(cid) != nullptr;
	const auto user = hintedUser(cid, hub);
	if(!user.user) {
		return nullptr;
	}
	auto* chat = openPrivate(cid, hub, qs(dcpp::ClientManager::getInstance()->getNick(user)));
	if(chat && !existing) {
		markTab(chat, dcpp::SettingsManager::BOLD_PM);
	}
	return chat;
}

void MainWindow::attachWebServer() {
	auto* web = dcpp::web::WebServerManager::getInstance();
	if(!web) {
		return;
	}

	// "Shut down" from the web API closes the window as the Exit menu does, so the exit confirmation applies.
	web->setShutdownF([this] { QMetaObject::invokeMethod(this, [this] { close(); }, Qt::QueuedConnection); });
	// Hubs and the like belong to the windows, which use them on this thread; the web API changes them here too.
	web->setCoreExecutor([this](std::function<void ()> f) {
		QMetaObject::invokeMethod(this, [f = std::move(f)] { f(); }, Qt::QueuedConnection);
	});

	// Hubs and private chats the web API opens get tabs, as if they had been opened here, and the web API's chats follow
	// the private chat tabs.
	dcpp::web::WebServerManager::WindowHandlers windows;
	windows.openHub = [this](const std::string& url) { return openHubInBackground(qs(url)); };
	windows.closeHub = [this](dcpp::Client* client) {
		for(auto* hub: hubs()) {
			if(hub->session()->coreClient() == client) {
				closeTab(tabs->indexOf(hub), false);
				return true;
			}
		}
		return false;
	};
	windows.redirectHub = [this](dcpp::Client* client, const std::string& url) {
		for(auto* hub: hubs()) {
			if(hub->session()->coreClient() == client) {
				hub->redirect(qs(url));
				return true;
			}
		}
		return false;
	};
	windows.openPrivateChat = [this](const HintedUser& user) {
		if(user.user) {
			openPrivateInBackground(qs(user.user->getCID().toBase32()), qs(user.hint));
		}
	};
	windows.closePrivateChat = [this](const UserPtr& user) {
		if(user) {
			if(auto* chat = privateTab(qs(user->getCID().toBase32()))) {
				closeTab(tabs->indexOf(chat), false);
			}
		}
	};
	windows.sendPrivateMessage = [this](const HintedUser& user, const std::string& text, bool thirdPerson) {
		if(!user.user) {
			return false;
		}
		auto* chat = privateTab(qs(user.user->getCID().toBase32()));
		return chat && chat->sendFromWeb(qs(text), thirdPerson);
	};
	windows.privateChats = [this] {
		std::vector<HintedUser> open;
		for(auto* chat: privateChats()) {
			const auto user = hintedUser(chat->cid(), chat->hub());
			if(user.user) {
				open.push_back(user);
			}
		}
		return open;
	};
	web->setWindowHandlers(std::move(windows));

	// The settings the web API changes are applied as the settings window applies them.
	dcpp::web::SettingApi::setCoreSettingsChanged([](unsigned effects) {
		namespace CoreSettings = dcpp::web::CoreSettings;
		if(effects & CoreSettings::EFFECT_CONNECTIVITY) {
			try {
				dcpp::ConnectivityManager::getInstance()->setup(true, true);
			} catch(const dcpp::Exception& e) {
				dcpp::LogManager::getInstance()->message(e.getError(), dcpp::LogMessage::SEV_ERROR, "Application");
			}
		}
		if(effects & CoreSettings::EFFECT_PROXY) {
			dcpp::Socket::socksUpdated();
		}
		if(effects & CoreSettings::EFFECT_SHARE) {
			dcpp::ShareManager::getInstance()->setDirty();
			dcpp::ShareManager::getInstance()->refresh(true);
		}
		dcpp::ClientManager::getInstance()->infoUpdated();
	});
}

void MainWindow::detachWebServer() {
	// Without handlers and an executor the web API runs on its own again, with no windows.
	dcpp::web::SettingApi::setCoreSettingsChanged(nullptr);
	if(auto* web = dcpp::web::WebServerManager::getInstance()) {
		web->setWindowHandlers(dcpp::web::WebServerManager::WindowHandlers());
		web->setCoreExecutor(nullptr);
		web->setShutdownF(nullptr);
	}
}

}
