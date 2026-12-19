/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The base of the windows that are a tab of their own (the "frames" of the Windows program): favorite hubs, public
// hubs, the queue, searches and so on. The main window shows them as tabs and deletes them when their tab is closed;
// a frame keeps its own state (columns, sort) when it is deleted.

#pragma once

#include <QIcon>
#include <QString>
#include <QWidget>

class QAbstractItemView;
class QMenu;
class QModelIndex;

namespace nox {

class Frame : public QWidget {
	Q_OBJECT

public:
	explicit Frame(const QString& id, QWidget* parent = nullptr);

	/** The name a frame that exists once is found by ("FavHubs", ...). */
	QString frameId() const { return id; }
	QString title() const { return titleText; }
	QIcon icon() const { return iconValue; }
	/** The help page of the frame (IDH_...). */
	const char* helpId() const { return help; }

Q_SIGNALS:
	void titleChanged();
	/** The frame has something to say in the status bar of the window. */
	void statusMessage(const QString& text);
	/** Something new came to the frame: its tab is marked (when the "Tabs" setting `boldSetting`, a
	dcpp::SettingsManager::BoolSetting, is on and the tab is not in front). */
	void dirty(int boldSetting);

protected:
	void setTitle(const QString& text);
	void setIcon(const QIcon& icon) { iconValue = icon; }
	void setHelpId(const char* id) { help = id; }
	void markDirty(int boldSetting) { Q_EMIT dirty(boldSetting); }

private:
	QString id;
	QString titleText;
	QIcon iconValue;
	const char* help = nullptr;
};

/** The "Copy" submenu of a list: a column of the selected rows, or all the columns of them. */
void addCopyMenu(QMenu* menu, QAbstractItemView* view);

/** "Connected", "Disconnected" or nothing for a hub that is not open, and the icon that goes with it. */
struct HubStatus {
	QString text;
	QIcon icon;
};
HubStatus hubStatus(const QString& url);

} // namespace nox
