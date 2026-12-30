/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "SessionEnd.h"

#include "DesktopIntegration.h"

#include <QCoreApplication>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>

namespace nox {

namespace {

const QString managerService = QStringLiteral("org.gnome.SessionManager");
const QString managerPath = QStringLiteral("/org/gnome/SessionManager");
const QString clientInterface = QStringLiteral("org.gnome.SessionManager.ClientPrivate");

const QString loginService = QStringLiteral("org.freedesktop.login1");
const QString loginPath = QStringLiteral("/org/freedesktop/login1");
const QString loginInterface = QStringLiteral("org.freedesktop.login1.Manager");

/** A call to a service that is not started for it: a computer without one has nothing to tell. */
QDBusMessage call(const QString& service, const QString& path, const QString& interface, const char* method) {
	auto message = QDBusMessage::createMethodCall(service, path, interface, QString::fromLatin1(method));
	message.setAutoStartService(false);
	return message;
}

} // namespace

SessionEnd::SessionEnd(QObject* parent) : QObject(parent), session(QString()), system(QString()) {
}

void SessionEnd::start() {
	// (With a session manager of X11 Qt has registered the program already.)
	if(desktop::onWayland() || qEnvironmentVariableIsEmpty("SESSION_MANAGER")) {
		watchSession(QDBusConnection::sessionBus());
	}
	watchComputer(QDBusConnection::systemBus());
}

void SessionEnd::watchSession(const QDBusConnection& bus) {
	if(!bus.isConnected()) {
		return;
	}
	session = bus;
	auto message = call(managerService, managerPath, managerService, "RegisterClient");
	// (The second value is there when the session manager started the program itself.)
	message << QGuiApplication::desktopFileName() << qEnvironmentVariable("DESKTOP_AUTOSTART_ID");
	auto* asked = new QDBusPendingCallWatcher(session.asyncCall(message), this);
	connect(asked, &QDBusPendingCallWatcher::finished, this, [this, asked] {
		asked->deleteLater();
		const QDBusPendingReply<QDBusObjectPath> reply = *asked;
		if(reply.isError()) {
			return;   // a desktop with no such session manager
		}
		client = reply.value().path();
		session.connect(managerService, client, clientInterface, QStringLiteral("QueryEndSession"), this, SLOT(queryEndSession(uint)));
		session.connect(managerService, client, clientInterface, QStringLiteral("EndSession"), this, SLOT(endSession(uint)));
		session.connect(managerService, client, clientInterface, QStringLiteral("Stop"), this, SLOT(stop()));
	});
}

void SessionEnd::answer() {
	auto message = call(managerService, client, clientInterface, "EndSessionResponse");
	message << true << QString();
	session.send(message);
}

void SessionEnd::queryEndSession(uint) {
	// May the session end? Nothing here holds it up. (The user can still call it off, so nothing is done yet.)
	answer();
}

void SessionEnd::endSession(uint) {
	Q_EMIT ending();
	answer();
	Q_EMIT ended();
}

void SessionEnd::stop() {
	Q_EMIT ended();
}

void SessionEnd::watchComputer(const QDBusConnection& bus) {
	if(!bus.isConnected()) {
		return;
	}
	system = bus;
	// (Only from the service itself: on this bus everybody on the computer may send signals.)
	system.connect(loginService, loginPath, loginInterface, QStringLiteral("PrepareForShutdown"), this, SLOT(prepareForShutdown(bool)));
	askToWait();
}

void SessionEnd::askToWait() {
	auto message = call(loginService, loginPath, loginInterface, "Inhibit");
	message << QStringLiteral("shutdown") << QCoreApplication::applicationName() << tr("Saving the downloads and the settings") << QStringLiteral("delay");
	auto* asked = new QDBusPendingCallWatcher(system.asyncCall(message), this);
	connect(asked, &QDBusPendingCallWatcher::finished, this, [this, asked] {
		asked->deleteLater();
		const QDBusPendingReply<QDBusUnixFileDescriptor> reply = *asked;
		if(!reply.isError()) {
			delay = reply.value();
		}
	});
}

void SessionEnd::prepareForShutdown(bool start) {
	if(start) {
		Q_EMIT ending();
		// Everything is saved: the computer need not wait anymore.
		delay = QDBusUnixFileDescriptor();
	} else {
		// It was called off.
		askToWait();
	}
}

} // namespace nox
