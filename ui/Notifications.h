/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the program tells when something happens (the older Windows program's Notifications): a sound and a balloon of
// the desktop, as the "Notifications" page of the settings says for each event.

#pragma once

#include <functional>

#include <QString>

class QIcon;
class QObject;

namespace nox {

class DesktopNotifier;

namespace notifications {

enum Type {
	FinishedDownload,
	FinishedList,
	MainChat,
	PrivateMessage,
	PrivateWindow
};

/** Plays a sound for a notification: "beep" is the system's beep, anything else is a sound file. */
void playSound(const QString& sound);

/** What to do with a balloon: the title, the text, what to do when it is clicked (may be empty), and the name of its icon. */
typedef std::function<void (const QString& title, const QString& text, const std::function<void ()>& clicked, const char* icon)> Balloon;

/** The window sets who shows balloons, and how to tell that the program is in the background (a balloon of the kind
"only in the background" is not shown while it is in the front). */
void setBalloon(Balloon balloon, std::function<bool ()> inForeground);

#ifndef _WIN32
/** The notifications of the desktop; null when the program does not use them (in the self-test). */
void setDesktop(DesktopNotifier* notifier);
DesktopNotifier* desktop();
#endif
/** From now on the notifications are those of the desktop, where that has any besides the balloons of the icon in the tray (Windows
makes its notifications out of those). `owner` is what they end with. */
void useDesktop(QObject* owner);
/** Shows a notification of the desktop: `clicked` is what a click on it does, `failed` what happens when the desktop shows none
(both are called later, never from here). False when the program does not use them: then the balloon of the tray is the way. */
bool showOnDesktop(const QString& title, const QString& text, const QIcon& icon, const std::function<void ()>& clicked,
	const std::function<void ()>& failed);

/** An event happened: plays its sound and shows its balloon, as the settings say. `clicked` is what a click on the
balloon does (the window it is about). */
void notify(Type type, const QString& text, const std::function<void ()>& clicked = nullptr);

/** The title of the balloon of an event. */
QString title(Type type);

} // namespace notifications
} // namespace nox
