/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The users of one hub, for a table. Rows are looked up by the hub's session id; sorting and filtering are the
// view's (UserProxy), so the order in here is the order of arrival. A user the hub marks as hidden (a bot that
// does not want to be seen) is known here, so that a nick can be found and a message sent, but is not counted and
// the proxy leaves it out of the list.

#pragma once

#include "HubTypes.h"
#include "frames/ListFilter.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QIcon>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QVector>

#include <algorithm>
#include <limits>

namespace nox {

class UserModel : public QAbstractTableModel {
	Q_OBJECT

public:
	/** The columns of the Windows hub window, in its order (the saved order and widths mean the same in both programs). */
	enum Column { Nick, Shared, Description, Tag, Connection, Ip, Country, Email, Cid, ColumnCount };
	/** The value to sort by (the text of a column is not always what orders it, such as a size). */
	enum { SortRole = Qt::UserRole + 1, RowRole };

	explicit UserModel(QObject* parent = nullptr);

	/** Applies what the hub reported, in order. */
	void apply(const QVector<UserOp>& operations);
	void clear();

	/** The user with this CID (a user is known by it: the SID of a user of an NMDC hub is always 0). */
	const UserRow* find(const QString& cid) const;
	/** The user of a row of the model (not of a view that sorts or filters it); null for a row that is not there. */
	const UserRow* at(int row) const { return row >= 0 && row < rows.size() ? &rows[row] : nullptr; }
	/** The first user with this nick, or null. */
	const UserRow* findByNick(const QString& nick) const;
	/** The total of what the users that are listed share. */
	qint64 totalShared() const { return static_cast<qint64>(std::min<quint64>(total, std::numeric_limits<qint64>::max())); }
	/** The users that are listed (not the hidden ones). */
	int userCount() const { return visible; }

	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex& modelIndex, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

	/** "1.50 GiB". */
	static QString sizeText(qint64 bytes);
	/** The icon of a user in the list. */
	static QIcon iconOf(const UserRow& row);

private:
	void upsert(const UserRow& row);
	/** Takes these users out. */
	void remove(const QSet<QString>& cids);
	/** The row of a user, or -1. */
	int rowOf(const QString& cid) const;

	QVector<UserRow> rows;
	QHash<QString, int> byId;
	/** (What a user claims to share can be any number: the sum starts over from zero, and comes back, when it is too large.) */
	quint64 total = 0;
	int visible = 0;
};

/** What the older Windows program's user list does: the operators come before the other users when the list is sorted by
nick (and the favorite users after them, when the setting says so), the hidden users are not shown, and a user has to
pass the filter. */
class UserProxy : public QSortFilterProxyModel {
	Q_OBJECT

public:
	using QSortFilterProxyModel::QSortFilterProxyModel;

	/** The filter the list follows from now on. */
	void setFilter(ListFilter* filter);
	/** The columns as the filter names them, and which of them are numbers. */
	static QStringList filterColumns();
	static QVector<bool> filterNumbers();

protected:
	bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;
	bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
	ListFilter* filter = nullptr;
	ListFilter::Preparation preparation;
};

} // namespace nox
