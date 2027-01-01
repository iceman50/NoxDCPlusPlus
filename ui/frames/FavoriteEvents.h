/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the core says about the favorite hubs, the public hub lists and the state of hubs, as signals on the window
// thread. One of these belongs to the main window; the favorite hubs window, the public hubs window and the hub
// tabs listen to it.

#pragma once

#include <QObject>
#include <QString>

#include <memory>

namespace nox {

class FavoriteEvents : public QObject {
	Q_OBJECT

public:
	explicit FavoriteEvents(QObject* parent = nullptr);
	~FavoriteEvents() override;

Q_SIGNALS:
	/** A favorite hub was added, removed or changed (the order, the groups too). */
	void favoritesChanged();
	/** A hub was opened, connected, changed or closed. */
	void hubStatusChanged(const QString& url);
	/** The download of a public hub list started (`text` is the address of the list). */
	void hubListStarting(const QString& text);
	/** The download or the load of a list ended; `text` says how. `success` is whether there is a list to show;
	`retryCached` that the one in the cache should be asked for (a download failed and there is one). */
	void hubListFinished(const QString& text, bool success, bool retryCached);

private:
	class Listener;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
