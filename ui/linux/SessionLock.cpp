/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "SessionLock.h"

#include <QDBusConnection>

namespace nox {

namespace {

struct ScreenSaver {
	const char* path;
	const char* interface;
};

// Where the desktops put their screen saver: the standard service (KDE Plasma, Xfce, and others) at its two usual paths, and
// the ones of GNOME, Cinnamon, MATE and Xfce's own.
const ScreenSaver screenSavers[] = {
	{ "/org/freedesktop/ScreenSaver", "org.freedesktop.ScreenSaver" },
	{ "/ScreenSaver", "org.freedesktop.ScreenSaver" },
	{ "/org/gnome/ScreenSaver", "org.gnome.ScreenSaver" },
	{ "/org/cinnamon/ScreenSaver", "org.cinnamon.ScreenSaver" },
	{ "/org/mate/ScreenSaver", "org.mate.ScreenSaver" },
	{ "/org/xfce/ScreenSaver", "org.xfce.ScreenSaver" },
};

} // namespace

SessionLock::SessionLock(QObject* parent) : QObject(parent) {
}

void SessionLock::start() {
	start(QDBusConnection::sessionBus());
}

void SessionLock::start(const QDBusConnection& bus) {
	if(!bus.isConnected()) {
		return;
	}
	auto connection = bus;
	for(const auto& saver: screenSavers) {
		// Any sender: the service names differ between desktops, and the path and the interface say what it is.
		connection.connect(QString(), QString::fromLatin1(saver.path), QString::fromLatin1(saver.interface),
			QStringLiteral("ActiveChanged"), this, SLOT(activeChanged(bool)));
	}
}

void SessionLock::activeChanged(bool active) {
	if(active != locked) {
		locked = active;
		Q_EMIT lockedChanged(locked);
	}
}

} // namespace nox
