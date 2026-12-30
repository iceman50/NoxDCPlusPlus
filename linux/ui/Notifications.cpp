/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Notifications.h"

#include "Core.h"
#include "Convert.h"
#include "DesktopNotifier.h"

#include <QApplication>
#include <QCoreApplication>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>

#include <dcpp/settings/SettingsManager.h>

namespace nox {
namespace notifications {

namespace {

// The same table as win32/Notifications.cpp.
struct Event {
	int sound;
	int balloon;
	const char* title;
	const char* icon;
};

const Event events[] = {
	{ dcpp::SettingsManager::SOUND_FINISHED_DL, dcpp::SettingsManager::BALLOON_FINISHED_DL, QT_TRANSLATE_NOOP("notifications", "Download finished"), "Download" },
	{ dcpp::SettingsManager::SOUND_FINISHED_FL, dcpp::SettingsManager::BALLOON_FINISHED_FL, QT_TRANSLATE_NOOP("notifications", "File list downloaded"), "Directory" },
	{ dcpp::SettingsManager::SOUND_MAIN_CHAT, dcpp::SettingsManager::BALLOON_MAIN_CHAT, QT_TRANSLATE_NOOP("notifications", "Main chat message received"), "Balloon" },
	{ dcpp::SettingsManager::SOUND_PM, dcpp::SettingsManager::BALLOON_PM, QT_TRANSLATE_NOOP("notifications", "Private message received"), "UserOn" },
	{ dcpp::SettingsManager::SOUND_PM_WINDOW, dcpp::SettingsManager::BALLOON_PM_WINDOW, QT_TRANSLATE_NOOP("notifications", "Private message window opened"), "UserOn" }
};

Balloon showBalloon;
std::function<bool ()> foreground;
QPointer<DesktopNotifier> desktopNotifier;

} // namespace

void playSound(const QString& sound) {
	if(sound == QLatin1String("beep")) {
		QApplication::beep();
		return;
	}

	// there is no sound API in Qt Widgets: hand the file to the player the system has
	for(const char* player : { "pw-play", "paplay", "aplay", "play" }) {
		const auto program = QStandardPaths::findExecutable(QString::fromLatin1(player));
		if(!program.isEmpty()) {
			QProcess::startDetached(program, { sound });
			return;
		}
	}
	QApplication::beep();
}

void setBalloon(Balloon balloon, std::function<bool ()> inForeground) {
	showBalloon = std::move(balloon);
	foreground = std::move(inForeground);
}

void setDesktop(DesktopNotifier* notifier) {
	desktopNotifier = notifier;
}

DesktopNotifier* desktop() {
	return desktopNotifier;
}

QString title(Type type) {
	return QCoreApplication::translate("notifications", events[type].title);
}

void notify(Type type, const QString& text, const std::function<void ()>& clicked) {
	const auto& event = events[type];
	auto* settings = dcpp::SettingsManager::getInstance();

	const auto sound = qs(settings->get(static_cast<dcpp::SettingsManager::StrSetting>(event.sound)));
	if(!sound.isEmpty()) {
		playSound(sound);
	}

	const int when = settings->get(static_cast<dcpp::SettingsManager::IntSetting>(event.balloon));
	if(when == dcpp::SettingsManager::BALLOON_ALWAYS || (when == dcpp::SettingsManager::BALLOON_BACKGROUND && !(foreground && foreground()))) {
		if(showBalloon) {
			showBalloon(title(type), text, clicked, event.icon);
		}
	}
}

} // namespace notifications
} // namespace nox
