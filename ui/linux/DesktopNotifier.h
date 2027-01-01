/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The notifications of the desktop (org.freedesktop.Notifications on the D-Bus of the session), which are here what the balloons
// of its icon are to the older Windows program. They need no tray (GNOME has none), show the icon of what happened, and a click on one
// comes with the token that lets the window take the front on Wayland.

#pragma once

#include <functional>

#include <QDBusConnection>
#include <QHash>
#include <QIcon>
#include <QObject>
#include <QString>

namespace nox {

class DesktopNotifier : public QObject {
	Q_OBJECT

public:
	explicit DesktopNotifier(const QDBusConnection& bus, QObject* parent = nullptr);

	/** Shows a notification. `clicked` is called when the user clicks on it, `failed` when the desktop shows no notifications
	(either may be empty). Both are called later, never from here. */
	void show(const QString& title, const QString& text, const QIcon& icon, const std::function<void ()>& clicked, const std::function<void ()>& failed);

private Q_SLOTS:
	void actionInvoked(uint id, const QString& action);
	void activationToken(uint id, const QString& token);
	void notificationClosed(uint id, uint reason);

private:
	QDBusConnection bus;
	/** The notifications that are shown, by the number the desktop gave them, with what a click does. */
	QHash<uint, std::function<void ()>> shown;
};

} // namespace nox
