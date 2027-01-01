/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// One copy of the program for each profile folder (the older Windows program does the same): a copy that is started while
// another one uses the same folder hands over what it was asked to open (the links that the desktop gives it) and
// ends. A copy with another profile folder is not the one: links are for the copy that uses this folder.

#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <vector>

class QLocalServer;

namespace nox {

class SingleInstance : public QObject {
	Q_OBJECT

public:
	explicit SingleInstance(QObject* parent = nullptr);
	~SingleInstance() override;

#ifndef _WIN32
	/** The name of the local socket of the copy that uses a profile folder: the same folder gives the same name,
	whatever way it is written. */
	static QString serverName(const QString& profileFolder);
#endif
	/** Hands the links (the arguments of the command line that are links) and the hubs to open (--connect) over to the
	copy that uses the profile folder; true when there is one and it took them. */
	static bool handOver(const QString& profileFolder, const QStringList& links, const QStringList& hubs, int timeoutMilliseconds = 3000);

	/** Starts listening for the copies that start later; the caller has the profile (its lock), so what an earlier
	copy left behind is replaced. False when it cannot (the program works, but does not take links of other copies). */
	bool listen(const QString& profileFolder);
#ifndef _WIN32
	/** The file of the socket, empty while there is none. */
	QString socketPath() const;
#endif

Q_SIGNALS:
	/** Another copy was started with these links and hubs to open (it may have none: it was started to bring this one up).
	`token` is what the desktop gave that copy so that its window may take the front (see desktop::setActivationToken). */
	void received(const QStringList& links, const QStringList& hubs, const QString& token);

private:
#ifdef _WIN32
	// The way of the older program, so that the two know each other: a copy asks all windows for the one that uses the profile
	// folder, by the number the folder has, and sends it a message (win/SingleInstance.cpp).
	bool take(int kind, const QByteArray& data);

	std::vector<unsigned long> numbers;
#else
	void accept();

	QLocalServer* server = nullptr;
#endif
};

} // namespace nox
