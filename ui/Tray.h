/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The icon of the program in the tray of the desktop (the older Windows program's notification area icon): shown always
// or while the window is minimized, with the speeds as its tip, a menu, a click to hide and show the window, and the
// balloons of the notifications. It also looks after the icon: a desktop forgets it when the computer sleeps or hibernates
// (or when its panel is started again), and a desktop may have no tray yet when the program starts, so the icon is made
// again when the computer wakes and when a tray appears, and the window is told when there has been none for long.

#pragma once

#include <functional>

#include <QElapsedTimer>
#include <QIcon>
#include <QObject>
#include <QString>

class QMenu;
class QSystemTrayIcon;
class QTimer;

namespace nox {

class Tray : public QObject {
	Q_OBJECT

public:
	explicit Tray(QObject* parent = nullptr);
	~Tray() override;

	/** Whether the desktop has a tray to put the icon in. (Without one, the window is never hidden for it.) */
	static bool available();
	/** For the self-test: pretends the desktop has (1) or has not (0) a tray, or goes back to what it has (-1). */
	static void pretend(int state);

	void setVisible(bool visible);
	bool isVisible() const;
	/** The tip: what is shown when the mouse rests on the icon. */
	void setToolTip(const QString& text);
	QString toolTip() const;

	/** The icon says that a private message came; it goes back to the normal one with clearPrivate(). */
	void markPrivate();
	void clearPrivate();
	bool hasPrivateMark() const { return privateMark; }

	/** Shows a balloon. `clicked` is called when it is clicked. */
	void message(const QString& title, const QString& text, const std::function<void ()>& clicked, const QIcon& icon);

	/** The menu of the right button: the window fills it when it is about to be shown. */
	QMenu* menu() const { return trayMenu; }

	/** One look at the desktop, as the timer takes every two seconds. `slept` is time that passed without the program
	 * running (the self-test says that the computer slept); the real clocks give the time that did. */
	void check(qint64 slept = 0);
	/** How many times the icon was made again, after a wake-up or when a tray appeared (for the self-test). */
	int rebuilds() const { return rebuildCount; }
	/** Whether the icon is wanted but the desktop has had no tray to show it in. */
	bool isMissing() const { return wanted && missingMs > 0; }

Q_SIGNALS:
	/** A click on the icon: hide the window when it is shown, show it when it is hidden. */
	void clicked();
	/** A double click: show the window. */
	void doubleClicked();
	/** The menu is about to be shown. */
	void menuAboutToShow();
	/** A balloon was shown a while ago, with an icon that was hidden: the window may hide it again. */
	void balloonDone();
	/** The icon is wanted and the desktop has had no tray for a good while: a window that was hidden for the icon has
	 * nothing to bring it back, so it should be shown. */
	void unreachable();

private:
	void makeIcon();
	/** Takes the icon away and makes it again, as the desktop wants it after it forgot it. */
	void rebuild();

	QSystemTrayIcon* icon = nullptr;
	QMenu* trayMenu;
	QIcon normal, privateIcon;
	bool privateMark = false;
	std::function<void ()> onMessageClicked;

	/** What the window asked for last (the icon is shown when the desktop can). */
	bool wanted = false;
	QTimer* watcher;
	QElapsedTimer awake;
	qint64 lastWall = 0, lastAwake = 0;
	bool hadTray = false;
	/** Looks still to pass before the icon is made again after a wake-up (the panel needs a moment to be back). */
	int settling = 0;
	/** How long the desktop has had no tray while the icon is wanted. */
	qint64 missingMs = 0;
	bool reportedMissing = false;
	int rebuildCount = 0;
};

} // namespace nox
