/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The public hub lists (win32/frames/hublist/PublicHubsFrame): the hubs of the list that is chosen, with a filter,
// and the lists that are configured.

#pragma once

#include "Frame.h"

#include <QVector>

class QComboBox;
class QPlainTextEdit;
class QPushButton;
class QSortFilterProxyModel;
class QTreeView;

namespace nox {

class StatusCell;
class StatusMessage;

class FavoriteEvents;
class ListFilter;
class PublicHubsModel;

class PublicHubsFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	PublicHubsFrame(FavoriteEvents* events, QWidget* parent = nullptr);
	~PublicHubsFrame() override;

	/** What the status line says (for the self-test). */
	QString statusText() const;
	int visibleHubs() const;
	QTreeView* view() const { return table; }
	ListFilter* listFilter() const { return filter; }

Q_SIGNALS:
	void openRequested(const QStringList& urls);

public Q_SLOTS:
	void connectSelected();
	void addToFavorites();
	void refreshList();
	void configure();

private:
	void load();
	void updateList();
	void updateDropDown();
	void updateStatus();
	void listChosen();
	void finished(const QString& text, bool success, bool retryCached);
	void contextMenu(const QPoint& position);

	PublicHubsModel* model;
	QSortFilterProxyModel* proxy;
	QTreeView* table;
	QPlainTextEdit* blacklist;
	ListFilter* filter;
	QComboBox* lists;
	QPushButton *configureButton, *refreshButton;
	QWidget* listsBox;
	StatusMessage* statusLabel;
	StatusCell *hubsLabel, *usersLabel;
	bool downloading = false;
};

} // namespace nox
