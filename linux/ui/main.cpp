/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// nox-qt: the NoxDC++ desktop interface for Linux, in Qt 6. The core runs in this process; the windows reach it
// through the classes that include Core.h: CoreHost, HubSession, PrivateChats and UserActions.

#include "Core.h"
#include "Convert.h"
#include "CoreHost.h"
#include "HubSession.h"
#include "MainWindow.h"
#include "Smoke.h"
#include "SingleInstance.h"
#include "UserStyle.h"
#include "frames/FramesSmoke.h"
#include "settings/SettingsSmoke.h"

#include <csignal>
#include <cstdio>
#include <memory>

#include <sys/socket.h>
#include <unistd.h>

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFont>
#include <QInputDialog>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QSocketNotifier>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSplashScreen>

#include <dcpp/core/version.h>
#include <dcpp/settings/SettingsManager.h>

namespace {

int signalPipe[2] = { -1, -1 };

void onSignal(int) {
	const char byte = 1;
	if(::write(signalPipe[0], &byte, 1) < 0) {
		// Nothing to do: the next signal tries again.
	}
}

/** SIGINT, SIGTERM and SIGHUP close the main window, as the user's click would. */
void watchSignals(QApplication& app, nox::MainWindow*& window) {
	if(::socketpair(AF_UNIX, SOCK_STREAM, 0, signalPipe) != 0) {
		return;
	}
	struct sigaction action;
	action.sa_handler = onSignal;
	sigemptyset(&action.sa_mask);
	action.sa_flags = SA_RESTART;
	for(const int number: { SIGINT, SIGTERM, SIGHUP }) {
		sigaction(number, &action, nullptr);
	}
	auto* notifier = new QSocketNotifier(signalPipe[1], QSocketNotifier::Read, &app);
	QObject::connect(notifier, &QSocketNotifier::activated, &app, [&app, &window] {
		char byte;
		if(::read(signalPipe[1], &byte, 1) < 0) {
			return;
		}
		if(window) {
			window->close();
		} else {
			app.quit();
		}
	});
}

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
	if(nick.isEmpty()) {
		nick = QStringLiteral("nox-%1").arg(QRandomGenerator::global()->bounded(1000, 10000));
	}
	// What NMDC hubs cannot carry in a nick.
	nick.remove(QRegularExpression(QStringLiteral("[$|<>\\s]")));
	settings->set(dcpp::SettingsManager::NICK, nox::ss(nick));
}

QPixmap splashPicture() {
	QPixmap pixmap(420, 130);
	pixmap.fill(QColor(0x22, 0x28, 0x30));
	QPainter painter(&pixmap);
	painter.setPen(QColor(0xe8, 0xec, 0xf0));
	QFont font = painter.font();
	font.setPointSize(26);
	font.setBold(true);
	painter.setFont(font);
	painter.drawText(QRect(0, 14, pixmap.width(), 60), Qt::AlignCenter, QStringLiteral("NoxDC++"));
	return pixmap;
}

} // namespace

int main(int argc, char** argv) {
	QApplication app(argc, argv);
	QApplication::setApplicationName(QStringLiteral("NoxDC++"));
	// The program ends when its main window is closed (it asks for that), not when the last window is hidden: the main
	// window sits in the tray while a message box could come and go.
	app.setQuitOnLastWindowClosed(false);
	QApplication::setApplicationDisplayName(QStringLiteral("NoxDC++"));
	QApplication::setApplicationVersion(nox::qs(dcpp::versionString));
	QGuiApplication::setDesktopFileName(QStringLiteral("noxdcpp"));

	QCommandLineParser parser;
	parser.setApplicationDescription(QApplication::translate("main", "NoxDC++, the desktop interface for Linux."));
	parser.addHelpOption();
	parser.addVersionOption();
	const QCommandLineOption config({ QStringLiteral("c"), QStringLiteral("config") },
		QApplication::translate("main", "Use this profile folder (default: ~/.noxdc++)."), QStringLiteral("folder"));
	const QCommandLineOption downloads(QStringLiteral("downloads"),
		QApplication::translate("main", "Where downloads go when the profile does not say."), QStringLiteral("folder"));
	const QCommandLineOption nickOption(QStringLiteral("nick"),
		QApplication::translate("main", "Use this nick (saved in the profile; asked for at the first start)."), QStringLiteral("name"));
	const QCommandLineOption passive(QStringLiteral("passive"),
		QApplication::translate("main", "Do not listen for connections or ask the router to open ports during this run."));
	const QCommandLineOption connectTo(QStringLiteral("connect"),
		QApplication::translate("main", "Open this hub as well (can be given more than once)."), QStringLiteral("address"));
	parser.addPositionalArgument(QStringLiteral("link"),
		QApplication::translate("main", "A magnet link or the address of a hub (adc://, adcs://, dchub://, nmdcs://) to open."), QStringLiteral("[link...]"));
	parser.addOption(config);
	parser.addOption(downloads);
	parser.addOption(nickOption);
	parser.addOption(passive);
	parser.addOption(connectTo);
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
	const QCommandLineOption smokeShot(QStringLiteral("smoke-shot"), QString(), QStringLiteral("file"));
	const QCommandLineOption smokeShotExtra(QStringLiteral("smoke-shot-extra"), QString(), QStringLiteral("prefix"));
	const QCommandLineOption smokeReport(QStringLiteral("smoke-report"), QString(), QStringLiteral("file"));
	const QCommandLineOption smokeTimeout(QStringLiteral("smoke-timeout"), QString(), QStringLiteral("seconds"), QStringLiteral("30"));
	const QCommandLineOption smokeSettings(QStringLiteral("smoke-settings"), QString(), QStringLiteral("folder"));
	const QCommandLineOption smokeFrames(QStringLiteral("smoke-frames"), QString(), QStringLiteral("folder"));
	const QCommandLineOption smokeHubList(QStringLiteral("smoke-hublist"), QString(), QStringLiteral("url"));
	const QCommandLineOption smokeWindows(QStringLiteral("smoke-windows"), QString(), QStringLiteral("windows"));
	const QCommandLineOption smokeFramesHub(QStringLiteral("smoke-frames-hub"), QString(), QStringLiteral("address"));
	for(const auto* option: { &smokeHub, &smokeSettings, &smokeFrames, &smokeHubList, &smokeFramesHub, &smokeWindows, &smokeSay, &smokePm, &smokePeer, &smokeMenu, &smokeDirect, &smokeExpect, &smokeReply, &smokeType, &smokeLinger, &smokeUsers, &smokeList, &smokeListBrowse, &smokeListPick, &smokeListGet, &smokeListTo, &smokeListSize, &smokeShot, &smokeShotExtra, &smokeReport, &smokeTimeout }) {
		parser.addOption(*option);
	}
	parser.process(app);

	// The links that the desktop hands to the program. The copy that uses this profile folder takes them when there is one;
	// then this one has nothing more to do (it is the Windows program's way, too).
	QStringList links;
	for(const auto& argument: parser.positionalArguments()) {
		if(nox::MainWindow::isLink(argument)) {
			links << argument;
		} else {
			std::fprintf(stderr, "nox-qt: %s is not a link to a hub or a magnet link; ignored\n", qPrintable(argument));
		}
	}
	const bool testing = parser.isSet(smokeHub) || parser.isSet(smokeSettings) || parser.isSet(smokeFrames);
	if(!testing) {
		const auto profileFolder = parser.value(config).isEmpty() ? QDir::homePath() + QStringLiteral("/.noxdc++") : parser.value(config);
		if(nox::SingleInstance::handOver(profileFolder, links, parser.values(connectTo))) {
			return 0;
		}
	}

	nox::CoreHost core;
	nox::CoreOptions coreOptions;
	coreOptions.config = parser.value(config);
	coreOptions.downloads = parser.value(downloads);
	coreOptions.passive = parser.isSet(passive);

	QString error;
	{
		QSplashScreen splash(splashPicture());
		const bool visible = QGuiApplication::platformName() != QStringLiteral("offscreen");
		const auto say = [&splash, visible](const QString& text) {
			if(visible) {
				splash.showMessage(text, Qt::AlignBottom | Qt::AlignHCenter, QColor(0xe8, 0xec, 0xf0));
			}
			QApplication::processEvents();
		};
		if(visible) {
			splash.show();
		}
		say(QStringLiteral("NoxDC++"));
		const bool started = core.start(coreOptions, error, [&say](const QString& step, int percent) {
			say(QStringLiteral("%1 (%2%)").arg(step).arg(percent));
		});
		if(!started) {
			std::fprintf(stderr, "nox-qt: %s\n", qPrintable(error));
			if(visible) {
				splash.hide();
				QMessageBox::critical(nullptr, QStringLiteral("NoxDC++"), error);
			}
			return 2;
		}
	}

	ensureNick(parser.value(nickOption), QGuiApplication::platformName() != QStringLiteral("offscreen"));
	nox::ensureUserMatching();

	nox::MainWindow* window = nullptr;
	watchSignals(app, window);
	window = new nox::MainWindow(&core);
	window->show();
	window->restoreWindows();
	for(const auto& address: parser.values(connectTo)) {
		window->openHub(address);
	}
	if(!links.isEmpty()) {
		window->openLinks(links);
	}

	// Copies that are started later hand their links to this one.
	auto single = std::make_unique<nox::SingleInstance>();
	if(!single->listen(core.configDir())) {
		std::fprintf(stderr, "nox-qt: links of copies started later cannot be taken (no local socket)\n");
	}
	QObject::connect(single.get(), &nox::SingleInstance::received, window, [&window](const QStringList& linkList, const QStringList& hubs) {
		if(!window) {
			return;
		}
		window->openLinks(linkList);
		for(const auto& address: hubs) {
			window->openHub(address);
		}
	});

	// For the self-test: windows to open, separated by commas (a frame id, "OwnList", or "Text:<file>").
	for(const auto& wanted: parser.value(smokeWindows).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
		if(wanted == QLatin1String("OwnList")) {
			window->openOwnList();
		} else if(wanted.startsWith(QLatin1String("Text:"))) {
			window->openText(wanted.mid(5), false);
		} else {
			window->openFrame(wanted);
		}
	}

	int settingsResult = -1;
	if(parser.isSet(smokeSettings)) {
		settingsResult = nox::runSettingsSmoke(window, parser.value(smokeSettings));
	}
	if(parser.isSet(smokeFrames)) {
		nox::FramesSmokeOptions frameOptions;
		frameOptions.hubList = parser.value(smokeHubList);
		frameOptions.hub = parser.value(smokeFramesHub);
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

	// The windows (and with them the hubs) go before the core does.
	single.reset();
	smoke.reset();
	delete window;
	window = nullptr;
	core.stop();
	return result;
}
