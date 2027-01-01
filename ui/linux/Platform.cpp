/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Platform.h"

#include "MainWindow.h"

#include <csignal>
#include <cstdio>

#include <sys/socket.h>
#include <unistd.h>

#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QScreen>
#include <QSocketNotifier>
#include <QThread>
#include <QTimer>

namespace nox::platform {

namespace {

int signalPipe[2] = { -1, -1 };

void onSignal(int) {
	const char byte = 1;
	if(::write(signalPipe[0], &byte, 1) < 0) {
		// Nothing to do: the next signal tries again.
	}
}

/** SIGINT, SIGTERM and SIGHUP close the main window, as the user's click would. */
void watchSignals(QApplication& app, MainWindow*& window) {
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
			// A signal says to end, not to ask.
			window->closeNow();
		} else {
			app.quit();
		}
	});
}

/** The main window while there is one, for `onMessage`. */
MainWindow* const* mainWindow = nullptr;
QtMessageHandler messagesBefore = nullptr;

/** Some desktops end without a word to the programs, and one that crashes does, too. All there is then is that Qt cannot reach the
desktop anymore: it says so, and ends the program at once. So this is the moment to save. */
void onMessage(QtMsgType type, const QMessageLogContext& context, const QString& text) {
	messagesBefore(type, context, text);
	const bool wayland = text.startsWith(QStringLiteral("The Wayland connection "));
	const bool x11 = text.startsWith(QStringLiteral("The X11 connection broke"));
	if((!wayland && !x11) || !mainWindow || !*mainWindow || QThread::currentThread() != qApp->thread()) {
		return;
	}
	(*mainWindow)->sessionEnds();
	if(x11) {
		// Qt would end the program by way of the destructors of everything, under the threads of the core that still run.
		std::fflush(nullptr);
		::_exit(1);
	}
}

/** Whether the only screen is the one WSLg makes up until its connection to the Windows desktop is there. */
bool placeholderScreen() {
	const auto screens = QGuiApplication::screens();
	return screens.size() == 1 && screens.front()->manufacturer() == QStringLiteral("weston") && screens.front()->model() == QStringLiteral("rdp")
		&& screens.front()->geometry().size() == QSize(640, 480);
}

} // namespace

std::optional<int> start(int&, char**&) {
	return std::nullopt;
}

QStringList arguments() {
	return QCoreApplication::arguments().mid(1);
}

QString description() {
	return QApplication::translate("main", "NoxDC++, the desktop interface for Linux.");
}

QString profileHelp() {
	return QApplication::translate("main", "Use this profile folder (default: ~/.noxdc++).");
}

QString defaultProfile() {
	return QDir::homePath() + QStringLiteral("/.noxdc++");
}

/** Under WSL the first program that is started also starts WSLg, which connects to the Windows desktop a few seconds later. A
window that comes up while it connects is never shown there, and the program runs without one. So no window is opened until
the real screen has taken the place of the 640x480 one; when that does not happen, the program goes on as it is. */
void waitForDesktop() {
	if(!QGuiApplication::platformName().startsWith(QStringLiteral("wayland")) || !placeholderScreen()) {
		return;
	}
	QEventLoop loop;
	QTimer look;
	QObject::connect(&look, &QTimer::timeout, &loop, [&loop, &look] {
		if(!placeholderScreen()) {
			// The screen comes in the middle of the connecting: a window 30 ms later was lost all the same.
			look.stop();
			QTimer::singleShot(500, &loop, &QEventLoop::quit);
		}
	});
	look.start(50);
	QTimer::singleShot(15000, &loop, [&loop, &look] {
		if(!look.isActive()) {
			return;
		}
		std::fprintf(stderr, "noxdcpp: the Windows desktop did not connect to WSLg; the window may not be shown\n");
		loop.quit();
	});
	loop.exec();
}

void watch(QApplication& app, MainWindow*& window) {
	watchSignals(app, window);
	mainWindow = &window;
	messagesBefore = qInstallMessageHandler(onMessage);
}

// (The desktops have themes for this, which the palette of the platform has.)
std::optional<QPalette> contrastColors() { return std::nullopt; }
void watchContrast(QObject*, const std::function<void ()>&) { }
void pretendContrast(bool) { }

void hideContents(const QWidget*, bool) {
	// (What a desktop shows of a window is up to it: no program can say anything of that here. The panel of the lock is in its place.)
}

qint64 unusedFor() {
	// (Each desktop tells it in another way, and Wayland not at all: what counts is the use of this program.)
	return -1;
}

} // namespace nox::platform
