/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "DesktopNotifier.h"

#include "DesktopIntegration.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QImage>
#include <QPixmap>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

namespace nox {

/** A picture as the service takes it (the hint "image-data"): the size, the bytes of a line, whether there is an alpha channel, the
bits of a sample, the channels, and the bytes. */
struct NotificationPicture {
	int width = 0;
	int height = 0;
	int lineBytes = 0;
	bool alpha = true;
	int sampleBits = 8;
	int channels = 4;
	QByteArray bytes;
};

QDBusArgument& operator<<(QDBusArgument& argument, const NotificationPicture& picture) {
	argument.beginStructure();
	argument << picture.width << picture.height << picture.lineBytes << picture.alpha << picture.sampleBits << picture.channels << picture.bytes;
	argument.endStructure();
	return argument;
}

const QDBusArgument& operator>>(const QDBusArgument& argument, NotificationPicture& picture) {
	argument.beginStructure();
	argument >> picture.width >> picture.height >> picture.lineBytes >> picture.alpha >> picture.sampleBits >> picture.channels >> picture.bytes;
	argument.endStructure();
	return argument;
}

namespace {

const QString service = QStringLiteral("org.freedesktop.Notifications");
const QString path = QStringLiteral("/org/freedesktop/Notifications");
/** The action of a click on the notification itself. */
const QString clickAction = QStringLiteral("default");
/** How long the desktop has to answer. */
constexpr int answerMs = 5000;
constexpr int pictureSize = 64;

QDBusMessage call(const char* method) {
	return QDBusMessage::createMethodCall(service, path, service, QString::fromLatin1(method));
}

NotificationPicture pictureOf(const QIcon& icon) {
	NotificationPicture picture;
	const auto image = icon.pixmap(QSize(pictureSize, pictureSize), 1.0).toImage().convertToFormat(QImage::Format_RGBA8888);
	picture.width = image.width();
	picture.height = image.height();
	picture.lineBytes = static_cast<int>(image.bytesPerLine());
	picture.bytes = QByteArray(reinterpret_cast<const char*>(image.constBits()), image.sizeInBytes());
	return picture;
}

} // namespace

DesktopNotifier::DesktopNotifier(const QDBusConnection& bus, QObject* parent) : QObject(parent), bus(bus) {
	qDBusRegisterMetaType<NotificationPicture>();
	// (From any sender, so that the service can be started again; the numbers say which notifications are the program's own.)
	this->bus.connect(QString(), path, service, QStringLiteral("ActionInvoked"), this, SLOT(actionInvoked(uint,QString)));
	this->bus.connect(QString(), path, service, QStringLiteral("ActivationToken"), this, SLOT(activationToken(uint,QString)));
	this->bus.connect(QString(), path, service, QStringLiteral("NotificationClosed"), this, SLOT(notificationClosed(uint,uint)));
}

void DesktopNotifier::show(const QString& title, const QString& text, const QIcon& icon, const std::function<void ()>& clicked, const std::function<void ()>& failed) {
	const auto fail = [failed] {
		if(failed) {
			failed();
		}
	};
	if(!bus.isConnected()) {
		QTimer::singleShot(0, this, fail);
		return;
	}
	// Whether "<" starts a tag in the text depends on the service, so that is asked first. (Nothing waits for the answers: the desktop
	// may take its time.)
	auto* asked = new QDBusPendingCallWatcher(bus.asyncCall(call("GetCapabilities"), answerMs), this);
	connect(asked, &QDBusPendingCallWatcher::finished, this, [this, asked, title, text, icon, clicked, fail] {
		asked->deleteLater();
		const QDBusPendingReply<QStringList> capabilities = *asked;
		if(capabilities.isError()) {
			fail();
			return;
		}
		QVariantMap hints;
		hints.insert(QStringLiteral("desktop-entry"), QGuiApplication::desktopFileName());
		if(!icon.isNull()) {
			hints.insert(QStringLiteral("image-data"), QVariant::fromValue(pictureOf(icon)));
		}
		auto message = call("Notify");
		message << QCoreApplication::applicationName() << 0u << QGuiApplication::desktopFileName() << title
			<< (capabilities.value().contains(QStringLiteral("body-markup")) ? text.toHtmlEscaped() : text)
			<< QStringList { clickAction, tr("Open") } << hints << -1;
		auto* sent = new QDBusPendingCallWatcher(bus.asyncCall(message, answerMs), this);
		connect(sent, &QDBusPendingCallWatcher::finished, this, [this, sent, clicked, fail] {
			sent->deleteLater();
			const QDBusPendingReply<uint> number = *sent;
			if(number.isError()) {
				fail();
			} else {
				shown.insert(number.value(), clicked);
			}
		});
	});
}

void DesktopNotifier::actionInvoked(uint id, const QString& action) {
	if(action != clickAction || !shown.contains(id)) {
		return;
	}
	const auto clicked = shown.take(id);
	if(clicked) {
		clicked();
	}
}

void DesktopNotifier::activationToken(uint id, const QString& token) {
	if(shown.contains(id)) {
		desktop::setActivationToken(token);
	}
}

void DesktopNotifier::notificationClosed(uint id, uint /*reason*/) {
	shown.remove(id);
}

} // namespace nox
