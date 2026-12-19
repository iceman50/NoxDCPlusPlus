/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "SingleInstance.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>

#include <memory>

namespace nox {

namespace {

/** More than a command line can be: the sender is not what it says it is. */
const int maxMessage = 1 << 20;

}

SingleInstance::SingleInstance(QObject* parent) : QObject(parent) { }

SingleInstance::~SingleInstance() {
	if(server) {
		server->close();
	}
}

QString SingleInstance::serverName(const QString& profileFolder) {
	// The folder as it is when it exists (a link to it gives the same name), else as it is written.
	QFileInfo info(profileFolder);
	QString path = info.canonicalFilePath();
	if(path.isEmpty()) {
		path = QDir::cleanPath(info.absoluteFilePath());
	}
	const auto hash = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
	return QStringLiteral("noxdcpp-") + QString::fromLatin1(hash);
}

bool SingleInstance::handOver(const QString& profileFolder, const QStringList& links, const QStringList& hubs, int timeoutMilliseconds) {
	QLocalSocket socket;
	socket.connectToServer(serverName(profileFolder));
	if(!socket.waitForConnected(timeoutMilliseconds)) {
		return false;
	}
	QJsonObject message;
	message.insert(QStringLiteral("links"), QJsonArray::fromStringList(links));
	message.insert(QStringLiteral("hubs"), QJsonArray::fromStringList(hubs));
	socket.write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
	if(!socket.waitForBytesWritten(timeoutMilliseconds)) {
		return false;
	}
	// The answer says that the copy took them (and was not busy dying).
	QByteArray answer;
	while(!answer.contains('\n')) {
		if(!socket.waitForReadyRead(timeoutMilliseconds)) {
			return false;
		}
		answer += socket.readAll();
	}
	return answer.startsWith("ok");
}

bool SingleInstance::listen(const QString& profileFolder) {
	if(!server) {
		server = new QLocalServer(this);
		// Nobody but this user.
		server->setSocketOptions(QLocalServer::UserAccessOption);
		connect(server, &QLocalServer::newConnection, this, &SingleInstance::accept);
	}
	const auto name = serverName(profileFolder);
	// The caller holds the profile, so a socket that is there belongs to a copy that is gone.
	QLocalServer::removeServer(name);
	return server->listen(name);
}

void SingleInstance::accept() {
	while(auto* socket = server->nextPendingConnection()) {
		const auto buffer = std::make_shared<QByteArray>();
		connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
		connect(socket, &QLocalSocket::readyRead, this, [this, socket, buffer] {
			*buffer += socket->readAll();
			if(buffer->size() > maxMessage) {
				socket->disconnectFromServer();
				return;
			}
			const int end = buffer->indexOf('\n');
			if(end < 0) {
				return;
			}
			const auto document = QJsonDocument::fromJson(buffer->left(end));
			buffer->clear();
			socket->write("ok\n");
			socket->flush();
			socket->disconnectFromServer();
			const auto strings = [&document](const char* name) {
				QStringList list;
				for(const auto& value: document.object().value(QString::fromLatin1(name)).toArray()) {
					list << value.toString();
				}
				return list;
			};
			Q_EMIT received(strings("links"), strings("hubs"));
		});
	}
}

} // namespace nox
