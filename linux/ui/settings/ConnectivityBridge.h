/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the connectivity pages need of the core's ConnectivityManager, in plain Qt: its news (on the thread of
// the window), the detection, the lists of port mappers and network addresses.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

class QWidget;

namespace nox {

class ConnectivityBridge : public QObject {
	Q_OBJECT

public:
	explicit ConnectivityBridge(QObject* parent = nullptr);
	~ConnectivityBridge() override;

	/** The state of the detection: the status of IPv4 or IPv6, whether one is running, whether it found settings. */
	static QString status(bool v6);
	static bool isRunning();
	static bool hasDetected();

	static void detectNow();
	/** Turns automatic setup off and keeps what it found as the manual settings. */
	static void editDetected();
	/** Switches automatic setup on or off at once, so that the manager reacts. */
	static void setAutoDetect(bool on);

	/** The names of the port mappers that can be used. */
	static QStringList mappers(bool v6);

	struct Address {
		QString adapter;
		QString ip;
	};
	static QList<Address> addresses(bool v6);

	/** What Windows Firewall does to the connections of other users, in words, and whether the program can be allowed in it. */
	struct Firewall {
		QString text;
		bool canAllow = false;
	};
	static Firewall firewall();
	/** Looks at the firewall again, away from the window; firewallChanged tells of what it finds. */
	static void checkFirewall();
	/** Allows the program in the firewall: Windows asks for the permission of an administrator, in front of the window. */
	static void allowInFirewall(const QWidget* window);

Q_SIGNALS:
	void message(const QString& text);
	void started();
	void finished();
	void settingChanged();
	void firewallChanged();

private:
	class Listener;
	std::unique_ptr<Listener> listener;
};

}
