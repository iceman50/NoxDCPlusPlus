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

#include <QMenu>
#include <QSystemTrayIcon>
#include <QTimer>

namespace nox {

namespace {

int pretended = -1;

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
	icon = new QSystemTrayIcon(normal, this);
	trayMenu = new QMenu;
	connect(trayMenu, &QMenu::aboutToShow, this, &Tray::menuAboutToShow);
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
	if(visible && !available()) {
		return;
	}
	icon->setVisible(visible);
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
