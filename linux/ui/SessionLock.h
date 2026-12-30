/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Whether the screen of the computer is locked. Windows tells it to the windows that asked for it (WTS_SESSION_LOCK and UNLOCK).
// Linux desktops announce a lock on D-Bus: the screen saver service of the desktop sends ActiveChanged(bool) when the lock comes
// and goes (GNOME, KDE Plasma, Cinnamon, MATE, Xfce and others). A desktop that locks the screen with a program of its own
// and says nothing about it (a bare window manager with a locker) cannot be followed.

#pragma once

#include <QObject>

class QDBusConnection;

namespace nox {

class SessionLock : public QObject {
	Q_OBJECT

public:
	explicit SessionLock(QObject* parent = nullptr);
#ifdef _WIN32
	~SessionLock() override;
#endif

	/** Starts listening, where this system tells it. */
	void start();
#ifndef _WIN32
	/** Listens on a bus: the one of the user's session is where the screen savers speak. Does nothing when there is no bus. */
	void start(const QDBusConnection& bus);
#endif
	/** Whether the screen is locked, as far as the desktop said so. */
	bool isLocked() const { return locked; }

Q_SIGNALS:
	void lockedChanged(bool locked);

private Q_SLOTS:
	void activeChanged(bool active);

private:
	bool locked = false;
#ifdef _WIN32
	bool registered = false;
#endif
};

} // namespace nox
