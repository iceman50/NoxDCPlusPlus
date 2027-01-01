/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The core, started and stopped inside this process. It does what the Windows main window does around the core
// (settings, the timers, the listening ports), and what the daemon does: the same calls, in the same order.

#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QString>

namespace nox { class ProfileLock; class WorkQueue; }

namespace nox {

struct CoreOptions {
	/** The profile folder; empty for the default (~/.noxdc++). */
	QString config;
	/** Where downloads go when the profile says nothing; empty for the core's default. */
	QString downloads;
	/** For this run only: no listening port and no asking the router to open one, whatever the profile says. The
	profile's own settings are put back before it is saved. */
	bool passive = false;
	/** Called once the profile folder is known and locked, before anything of it is read: the place to bring the settings of
	DC++ over. Returning false ends the start without an error (the user closed the program). */
	std::function<bool (const QString& config, const QString& local)> beforeLoad;
};

class CoreHost : public QObject {
	Q_OBJECT

public:
	explicit CoreHost(QObject* parent = nullptr);
	/** Stops the core if it is still running. */
	~CoreHost() override;

	/** Starts the core. Returns false, with the reason in `error`, when it cannot (the profile is in use by
	another program, the folder cannot be made). `progress` gets the name of each step of loading and how much of the
	whole is done (percent), on this thread. The core loads on a thread of its own while this one keeps handling
	events, so a window shown meanwhile (the splash) stays alive however long the share scan takes. */
	bool start(const CoreOptions& options, QString& error, const std::function<void (const QString& step, int percent)>& progress);
	/** Stops the core. Everything that listens to a core manager must be gone before this. */
	void stop();

	bool isRunning() const { return running; }
	QString configDir() const { return config; }

Q_SIGNALS:
	/** What the core logs, from any thread of the core, delivered on the thread this object lives on.
	`severity` is a dcpp::LogMessage::Severity. */
	void logMessage(qint64 time, int severity, const QString& area, const QString& text);

private:
	class Log;

	/** From the threads of the core to the one of the windows. */
	WorkQueue* queue;
	std::unique_ptr<Log> log;
	std::unique_ptr<ProfileLock> lock;
	QString config;
	bool running = false;

	/** What --passive replaced, to put back: a value, or none at all when the profile had none (the default). */
	struct SavedSetting {
		bool wasDefault = true;
		int value = 0;
	};
	struct SavedConnectivity {
		bool valid = false;
		SavedSetting autoDetect, incoming, incoming6;
	} saved;
};

} // namespace nox
