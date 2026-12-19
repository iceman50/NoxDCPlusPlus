/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The icon of the program in the tray of the desktop (the Windows program's notification area icon): shown always
// or while the window is minimized, with the speeds as its tip, a menu, a click to hide and show the window, and the
// balloons of the notifications.

#pragma once

#include <functional>

#include <QIcon>
#include <QObject>
#include <QString>

class QMenu;
class QSystemTrayIcon;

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

Q_SIGNALS:
	/** A click on the icon: hide the window when it is shown, show it when it is hidden. */
	void clicked();
	/** A double click: show the window. */
	void doubleClicked();
	/** The menu is about to be shown. */
	void menuAboutToShow();
	/** A balloon was shown a while ago, with an icon that was hidden: the window may hide it again. */
	void balloonDone();

private:
	QSystemTrayIcon* icon;
	QMenu* trayMenu;
	QIcon normal, privateIcon;
	bool privateMark = false;
	std::function<void ()> onMessageClicked;
};

} // namespace nox
