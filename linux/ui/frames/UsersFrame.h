/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The users the program knows (win32/frames/users/UsersFrame): the favorite users, those that are online, and those
// with something queued either way, in a list with a filter; beside it the details of the user that is selected: what
// each hub says, what the user's client said when it connected, and what is waiting between you.

#pragma once

#include "Frame.h"
#include "UserDetails.h"

#include <memory>

#include <QList>
#include <QVector>

#include <dcpp/forward.h>

class QCheckBox;
class QSortFilterProxyModel;
class QSplitter;
class QTimer;
class QTreeView;
class QTreeWidget;

namespace nox {

class InfoTree;
class ListFilter;
struct UsersEntry;
class UsersModel;
class WorkQueue;

class UsersFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	explicit UsersFrame(QWidget* parent = nullptr);
	~UsersFrame() override;

	QTreeView* view() const { return table; }
	/** The list of the details of the user that is selected. */
	QTreeWidget* details() const;
	ListFilter* listFilter() const { return filter; }
	QSplitter* splitterOf() const { return splitter; }
	/** The check boxes of the filter: "online", "favorite", "queue" and "waiting". */
	QCheckBox* filterBox(const QString& name) const;
	/** The users in the list, and the CID of one of them (in base 32). */
	int userCount() const;
	QString cidAt(int row) const;
	/** The text of a cell of the list. */
	QString cellText(int row, int column) const;
	/** Selects the user in the list; false when the list does not show the user. */
	bool selectUser(const QString& cid);
	/** What the list of details says when it has no rows. */
	QString detailsEmptyText() const { return infoEmpty; }
	/** The details of the user that is selected, as text a line each. */
	QString detailsText() const;
	/** Looks at the user that is selected once more, as the timer of the window does. */
	void refreshDetails();
	/** The menu of the right button for the users that are selected (the caller deletes it). */
	QMenu* createMenu();
	/** Asks for a description of the user that is selected, as Enter does. */
	void editDescription();
	/** Removes the users that are selected from the favorites, as Delete does (after asking, when the setting says). */
	void removeSelected();

Q_SIGNALS:
	void privateChatRequested(const QString& cid, const QString& hub, const QString& nick);
	/** "Connect to hub" for the favorite users that are selected. */
	void hubsRequested(const QStringList& urls);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	class Listener;
	friend class Listener;

	typedef dcpp::UserPtr UserPtr;

	/** One row of the list of details: a line of the details, or the part of a value that did not fit in the row before. */
	struct InfoRow {
		int line;
		QString label;
		QString value;
	};

	void addUser(const UserPtr& user);
	void updateUser(const UserPtr& user);
	void updateList();
	bool matches(UsersEntry& entry);
	bool show(const UserPtr& user, bool any) const;
	QVector<UsersEntry*> selectedEntries() const;
	void contextMenu(const QPoint& at);
	void clicked(const QModelIndex& index);
	void fillInfo(bool sameUser, bool keepSelection);
	void layoutInfo();
	/** The width the details are laid out for: that of the list with a scroll bar, whether it shows one or not. */
	int infoWidth() const;
	int infoLabelWidth(int width) const;
	QStringList wrapValue(const QString& value, int width) const;
	void copyInfo(bool all);
	void infoMenu(const QPoint& at);
	void saveState();

	UsersModel* model;
	QSortFilterProxyModel* proxy;
	QTreeView* table;
	QSplitter* splitter;
	InfoTree* info;
	ListFilter* filter;
	QCheckBox *onlineBox, *favoriteBox, *queueBox, *waitingBox;
	QTimer* timer;
	/** Lays the details out for a new size of the list, once the resize is over. */
	QTimer* layoutTimer;
	struct Data;
	std::unique_ptr<Data> data;
	/** From the threads of the core to the one of the window. */
	WorkQueue* queue;
	std::unique_ptr<Listener> listener;

	/** The user the details show (by CID), what is known of them, and the rows that makes. */
	QString infoCid;
	userdetails::Lines infoLines;
	QVector<InfoRow> infoRows;
	/** The width the values were wrapped to. */
	int infoWrapWidth = 0;
	QString infoEmpty;
};

} // namespace nox
