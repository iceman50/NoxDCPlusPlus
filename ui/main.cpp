/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The desktop interface of NoxDC++, in Qt 6: noxdcpp on Linux, NoxDCPlusPlus.exe on Windows. The core runs
// in this process; the windows reach it through the classes that include Core.h: CoreHost, HubSession, PrivateChats and UserActions.

#include "AboutDialog.h"
#include "BackgroundWork.h"
#include "Core.h"
#include "Convert.h"
#include "CoreHost.h"
#include "DesktopIntegration.h"
#include "HubSession.h"
#include "Language.h"
#include "MainWindow.h"
#include "Notifications.h"
#include "frames/ExperimentalFrame.h"
#include "theme/Appearance.h"
#include "theme/DataFolder.h"
#include "PlainText.h"
#include "Platform.h"
#include "ProfileImportUi.h"
#include "Smoke.h"
#include "SingleInstance.h"
#include "SplashWindow.h"
#include "UserStyle.h"
#include "settings/Icons.h"
#include "CrashSmoke.h"
#include "UpdateSmoke.h"
#include "Updates.h"
#include "FramesSmoke.h"
#include "SettingsSmoke.h"

#include <cstdio>
#include <memory>

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFont>
#include <QInputDialog>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTimer>

#include <dcpp/events/LogManager.h>
#include <dcpp/core/version.h>
#include <dcpp/message/EmoticonManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include "ProfileLanguage.h"

namespace {

/** What hubs show for the user. A hub does not log anybody in without one, so the profile has one before a hub is
opened: the one asked for with --nick, else what the user types at the first start (or, when nobody can be asked, a
name made up). */
void ensureNick(const QString& wanted, bool canAsk) {
	auto* settings = dcpp::SettingsManager::getInstance();
	QString nick = wanted.trimmed();
	if(nick.isEmpty() && !settings->get(dcpp::SettingsManager::NICK).empty()) {
		return;
	}
	if(nick.isEmpty() && canAsk) {
		nick = QInputDialog::getText(nullptr, QApplication::translate("main", "Welcome to NoxDC++"),
			QApplication::translate("main", "Choose the nick other users will see in the hubs:")).trimmed();
	}
	// What NMDC hubs cannot carry in a nick.
	nick.remove(QRegularExpression(QStringLiteral("[$|<>\\s]")));
	if(nick.isEmpty()) {
		nick = QStringLiteral("nox-%1").arg(QRandomGenerator::global()->bounded(1000, 10000));
	}
	settings->set(dcpp::SettingsManager::NICK, nox::ss(nick));
}

} // namespace

int main(int argc, char** argv) {
	if(const auto result = nox::platform::start(argc, argv)) {
		return *result;
	}
	QApplication app(argc, argv);
	QApplication::setApplicationName(QStringLiteral("NoxDC++"));
	// The program ends when its main window is closed (it asks for that), not when the last window is hidden: the main
	// window sits in the tray while a message box could come and go.
	app.setQuitOnLastWindowClosed(false);
	// (No display name: Qt would add it to the title of every window that does not end with it.)
	QApplication::setApplicationVersion(nox::qs(dcpp::versionString));
	QGuiApplication::setDesktopFileName(QStringLiteral("noxdcpp"));
	nox::watchTexts();

	QCommandLineParser parser;
	parser.setApplicationDescription(nox::platform::description());
	parser.addHelpOption();
	parser.addVersionOption();
	const QCommandLineOption config({ QStringLiteral("c"), QStringLiteral("config") },
		nox::platform::profileHelp(), QStringLiteral("folder"));
	const QCommandLineOption downloads(QStringLiteral("downloads"),
		QApplication::translate("main", "Where downloads go when the profile does not say."), QStringLiteral("folder"));
	const QCommandLineOption nickOption(QStringLiteral("nick"),
		QApplication::translate("main", "Use this nick (saved in the profile; asked for at the first start)."), QStringLiteral("name"));
	const QCommandLineOption passive(QStringLiteral("passive"),
		QApplication::translate("main", "Do not listen for connections or ask the router to open ports during this run."));
	const QCommandLineOption connectTo(QStringLiteral("connect"),
		QApplication::translate("main", "Open this hub as well (can be given more than once)."), QStringLiteral("address"));
	const QCommandLineOption importOption(QStringLiteral("import"),
		QApplication::translate("main", "Copy the settings of DC++ from this folder (the one with DCPlusPlus.xml) into the profile."), QStringLiteral("folder"));
	const QCommandLineOption replaceOption(QStringLiteral("replace"),
		QApplication::translate("main", "With --import: replace the settings this profile has, without asking."));
	parser.addPositionalArgument(QStringLiteral("link"),
		QApplication::translate("main", "A magnet link, the address of a hub (adc://, adcs://, dchub://, nmdcs://) or the package of a plugin (.dcext2) to open."), QStringLiteral("[link...]"));
	parser.addOption(config);
	parser.addOption(downloads);
	parser.addOption(nickOption);
	parser.addOption(passive);
	parser.addOption(connectTo);
	parser.addOption(importOption);
	parser.addOption(replaceOption);
	// The self-test (see Smoke.h); not for people.
	const QCommandLineOption smokeHub(QStringLiteral("smoke-hub"), QString(), QStringLiteral("address"));
	const QCommandLineOption smokeSay(QStringLiteral("smoke-say"), QString(), QStringLiteral("text"));
	const QCommandLineOption smokePm(QStringLiteral("smoke-pm"), QString(), QStringLiteral("text"));
	const QCommandLineOption smokePeer(QStringLiteral("smoke-peer"), QString(), QStringLiteral("nick"));
	const QCommandLineOption smokeMenu(QStringLiteral("smoke-menu"), QString(), QStringLiteral("nick"));
	const QCommandLineOption smokeDirect(QStringLiteral("smoke-direct"));
	const QCommandLineOption smokeExpect(QStringLiteral("smoke-expect"), QString(), QStringLiteral("text"));
	const QCommandLineOption smokeReply(QStringLiteral("smoke-reply"), QString(), QStringLiteral("text"));
	const QCommandLineOption smokeType(QStringLiteral("smoke-type"), QString(), QStringLiteral("text"));
	const QCommandLineOption smokeLinger(QStringLiteral("smoke-linger"), QString(), QStringLiteral("seconds"), QStringLiteral("0"));
	const QCommandLineOption smokeUsers(QStringLiteral("smoke-users"), QString(), QStringLiteral("n"), QStringLiteral("1"));
	const QCommandLineOption smokeList(QStringLiteral("smoke-list"), QString(), QStringLiteral("nick"));
	const QCommandLineOption smokeListBrowse(QStringLiteral("smoke-list-browse"));
	const QCommandLineOption smokeListPick(QStringLiteral("smoke-list-pick"), QString(), QStringLiteral("folder"));
	const QCommandLineOption smokeListGet(QStringLiteral("smoke-list-get"), QString(), QStringLiteral("name"));
	const QCommandLineOption smokeListTo(QStringLiteral("smoke-list-to"), QString(), QStringLiteral("folder"));
	const QCommandLineOption smokeListSize(QStringLiteral("smoke-list-size"), QString(), QStringLiteral("bytes"), QStringLiteral("-1"));
	const QCommandLineOption smokeRtf(QStringLiteral("smoke-rtf"), QString(), QStringLiteral("text"));
	const QCommandLineOption smokeDrop(QStringLiteral("smoke-drop"), QString(), QStringLiteral("file"));
	const QCommandLineOption smokePicture(QStringLiteral("smoke-picture"), QString(), QStringLiteral("where"));
	const QCommandLineOption smokeShot(QStringLiteral("smoke-shot"), QString(), QStringLiteral("file"));
	const QCommandLineOption smokeShotExtra(QStringLiteral("smoke-shot-extra"), QString(), QStringLiteral("prefix"));
	const QCommandLineOption smokeReport(QStringLiteral("smoke-report"), QString(), QStringLiteral("file"));
	const QCommandLineOption smokeTimeout(QStringLiteral("smoke-timeout"), QString(), QStringLiteral("seconds"), QStringLiteral("30"));
	const QCommandLineOption smokeSettings(QStringLiteral("smoke-settings"), QString(), QStringLiteral("folder"));
	const QCommandLineOption smokeFrames(QStringLiteral("smoke-frames"), QString(), QStringLiteral("folder"));
	const QCommandLineOption smokeHubList(QStringLiteral("smoke-hublist"), QString(), QStringLiteral("url"));
	const QCommandLineOption smokeWindows(QStringLiteral("smoke-windows"), QString(), QStringLiteral("windows"));
	const QCommandLineOption smokeFramesHub(QStringLiteral("smoke-frames-hub"), QString(), QStringLiteral("address"));
	const QCommandLineOption smokeFramesPart(QStringLiteral("smoke-frames-part"), QString(), QStringLiteral("name"));
	const QCommandLineOption smokeGeoUrl(QStringLiteral("smoke-geo-url"), QString(), QStringLiteral("address"));
	const QCommandLineOption smokePlugin(QStringLiteral("smoke-plugin"), QString(), QStringLiteral("package"));
	const QCommandLineOption smokePluginLists(QStringLiteral("smoke-plugin-lists"), QString(), QStringLiteral("address"));
	const QCommandLineOption smokePluginKey(QStringLiteral("smoke-plugin-key"), QString(), QStringLiteral("key"));
	const QCommandLineOption smokeImportAuto(QStringLiteral("smoke-import-auto"));
	const QCommandLineOption smokeCrash(QStringLiteral("smoke-crash"), QString(), QStringLiteral("kind"));
	const QCommandLineOption smokeUpdate(QStringLiteral("smoke-update"), QString(), QStringLiteral("address"));
	const QCommandLineOption smokeUpdateKey(QStringLiteral("smoke-update-key"), QString(), QStringLiteral("key"));
	const QCommandLineOption smokeUpdateReport(QStringLiteral("smoke-update-report"), QString(), QStringLiteral("file"));
	for(const auto* option: { &smokeCrash, &smokeUpdate, &smokeUpdateKey, &smokeUpdateReport, &smokeImportAuto, &smokeHub, &smokeSettings, &smokeFrames, &smokeHubList, &smokeFramesHub, &smokeFramesPart, &smokeGeoUrl, &smokePlugin, &smokePluginLists, &smokePluginKey, &smokeWindows, &smokeSay, &smokePm, &smokePeer, &smokeMenu, &smokeDirect, &smokeExpect, &smokeReply, &smokeType, &smokeLinger, &smokeUsers, &smokeList, &smokeListBrowse, &smokeListPick, &smokeListGet, &smokeListTo, &smokeListSize, &smokeRtf, &smokeDrop, &smokePicture, &smokeShot, &smokeShotExtra, &smokeReport, &smokeTimeout }) {
		parser.addOption(*option);
	}
	parser.process(QStringList(QApplication::applicationFilePath()) + nox::platform::arguments());

	// The links that the desktop hands to the program. The copy that uses this profile folder takes them when there is one;
	// then this one has nothing more to do (it is the older Windows program's way, too).
	QStringList links;
	for(const auto& argument: parser.positionalArguments()) {
		const auto package = nox::MainWindow::packageOf(argument);
		if(nox::MainWindow::isLink(argument)) {
			links << argument;
		} else if(!package.isEmpty()) {
			links << package;
		} else {
			std::fprintf(stderr, "noxdcpp: %s is not a link to a hub, a magnet link or the package of a plugin; ignored\n", qPrintable(argument));
		}
	}
	const bool testing = parser.isSet(smokeHub) || parser.isSet(smokeSettings) || parser.isSet(smokeFrames) || parser.isSet(smokeCrash) || parser.isSet(smokeUpdateReport);
	const auto profileFolder = parser.value(config).isEmpty() ? nox::platform::defaultProfile() : parser.value(config);
	if(!testing && nox::SingleInstance::handOver(profileFolder, links, parser.values(connectTo))) {
		return 0;
	}

	// Before anything that can open a window (the import's question, an error, the splash).
	nox::useLanguage(profileFolder);
	nox::platform::waitForDesktop();

	nox::CoreHost core;
	nox::CoreOptions coreOptions;
	coreOptions.config = parser.value(config);
	coreOptions.downloads = parser.value(downloads);
	coreOptions.passive = parser.isSet(passive);
	// The settings of DC++ are offered at the first start, and --import brings them over on request, before the profile is read.
	// With nobody to ask (a run with no screen) only --import does something, and answers for itself.
	coreOptions.beforeLoad = [&](const QString& config, const QString& local) {
		nox::ImportRequest request;
		request.requested = parser.isSet(importOption);
		request.folder = parser.value(importOption);
		request.replace = parser.isSet(replaceOption);
		const bool canAsk = QGuiApplication::platformName() != QStringLiteral("offscreen") && !parser.isSet(smokeImportAuto);
		if(!request.requested && !canAsk) {
			return true;
		}
		auto prompts = nox::ImportPrompts::boxes();
		if(!canAsk) {
			prompts.tell = [](const QString& text, bool) { std::fprintf(stderr, "noxdcpp: %s\n", qPrintable(text)); };
			prompts.ask = [](const QString&, bool, bool) { return nox::ImportPrompts::Yes; };
			prompts.retry = [](const QString&) { return false; };
		}
		if(!nox::importProfile(request, config, local, nox::qs(dcpp::Util::getPath(dcpp::Util::PATH_GLOBAL_CONFIG)), prompts)) {
			return false;
		}
		// (The settings that were copied can ask for another language.)
		nox::useLanguage(config);
		return true;
	};

	QString error;
	const bool visible = QGuiApplication::platformName() != QStringLiteral("offscreen");
	// The splash of the older Windows program: shown when the start takes a while, until the main window is up.
	nox::SplashWindow splash(visible);
	{
		bool settingsReported = false;
		const bool started = core.start(coreOptions, error, [&splash, &settingsReported](const QString& step, int percent) {
			if(!settingsReported) {
				// The first report is made after the settings were loaded.
				settingsReported = true;
				splash.settingsLoaded();
			}
			splash.setStage(step);
			// Leave room for the creation of the window after the core is loaded.
			splash.setProgress(percent / 100.0f * 0.9f);
			QApplication::processEvents();
		});
		if(!started && error.isEmpty()) {
			// The user closed the program (the question of the import).
			splash.finish();
			return 0;
		}
		if(!started) {
			std::fprintf(stderr, "noxdcpp: %s\n", qPrintable(error));
			splash.finish();
			if(visible) {
				QMessageBox::critical(nullptr, QStringLiteral("NoxDC++"), error);
			}
			return 2;
		}
	}
	// The about window shows the TTH of the program file, which is read now, on a thread of its own.
	nox::AboutDialog::startHashingProgram();
	splash.setStage(QApplication::translate("main", "Starting user interface"));
	QApplication::processEvents();

	// Files with saved data that were damaged: the program goes on without what they had, and the user has to know.
	QStringList lost;
	for(const auto& text: dcpp::Util::getUnreadable()) {
		lost += nox::qs(text);
		std::fprintf(stderr, "noxdcpp: %s\n", text.c_str());
	}

	// The first start asks for a nick: the splash does not stay in front of the question.
	if(parser.value(nickOption).trimmed().isEmpty() && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::NICK).empty()) {
		splash.finish();
		if(visible && !lost.isEmpty()) {
			// (This is no first start, then.)
			QMessageBox::warning(nullptr, QStringLiteral("NoxDC++"), lost.join(QStringLiteral("\n\n")));
			lost.clear();
		}
	}
	ensureNick(parser.value(nickOption), QGuiApplication::platformName() != QStringLiteral("offscreen"));
	// The emoticon packages that come with the program are in its data folder.
	if(!nox::dataFolder().empty()) {
		dcpp::EmoticonManager::setSharedDirectory(nox::dataFolder() + "Emoticons" PATH_SEPARATOR_STR);
	}
	nox::Appearance::instance().start();
	// The icon of every window of the program (the main window, the dialogs), as the older Windows program's.
	QApplication::setWindowIcon(nox::resIcon("DCPlusPlus"));
	nox::ensureUserMatching();

	nox::MainWindow* window = nullptr;
	nox::platform::watch(app, window);
	window = new nox::MainWindow(&core);
	// With --passive the program does not download the country database on its own either (File > GeoIP database update does).
	window->setGeoAutoUpdate(!coreOptions.passive);
	if(!coreOptions.passive && !testing) {
		window->startUpdateChecks();
	}
	if(!testing) {
		// (A self-test shows nothing on the desktop of whoever runs it.)
		nox::notifications::useDesktop(window);
		if(const auto note = nox::desktop::updateEntries(); !note.isEmpty()) {
			dcpp::LogManager::getInstance()->message(nox::ss(note), dcpp::LogMessage::SEV_INFO, "noxdc++");
		}
		window->watchSessionEnd();
	}
	window->show();
	window->restoreWindows();
	splash.finish();
	if(visible && !lost.isEmpty()) {
		auto* box = new QMessageBox(QMessageBox::Warning, QStringLiteral("NoxDC++"), lost.join(QStringLiteral("\n\n")), QMessageBox::Ok, window);
		box->setAttribute(Qt::WA_DeleteOnClose);
		box->open();
	}
	for(const auto& address: parser.values(connectTo)) {
		window->openHub(address);
	}
	if(!links.isEmpty()) {
		window->openLinks(links);
	}

	// Copies that are started later hand their links to this one.
	auto single = std::make_unique<nox::SingleInstance>();
	if(!single->listen(core.configDir())) {
		std::fprintf(stderr, "noxdcpp: links of copies started later cannot be taken (no local socket)\n");
	}
	QObject::connect(single.get(), &nox::SingleInstance::received, window, [&window](const QStringList& linkList, const QStringList& hubs, const QString& token) {
		if(!window) {
			return;
		}
		nox::desktop::setActivationToken(token);
		window->openLinks(linkList);
		for(const auto& address: hubs) {
			window->openHub(address);
		}
	});

	// For the self-test: windows to open, separated by commas (a frame id, "OwnList", "Text:<file>" or "Experimental:<tab>").
	for(const auto& wanted: parser.value(smokeWindows).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
		if(wanted == QLatin1String("OwnList")) {
			window->openOwnList();
		} else if(wanted.startsWith(QLatin1String("Text:"))) {
			window->openText(wanted.mid(5), false);
		} else if(wanted.startsWith(QLatin1String("Experimental:"))) {
			// the Experimental window at one of its tabs (the numbers of ExperimentalFrame::Page)
			if(auto* experimental = qobject_cast<nox::ExperimentalFrame*>(window->openFrame(QStringLiteral("Experimental")))) {
				experimental->showPage(static_cast<nox::ExperimentalFrame::Page>(wanted.mid(13).toInt()));
			}
		} else {
			window->openFrame(wanted);
		}
	}

	if(parser.isSet(smokeCrash)) {
		QTimer::singleShot(0, window, [kind = parser.value(smokeCrash)] { nox::crashSmoke(kind); });
	}

	if(parser.isSet(smokeUpdateReport)) {
		nox::updateSmoke(window, parser.value(smokeUpdate), parser.value(smokeUpdateKey), parser.value(smokeUpdateReport));
	}

	int settingsResult = -1;
	if(parser.isSet(smokeSettings)) {
		settingsResult = nox::runSettingsSmoke(window, parser.value(smokeSettings));
	}
	if(parser.isSet(smokeFrames)) {
		nox::FramesSmokeOptions frameOptions;
		frameOptions.hubList = parser.value(smokeHubList);
		frameOptions.hub = parser.value(smokeFramesHub);
		frameOptions.part = parser.value(smokeFramesPart);
		frameOptions.geoServer = parser.value(smokeGeoUrl);
		frameOptions.plugin = parser.value(smokePlugin);
		frameOptions.pluginLists = parser.value(smokePluginLists);
		frameOptions.pluginKey = parser.value(smokePluginKey);
		settingsResult = nox::runFramesSmoke(window, parser.value(smokeFrames), frameOptions);
	}

	std::unique_ptr<nox::Smoke> smoke;
	if(parser.isSet(smokeHub)) {
		nox::SmokeOptions options;
		options.hub = parser.value(smokeHub);
		options.say = parser.value(smokeSay);
		options.pm = parser.value(smokePm);
		options.peer = parser.value(smokePeer);
		options.menuNick = parser.value(smokeMenu);
		options.direct = parser.isSet(smokeDirect);
		options.expect = parser.value(smokeExpect);
		options.reply = parser.value(smokeReply);
		options.type = parser.value(smokeType);
		options.listNick = parser.value(smokeList);
		options.listBrowse = parser.isSet(smokeListBrowse);
		options.listPick = parser.value(smokeListPick);
		options.listGet = parser.value(smokeListGet);
		options.listTo = parser.value(smokeListTo);
		options.listSize = parser.value(smokeListSize).toLongLong();
		options.rtf = parser.value(smokeRtf);
		options.drop = parser.value(smokeDrop);
		options.picture = parser.value(smokePicture);
		options.lingerSeconds = parser.value(smokeLinger).toInt();
		options.minUsers = parser.value(smokeUsers).toInt();
		options.shotPath = parser.value(smokeShot);
		options.extraShotPrefix = parser.value(smokeShotExtra);
		options.reportPath = parser.value(smokeReport);
		options.timeoutSeconds = parser.value(smokeTimeout).toInt();
		smoke = std::make_unique<nox::Smoke>(window, options);
		smoke->start();
	}

	const int result = settingsResult >= 0 ? settingsResult : app.exec();

	// File > Import DC++ settings: this run saves everything and closes, and the program starts again to copy them.
	const QString importFolder = window->pendingImport();
	// The new version of the program that was downloaded.
	const auto update = window->pendingUpdate();
	const QString profile = core.configDir();

	// The windows (and with them the hubs) go before the core does.
	single.reset();
	smoke.reset();
	delete window;
	window = nullptr;
	nox::BackgroundWork::finish();
	core.stop();
	if(!importFolder.isEmpty()) {
		const QStringList arguments { QStringLiteral("--config"), profile, QStringLiteral("--import"), importFolder, QStringLiteral("--replace") };
		nox::setMessageLanguage({});   // (the new settings say which one it is)
		if(!QProcess::startDetached(QApplication::applicationFilePath(), arguments)) {
			const auto text = QApplication::translate("main", "NoxDC++ could not be started again. To import the settings, start it with --import \"%1\".").arg(importFolder);
			std::fprintf(stderr, "noxdcpp: %s\n", qPrintable(text));
			if(visible) {
				QMessageBox::warning(nullptr, QStringLiteral("NoxDC++"), text);
			}
		}
	} else if(update) {
		QStringList arguments;
		if(parser.isSet(config)) {
			arguments << QStringLiteral("--config") << parser.value(config);
		}
		if(parser.isSet(smokeUpdateReport)) {
			arguments << QStringLiteral("--smoke-update-report") << parser.value(smokeUpdateReport);
		}
		if(const auto problem = nox::Updates::install(*update, arguments); !problem.isEmpty()) {
			const auto text = QApplication::translate("main", "NoxDC++ could not be updated: %1").arg(problem);
			std::fprintf(stderr, "noxdcpp: %s\n", qPrintable(text));
			if(visible) {
				QMessageBox::warning(nullptr, QStringLiteral("NoxDC++"), text);
			}
		}
	}
	return result;
}
