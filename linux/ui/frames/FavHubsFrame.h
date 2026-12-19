/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The favorite hubs (win32/frames/favorites/FavHubsFrame): the list in the order the core keeps it, by group, with
// connect, new, properties, move up and down, remove, and groups.

#pragma once

#include "Frame.h"

#include <QStringList>
#include <QVector>

class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace nox {

class FavoriteEvents;

class FavHubsFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	FavHubsFrame(FavoriteEvents* events, QWidget* parent = nullptr);
	~FavHubsFrame() override;

	/** The hubs of the list as the addresses of their rows, in the order shown (for the self-test). */
	QStringList servers() const;
	QTreeWidget* tree() const { return hubs; }

Q_SIGNALS:
	/** The user wants these hubs opened. */
	void openRequested(const QStringList& urls);

public Q_SLOTS:
	void openSelected();
	void add();
	void properties();
	void move(bool up);
	void removeSelected();
	void manageGroups();
	void moveToGroup(const QString& group);

private:
	enum Column { Status, Name, Description, Nick, Password, Server, UserDescription, Group, ColumnCount };

	void fill();
	void refresh();
	void updateStatus();
	void updateButtons();
	QStringList selectedServers() const;
	QStringList groupNames() const;
	void fillGroupMenu(QMenu* menu);
	void contextMenu(const QPoint& position);
	void reselect(const QStringList& selected);
	bool eventFilter(QObject* watched, QEvent* event) override;

	QTreeWidget* hubs;
	QPushButton *connectButton, *propertiesButton, *upButton, *downButton, *removeButton, *groupButton;
};

} // namespace nox
