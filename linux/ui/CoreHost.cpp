/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "CoreHost.h"

#include "Core.h"
#include "Convert.h"
#include "CrashLog.h"
#include "Language.h"
#include "WorkQueue.h"
#include "plugins/PluginUiQt.h"
#include "theme/DataFolder.h"
#ifdef _WIN32
#include "win/HostUtil.h"
#else
#include "../common/HostUtil.h"
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <thread>

#include <QCoreApplication>
#include <QEventLoop>
#include <QFileInfo>
#include <QMetaObject>

#include <dcpp/DCPlusPlus.h>
#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using namespace dcpp;

/** What the core logs goes to the signal; the core's threads call it, so the signal is emitted by the thread the
host lives on. */
class CoreHost::Log : public LogManagerListener {
public:
	explicit Log(CoreHost* host) : host(host) { }

	void on(Message, const LogMessagePtr& message) noexcept override {
		const auto time = static_cast<qint64>(message->getTime());
		const auto severity = static_cast<int>(message->getSeverity());
		const auto area = qs(message->getArea());
		const auto text = qs(message->getText());
		if(echo) {
			// For finding out what the core is doing while the windows are not up yet (NOX_LOG_STDERR=1).
			std::fprintf(stderr, "[%s] %s\n", qPrintable(area), qPrintable(text));
		}
		host->queue->addLine(std::string(), message->getText().size(), [host = host, time, severity, area, text] {
			Q_EMIT host->logMessage(time, severity, area, text);
		});
	}

private:
	CoreHost* host;
	const bool echo = qEnvironmentVariableIntValue("NOX_LOG_STDERR") != 0;
};

CoreHost::CoreHost(QObject* parent) : QObject(parent), queue(new WorkQueue(this)) { }

CoreHost::~CoreHost() {
	stop();
}

bool CoreHost::start(const CoreOptions& options, QString& error,
	const std::function<void (const QString& step, int percent)>& progress)
{
	if(running) {
		return true;
	}

	Util::PathsMap paths;
	string configDir;
#ifndef _WIN32
	bool newProfile = false;
#endif
	if(!options.config.isEmpty()) {
		configDir = withSlash(ss(QFileInfo(options.config).absoluteFilePath()));
#ifndef _WIN32
		newProfile = !isFolder(configDir);
#endif
		paths[Util::PATH_USER_CONFIG] = configDir;
		paths[Util::PATH_USER_LOCAL] = configDir;
		paths[Util::PATH_FILE_LISTS] = configDir + "FileLists" PATH_SEPARATOR_STR;
		paths[Util::PATH_HUB_LISTS] = configDir + "HubLists" PATH_SEPARATOR_STR;
		paths[Util::PATH_NOTEPAD] = configDir + "Notepad.txt";
#ifdef _WIN32
		// (The default is the user's own folder for downloads only when the settings are in the one for settings.)
		paths[Util::PATH_DOWNLOADS] = configDir + "Downloads" PATH_SEPARATOR_STR;
#endif
	}
#ifndef _WIN32
	else {
		const char* home = std::getenv("HOME");
		newProfile = !isFolder(string(home ? home : "/tmp") + "/.noxdc++");
	}
#endif
	if(!options.downloads.isEmpty()) {
		paths[Util::PATH_DOWNLOADS] = withSlash(ss(options.downloads));
	}
#ifndef _WIN32
	// (The core knows where they are on Windows, and how to write a folder there that gettext can read.)
	if(const auto languages = languageFolder(); !languages.empty()) {
		paths[Util::PATH_LOCALE] = languages;
	}
	// The pages that the web server shows are where the themes and the icon packs are.
	if(const auto data = dataFolder(); !data.empty()) {
		paths[Util::PATH_RESOURCES] = withSlash(data);
	}
#endif
	Util::initialize(paths);
	configDir = Util::getPath(Util::PATH_USER_CONFIG);
	config = qs(configDir);

#ifndef _WIN32
	// What is in the profile (keys, accounts) is nobody else's business. A folder that already existed is left as
	// its owner made it.
	struct stat info;
	if(newProfile && ::stat(configDir.c_str(), &info) == 0 && (info.st_mode & 077)) {
		::chmod(configDir.c_str(), 0700);
	}
#endif

	lock = std::make_unique<ProfileLock>();
	if(!lock->take(configDir + "noxdcppd.lock", "noxdc++")) {
#ifdef _WIN32
		error = lock->couldNotOpen()
			? tr("The profile folder %1 cannot be used: %2").arg(config, qs(lock->reason()))
			: tr("Another copy of NoxDC++ is already using %1.").arg(config);
#else
		error = lock->couldNotOpen()
			? tr("The profile folder %1 cannot be used (see the terminal).").arg(config)
			: tr("Another copy of NoxDC++ (or noxdcppd) is already using %1.").arg(config);
#endif
		lock.reset();
		return false;
	}

	crashlog::install(qs(Util::getPath(Util::PATH_USER_LOCAL)) + QStringLiteral("CrashLog.txt"));

	if(options.beforeLoad && !options.beforeLoad(qs(Util::getPath(Util::PATH_USER_CONFIG)), qs(Util::getPath(Util::PATH_USER_LOCAL)))) {
		lock.reset();
		error.clear();
		return false;
	}

	string reason;
	if(const auto file = findUnreadable(reason); !file.empty()) {
		error = tr("%1 cannot be opened: %2").arg(qs(file), qs(reason));
		lock.reset();
		return false;
	}

	startup();
	// Plugins that use the interface start in load(): the manager has to know it is there by then.
	PluginUiQt::init();
	{
		// The colors of the bars of the transfers and of the system log have defaults only in the Windows part of the core;
		// these are the same.
		const auto rgb = [](int red, int green, int blue) { return red | (green << 8) | (blue << 16); };
		auto* settings = SettingsManager::getInstance();
		settings->setDefault(SettingsManager::UPLOAD_TEXT_COLOR, rgb(255, 255, 255));
		settings->setDefault(SettingsManager::UPLOAD_BG_COLOR, rgb(205, 60, 55));
		settings->setDefault(SettingsManager::DOWNLOAD_TEXT_COLOR, rgb(255, 255, 255));
		settings->setDefault(SettingsManager::DOWNLOAD_BG_COLOR, rgb(55, 170, 85));
		settings->setDefault(SettingsManager::SYSTEM_LOG_VERBOSE_COLOR, rgb(112, 112, 112));
		settings->setDefault(SettingsManager::SYSTEM_LOG_INFO_COLOR, rgb(0, 102, 204));
		settings->setDefault(SettingsManager::SYSTEM_LOG_WARNING_COLOR, rgb(196, 112, 0));
		settings->setDefault(SettingsManager::SYSTEM_LOG_ERROR_COLOR, rgb(204, 32, 32));
		settings->setDefault(SettingsManager::SYSTEM_LOG_AREA_COLOR, rgb(96, 96, 160));
		// Which program opens a link is the user's choice on this desktop: nothing is taken over before the settings say so.
		settings->setDefault(SettingsManager::MAGNET_REGISTER, false);
		settings->setDefault(SettingsManager::DCEXT_REGISTER, false);
	}
	log = std::make_unique<Log>(this);
	LogManager::getInstance()->addListener(log.get());

	// Loading can take minutes (a share that changed is scanned in full before anything is shown, and on a network
	// drive that is slow), so it runs on a thread of its own; this one handles events, which keeps the splash painted
	// and the window system from deciding the program is stuck. What the loading reports comes back here in order.
	struct Progress {
		QString step;
		int percent = 0;
	};
	const auto report = [this, &progress](const std::shared_ptr<Progress>& state) {
		QMetaObject::invokeMethod(this, [&progress, state] {
			if(progress) progress(state->step, state->percent);
		}, Qt::QueuedConnection);
	};
	const auto state = std::make_shared<Progress>();
	QEventLoop loop;
	std::exception_ptr failure;
	std::thread loader([&] {
		try {
			load([&](const string& step) {
				state->step = qs(step);
				report(std::make_shared<Progress>(*state));
			}, [&](float fraction) {
				state->percent = std::clamp(static_cast<int>(fraction * 100), 0, 100);
				report(std::make_shared<Progress>(*state));
			});
		} catch(...) {
			failure = std::current_exception();
		}
		QMetaObject::invokeMethod(&loop, &QEventLoop::quit, Qt::QueuedConnection);
	});
	loop.exec();
	loader.join();
	if(failure) {
		std::rethrow_exception(failure);
	}

	if(options.passive) {
		auto* settings = SettingsManager::getInstance();
		saved.valid = true;
		saved.autoDetect = { settings->isDefault(SettingsManager::AUTO_DETECT_CONNECTION),
			settings->get(SettingsManager::AUTO_DETECT_CONNECTION) ? 1 : 0 };
		saved.incoming = { settings->isDefault(SettingsManager::INCOMING_CONNECTIONS),
			settings->get(SettingsManager::INCOMING_CONNECTIONS) };
		saved.incoming6 = { settings->isDefault(SettingsManager::INCOMING_CONNECTIONS6),
			settings->get(SettingsManager::INCOMING_CONNECTIONS6) };
		settings->set(SettingsManager::AUTO_DETECT_CONNECTION, false);
		settings->set(SettingsManager::INCOMING_CONNECTIONS, static_cast<int>(SettingsManager::INCOMING_PASSIVE));
		settings->set(SettingsManager::INCOMING_CONNECTIONS6, static_cast<int>(SettingsManager::INCOMING_PASSIVE));
	}

	File::ensureDirectory(SETTING(LOG_DIRECTORY));
	TimerManager::getInstance()->start();
	try {
		ConnectivityManager::getInstance()->setup(true, true);
	} catch(const Exception& e) {
		LogManager::getInstance()->message(e.getError(), LogMessage::SEV_ERROR, "noxdc++");
	}

	running = true;
	return true;
}

void CoreHost::stop() {
	if(!running) {
		return;
	}
	running = false;

	// As the main window does before it lets the core go: no new connections come in or out.
	SearchManager::getInstance()->disconnect();
	ConnectionManager::getInstance()->disconnect();
	// The log listener has to be gone before the log manager is.
	LogManager::getInstance()->removeListener(log.get());
	if(saved.valid) {
		// shutdown() saves the settings: they are the profile's again.
		auto* settings = SettingsManager::getInstance();
		if(saved.autoDetect.wasDefault) {
			settings->unset(SettingsManager::AUTO_DETECT_CONNECTION);
		} else {
			settings->set(SettingsManager::AUTO_DETECT_CONNECTION, saved.autoDetect.value != 0);
		}
		if(saved.incoming.wasDefault) {
			settings->unset(SettingsManager::INCOMING_CONNECTIONS);
		} else {
			settings->set(SettingsManager::INCOMING_CONNECTIONS, saved.incoming.value);
		}
		if(saved.incoming6.wasDefault) {
			settings->unset(SettingsManager::INCOMING_CONNECTIONS6);
		} else {
			settings->set(SettingsManager::INCOMING_CONNECTIONS6, saved.incoming6.value);
		}
		saved = SavedConnectivity();
	}
	shutdown();
	log.reset();
	lock.reset();
}

} // namespace nox
