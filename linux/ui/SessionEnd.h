/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The end of the session: the user logs out, or the computer is shut down (the Windows program is told by WM_ENDSESSION). Two of the
// ways a Linux desktop tells it are here:
// - The session manager of GNOME, and of the desktops that took it over, tells it on D-Bus to the programs that registered.
// - The login manager of the computer (systemd-logind or elogind) tells that the computer goes down, and waits a few seconds for the
//   programs that asked it to.
// The session managers of X11 talk to Qt (see MainWindow), and the rest end their programs with a signal, or without a word (see main.cpp).

#pragma once

#include <QDBusConnection>
#include <QDBusUnixFileDescriptor>
#include <QObject>
#include <QString>

namespace nox {

class SessionEnd : public QObject {
	Q_OBJECT

public:
	explicit SessionEnd(QObject* parent = nullptr);

	/** Registers with the session manager on the bus of the session, if there is one. */
	void watchSession(const QDBusConnection& bus);
	/** Listens to the login manager on the bus of the system, if there is one, and asks it to wait for the program. */
	void watchComputer(const QDBusConnection& bus);

	/** For the self-test: whether the session manager knows the program, and whether the login manager waits for it. */
	bool isRegistered() const { return !client.isEmpty(); }
	bool isWaitedFor() const { return delay.isValid(); }

Q_SIGNALS:
	/** The session ends. It goes on when this returns, so what is to be kept is saved by then. */
	void ending();
	/** The program is to end now. */
	void ended();

private Q_SLOTS:
	void queryEndSession(uint flags);
	void endSession(uint flags);
	void stop();
	void prepareForShutdown(bool start);

private:
	void answer();
	void askToWait();

	QDBusConnection session;
	QDBusConnection system;
	/** The object that stands for the program at the session manager. */
	QString client;
	/** While this is held the login manager waits (5 seconds, unless the computer is set up otherwise). */
	QDBusUnixFileDescriptor delay;
};

} // namespace nox
