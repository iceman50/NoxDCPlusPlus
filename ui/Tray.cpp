/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Tray.h"

#include "settings/Icons.h"

#include <QDateTime>
#include <QMenu>
#include <QSystemTrayIcon>
#include <QTimer>

namespace nox {

namespace {

int pretended = -1;

/** How often the desktop is looked at. */
constexpr int checkIntervalMs = 2000;
/** A look this much later than the clock of the program says it should be is a sleep (or a hibernation) in between. */
constexpr qint64 sleepGapMs = 6000;
/** Looks to let pass after waking before the icon is made again: the panel of the desktop takes a moment to be back. */
constexpr int settleLooks = 2;
/** How long the desktop may have no tray before a window hidden for the icon is shown (the panel may be starting again). */
constexpr qint64 unreachableAfterMs = 20000;

} // namespace

bool Tray::available() {
	return pretended >= 0 ? pretended != 0 : QSystemTrayIcon::isSystemTrayAvailable();
}

void Tray::pretend(int state) {
	pretended = state;
}

Tray::Tray(QObject* parent) : QObject(parent) {
	normal = resIcon("DCPlusPlus");
	privateIcon = resIcon("TrayPM");
	trayMenu = new QMenu;
	connect(trayMenu, &QMenu::aboutToShow, this, &Tray::menuAboutToShow);
	makeIcon();
	hadTray = available();
	awake.start();
	lastWall = QDateTime::currentMSecsSinceEpoch();
	watcher = new QTimer(this);
	connect(watcher, &QTimer::timeout, this, [this] { check(); });
	watcher->start(checkIntervalMs);
}

void Tray::makeIcon() {
	icon = new QSystemTrayIcon(privateMark ? privateIcon : normal, this);
	icon->setContextMenu(trayMenu);
	connect(icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
		if(reason == QSystemTrayIcon::Trigger) {
			Q_EMIT clicked();
		} else if(reason == QSystemTrayIcon::DoubleClick) {
			Q_EMIT doubleClicked();
		}
	});
	connect(icon, &QSystemTrayIcon::messageClicked, this, [this] {
		if(onMessageClicked) {
			const auto action = std::move(onMessageClicked);
			onMessageClicked = nullptr;
			action();
		}
	});
}

Tray::~Tray() {
	icon->hide();
	delete trayMenu;
}

void Tray::setVisible(bool visible) {
	// What is asked for is kept, also while the desktop has no tray: the icon is shown when one is there.
	wanted = visible;
	if(!visible) {
		missingMs = 0;
		reportedMissing = false;
		settling = 0;
	}
	if(visible && !available()) {
		return;
	}
	icon->setVisible(visible);
}

void Tray::rebuild() {
	// The old icon goes first (it takes its entry in the panel with it), then the new one is made as the old was.
	const auto tip = icon->toolTip();
	delete icon;
	makeIcon();
	icon->setToolTip(tip);
	++rebuildCount;
	if(wanted && available()) {
		icon->setVisible(true);
	}
}

void Tray::check(qint64 slept) {
	// The clock of the program stops while the computer sleeps and the one of the wall does not: the difference is a sleep.
	const auto wall = QDateTime::currentMSecsSinceEpoch() + slept;
	const auto running = awake.elapsed();
	const bool woke = (wall - lastWall) - (running - lastAwake) > sleepGapMs;
	lastWall = wall;
	lastAwake = running;
	if(woke) {
		settling = settleLooks;
	}

	const bool has = available();
	if(wanted) {
		if(has && (!hadTray || (settling > 0 && --settling == 0))) {
			// A tray came (the panel was started again, or it was not there yet at the start), or the computer woke up
			// some looks ago: what the desktop had of the icon may be gone, so the icon is made again.
			rebuild();
		}
		if(has) {
			missingMs = 0;
			reportedMissing = false;
		} else {
			missingMs += checkIntervalMs;
			if(missingMs >= unreachableAfterMs && !reportedMissing) {
				reportedMissing = true;
				Q_EMIT unreachable();
			}
		}
	} else {
		settling = 0;
	}
	hadTray = has;
}

bool Tray::isVisible() const {
	return icon->isVisible();
}

void Tray::setToolTip(const QString& text) {
	icon->setToolTip(text);
}

QString Tray::toolTip() const {
	return icon->toolTip();
}

void Tray::markPrivate() {
	if(!privateMark && icon->isVisible()) {
		icon->setIcon(privateIcon);
		privateMark = true;
	}
}

void Tray::clearPrivate() {
	if(privateMark) {
		icon->setIcon(normal);
		privateMark = false;
	}
}

void Tray::message(const QString& title, const QString& text, const std::function<void ()>& clicked, const QIcon& balloonIcon) {
	onMessageClicked = clicked;
	// A balloon needs an icon that is there (the one that is hidden while the window is shown is made visible for it).
	if(!icon->isVisible()) {
		icon->show();
		QTimer::singleShot(10000, this, [this] { Q_EMIT balloonDone(); });
	}
	icon->showMessage(title, text, balloonIcon, 5000);
}

} // namespace nox
