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
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>

#include <memory>

#include <sys/stat.h>
#include <unistd.h>

namespace nox {

namespace {

/** More than a command line can be: the sender is not what it says it is. */
const int maxMessage = 1 << 20;

/** The folders for the socket, the best one first: the one the system keeps for this user alone, and the temporary folder when
 * there is none. The name of the socket can be guessed, so in a folder of everybody somebody else could take it first. */
QStringList socketFolders() {
	// Each folder once, whatever way it is written: one may be a link to the other.
	QStringList folders;
	const auto add = [&folders](const QString& path) {
		const auto folder = QDir::isAbsolutePath(path) ? QFileInfo(path).canonicalFilePath() : QString();
		struct stat info {};
		if(!folder.isEmpty() && !folders.contains(folder) && ::stat(QFile::encodeName(folder).constData(), &info) == 0 && S_ISDIR(info.st_mode)
			&& info.st_uid == ::geteuid() && !(info.st_mode & (S_IRWXG | S_IRWXO)))
		{
			folders << folder;
		}
	};
	add(qEnvironmentVariable("XDG_RUNTIME_DIR"));
	// A copy that was started without the variable (from cron, with sudo -u) is to find the others.
	add(QStringLiteral("/run/user/%1").arg(::geteuid()));
	const auto common = QFileInfo(QDir::tempPath()).canonicalFilePath();
	if(!common.isEmpty() && !folders.contains(common)) {
		folders << common;
	}
	return folders;
}

/** Whether a file is a socket of this user: the links are not for a program of somebody else. */
bool isOwnSocket(const QString& path) {
	struct stat info {};
	return ::lstat(QFile::encodeName(path).constData(), &info) == 0 && S_ISSOCK(info.st_mode) && info.st_uid == ::geteuid();
}

/** Gives the message to the copy that listens at a socket; true when it took it. */
bool give(const QString& path, const QByteArray& message, int timeoutMilliseconds) {
	QLocalSocket socket;
	socket.connectToServer(path);
	if(!socket.waitForConnected(timeoutMilliseconds)) {
		return false;
	}
	socket.write(message);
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
	QJsonObject message;
	message.insert(QStringLiteral("links"), QJsonArray::fromStringList(links));
	message.insert(QStringLiteral("hubs"), QJsonArray::fromStringList(hubs));
	message.insert(QStringLiteral("token"), qEnvironmentVariable("XDG_ACTIVATION_TOKEN"));
	const auto text = QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
	const auto name = serverName(profileFolder);
	for(const auto& folder: socketFolders()) {
		const auto path = folder + QLatin1Char('/') + name;
		if(isOwnSocket(path) && give(path, text, timeoutMilliseconds)) {
			return true;
		}
	}
	return false;
}

bool SingleInstance::listen(const QString& profileFolder) {
	if(!server) {
		server = new QLocalServer(this);
		// Nobody but this user.
		server->setSocketOptions(QLocalServer::UserAccessOption);
		connect(server, &QLocalServer::newConnection, this, &SingleInstance::accept);
	}
	const auto name = serverName(profileFolder);
	bool listening = false;
	for(const auto& folder: socketFolders()) {
		// The caller holds the profile, so a socket that is there belongs to a copy that is gone.
		const auto path = folder + QLatin1Char('/') + name;
		QLocalServer::removeServer(path);
		listening = listening || server->listen(path);
	}
	return listening;
}

QString SingleInstance::socketPath() const {
	return server && server->isListening() ? server->fullServerName() : QString();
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
			Q_EMIT received(strings("links"), strings("hubs"), document.object().value(QStringLiteral("token")).toString());
		});
	}
}

} // namespace nox
