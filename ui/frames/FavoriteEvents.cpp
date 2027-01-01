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

#include "FavoriteEvents.h"

#include "Convert.h"
#include "Core.h"
#include "WorkQueue.h"

#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>

namespace nox {

class FavoriteEvents::Listener : public dcpp::FavoriteManagerListener, public dcpp::ClientManagerListener {
public:
	explicit Listener(FavoriteEvents* owner) : owner(owner), queue(new WorkQueue(owner)) {
		dcpp::FavoriteManager::getInstance()->addListener(this);
		dcpp::ClientManager::getInstance()->addListener(this);
	}

	~Listener() override {
		dcpp::ClientManager::getInstance()->removeListener(this);
		dcpp::FavoriteManager::getInstance()->removeListener(this);
	}

private:
	void changed() {
		queue->addLast("favorites", [o = owner] { Q_EMIT o->favoritesChanged(); });
	}

	void status(dcpp::Client* client) {
		if(!client) {
			return;
		}
		// (Once for all that a hub changes until it is shown: it can send new names without end.)
		const auto url = client->getHubUrl();
		queue->addLast(url, [o = owner, url = qs(url)] { Q_EMIT o->hubStatusChanged(url); });
	}

	void finished(const QString& text, bool success, bool retryCached) {
		queue->add([o = owner, text, success, retryCached] { Q_EMIT o->hubListFinished(text, success, retryCached); });
	}

	// FavoriteManagerListener
	void on(dcpp::FavoriteManagerListener::FavoriteAdded, const dcpp::FavoriteHubEntryPtr) noexcept override { changed(); }
	void on(dcpp::FavoriteManagerListener::FavoriteRemoved, const dcpp::FavoriteHubEntryPtr) noexcept override { changed(); }
	void on(dcpp::FavoriteManagerListener::FavoriteUpdated, const dcpp::FavoriteHubEntryPtr) noexcept override { changed(); }

	void on(dcpp::FavoriteManagerListener::DownloadStarting, const std::string& list) noexcept override {
		const auto text = qs(list);
		queue->add([o = owner, text] { Q_EMIT o->hubListStarting(text); });
	}
	void on(dcpp::FavoriteManagerListener::DownloadFailed, const std::string& list, bool isCached) noexcept override {
		finished(tr("Download failed: %1").arg(qs(list)), false, isCached);
	}
	void on(dcpp::FavoriteManagerListener::DownloadFinished, const std::string& list) noexcept override {
		finished(tr("Hub list downloaded (%1)").arg(qs(list)), true, false);
	}
	void on(dcpp::FavoriteManagerListener::LoadedFromCache, const std::string& list, const std::string& date, bool isForced) noexcept override {
		QString text = isForced ? tr("Download failed") + QStringLiteral(" - ") : QString();
		text += tr("Locally cached (as of %1) version of the hub list loaded (%2)").arg(qs(date), qs(list));
		finished(text, true, false);
	}
	void on(dcpp::FavoriteManagerListener::Corrupted, const std::string& list, bool isCached) noexcept override {
		if(list.empty()) {
			finished(tr("Cached hub list is corrupted or unsupported"), false, false);
		} else {
			finished(tr("Downloaded hub list is corrupted or unsupported (%1)").arg(qs(list)), false, isCached);
		}
	}

	// ClientManagerListener
	void on(dcpp::ClientManagerListener::ClientConnected, dcpp::Client* client) noexcept override { status(client); }
	void on(dcpp::ClientManagerListener::ClientUpdated, dcpp::Client* client) noexcept override { status(client); }
	void on(dcpp::ClientManagerListener::ClientDisconnected, dcpp::Client* client) noexcept override { status(client); }

	static QString tr(const char* text) { return FavoriteEvents::tr(text); }

	FavoriteEvents* owner;
	WorkQueue* queue;
};

FavoriteEvents::FavoriteEvents(QObject* parent) : QObject(parent), listener(std::make_unique<Listener>(this)) { }

FavoriteEvents::~FavoriteEvents() = default;

} // namespace nox
