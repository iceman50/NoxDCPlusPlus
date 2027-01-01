/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "UserModel.h"

#include "Convert.h"
#include "Core.h"
#include "UserMenu.h"
#include "UserStyle.h"
#include "settings/Icons.h"

#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QPalette>

#include <algorithm>
#include <functional>

#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

UserModel::UserModel(QObject* parent) : QAbstractTableModel(parent) { }

void UserModel::apply(const QVector<UserOp>& operations) {
	// Users that are new go in as one block, and the ones that left are taken out together: thousands of them can come or go at
	// once. Only when one user does both, the first is done before it goes on.
	QVector<UserRow> fresh;
	QHash<QString, int> freshIndex;
	QSet<QString> gone;
	const auto flush = [&] {
		if(fresh.isEmpty()) {
			return;
		}
		beginInsertRows(QModelIndex(), static_cast<int>(rows.size()), static_cast<int>(rows.size() + fresh.size() - 1));
		for(const auto& row: fresh) {
			byId.insert(row.cid, static_cast<int>(rows.size()));
			if(!row.hidden) {
				total += static_cast<quint64>(row.shared);
				++visible;
			}
			rows.push_back(row);
		}
		endInsertRows();
		fresh.clear();
		freshIndex.clear();
	};
	const auto takeOut = [&] {
		remove(gone);
		gone.clear();
	};

	for(const auto& op: operations) {
		switch(op.kind) {
		case UserOp::Upsert: {
			if(gone.contains(op.row.cid)) {
				takeOut();
			}
			const auto inFresh = freshIndex.constFind(op.row.cid);
			if(inFresh != freshIndex.constEnd()) {
				fresh[inFresh.value()] = op.row;
			} else if(byId.contains(op.row.cid)) {
				upsert(op.row);
			} else {
				freshIndex.insert(op.row.cid, static_cast<int>(fresh.size()));
				fresh.push_back(op.row);
			}
			break;
		}
		case UserOp::Remove:
			if(freshIndex.contains(op.row.cid)) {
				flush();
			}
			gone.insert(op.row.cid);
			break;
		case UserOp::Clear:
			gone.clear();
			flush();
			clear();
			break;
		}
	}
	takeOut();
	flush();
}

void UserModel::clear() {
	if(rows.isEmpty()) {
		return;
	}
	beginResetModel();
	rows.clear();
	byId.clear();
	total = 0;
	visible = 0;
	endResetModel();
}

int UserModel::rowOf(const QString& cid) const {
	const auto it = byId.constFind(cid);
	if(it == byId.constEnd()) {
		return -1;
	}
	// (While users are taken out, the ones after them have moved up from the row that is noted here.)
	int at = std::min(it.value(), static_cast<int>(rows.size()) - 1);
	while(at >= 0 && rows[at].cid != cid) {
		--at;
	}
	return at;
}

const UserRow* UserModel::find(const QString& cid) const {
	const int at = rowOf(cid);
	return at < 0 ? nullptr : &rows[at];
}

const UserRow* UserModel::findByNick(const QString& nick) const {
	for(const auto& row: rows) {
		if(row.nick == nick) {
			return &row;
		}
	}
	return nullptr;
}

void UserModel::upsert(const UserRow& row) {
	const int at = rowOf(row.cid);
	if(at < 0) {
		return;
	}
	if(!rows[at].hidden) {
		total -= static_cast<quint64>(rows[at].shared);
		--visible;
	}
	if(!row.hidden) {
		total += static_cast<quint64>(row.shared);
		++visible;
	}
	rows[at] = row;
	Q_EMIT dataChanged(createIndex(at, 0), createIndex(at, ColumnCount - 1));
}

void UserModel::remove(const QSet<QString>& cids) {
	QVector<int> places;
	for(const auto& cid: cids) {
		if(const int at = rowOf(cid); at >= 0) {
			places.push_back(at);
		}
	}
	if(places.isEmpty()) {
		return;
	}
	// From the end, so that the rows before stay where they are, and neighbors together.
	std::sort(places.begin(), places.end(), std::greater<int>());
	for(int i = 0; i < places.size(); ++i) {
		const int last = places[i];
		while(i + 1 < places.size() && places[i + 1] == places[i] - 1) {
			++i;
		}
		const int first = places[i];
		beginRemoveRows(QModelIndex(), first, last);
		for(int at = first; at <= last; ++at) {
			if(!rows[at].hidden) {
				total -= static_cast<quint64>(rows[at].shared);
				--visible;
			}
			byId.remove(rows[at].cid);
		}
		rows.remove(first, last - first + 1);
		endRemoveRows();
	}
	for(int at = places.last(); at < rows.size(); ++at) {
		byId[rows[at].cid] = at;
	}
}

int UserModel::rowCount(const QModelIndex& parent) const {
	return parent.isValid() ? 0 : static_cast<int>(rows.size());
}

int UserModel::columnCount(const QModelIndex& parent) const {
	return parent.isValid() ? 0 : ColumnCount;
}

QIcon UserModel::iconOf(const UserRow& row) {
	return userIcon(row.bot, row.away, row.noConnect, row.noSlot, row.op);
}

QString UserModel::sizeText(qint64 bytes) {
	return qs(dcpp::Util::formatBytes(std::max<qint64>(bytes, 0)));
}

QVariant UserModel::data(const QModelIndex& modelIndex, int role) const {
	if(!modelIndex.isValid() || modelIndex.row() < 0 || modelIndex.row() >= rows.size()) {
		return QVariant();
	}
	const UserRow& row = rows[modelIndex.row()];
	const int column = modelIndex.column();

	switch(role) {
	case Qt::DisplayRole:
		switch(column) {
		case Nick: return row.nick;
		case Shared: return sizeText(row.shared);
		case Description: return row.description;
		case Tag: return row.tag;
		case Connection: return row.connection;
		case Ip: return row.ip;
		case Country: return row.country;
		case Email: return row.email;
		case Cid: return row.cid;
		}
		break;
	case SortRole:
		if(column == Shared) {
			return row.shared;
		}
		return data(modelIndex, Qt::DisplayRole);
	case RowRole:
		return row.sid;
	case Qt::TextAlignmentRole:
		if(column == Shared) {
			return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
		}
		break;
	case Qt::DecorationRole:
		// The icon of the user on the nick, the flag of their country on the IP, as in the Windows list.
		if(column == Nick) {
			return iconOf(row);
		}
		if(column == Ip && !row.countryCode.isEmpty() && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::GET_USER_COUNTRY)) {
			return flagIcon(row.countryCode);
		}
		break;
	case Qt::FontRole:
		// What the rules of the user matching say (the favorite users are in bold, for one).
		if(!row.font.isEmpty()) {
			return fontOfSetting(row.font);
		}
		break;
	case Qt::ForegroundRole:
		if(row.textColor >= 0) {
			return QColor::fromRgb(static_cast<QRgb>(row.textColor));
		}
		break;
	case Qt::BackgroundRole:
		if(row.bgColor >= 0) {
			return QColor::fromRgb(static_cast<QRgb>(row.bgColor));
		}
		break;
	case Qt::ToolTipRole:
		if(column == Nick) {
			return userInfoText(row, true);
		}
		break;
	}
	return QVariant();
}

QVariant UserModel::headerData(int section, Qt::Orientation orientation, int role) const {
	if(orientation != Qt::Horizontal) {
		return QVariant();
	}
	if(role == Qt::TextAlignmentRole) {
		return static_cast<int>((section == Shared ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
	}
	if(role != Qt::DisplayRole) {
		return QVariant();
	}
	switch(section) {
	case Nick: return tr("Nick");
	case Shared: return tr("Shared");
	case Description: return tr("Description");
	case Tag: return tr("Tag");
	case Connection: return tr("Connection");
	case Ip: return tr("IP");
	case Country: return tr("Country");
	case Email: return tr("E-mail");
	case Cid: return tr("CID");
	}
	return QVariant();
}

bool UserProxy::lessThan(const QModelIndex& left, const QModelIndex& right) const {
	if(left.column() == UserModel::Nick) {
		const auto* users = static_cast<const UserModel*>(sourceModel());
		const auto* a = users->at(left.row());
		const auto* b = users->at(right.row());
		if(a && b) {
			if(a->op != b->op) {
				return a->op;
			}
			if(a->favorite != b->favorite && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SORT_FAVUSERS_FIRST)) {
				return a->favorite;
			}
		}
	}
	return QSortFilterProxyModel::lessThan(left, right);
}

bool UserProxy::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const {
	const auto* users = static_cast<const UserModel*>(sourceModel());
	const auto* user = users->at(sourceRow);
	if(user && user->hidden) {
		return false;
	}
	if(!user || !filter || filter->isEmpty()) {
		return true;
	}
	return filter->match(preparation, [&](int column) {
		// Compared, the share is the number of bytes; matched, it is what the list shows.
		return column == UserModel::Shared && preparation.isComparison() ? QString::number(user->shared) :
			users->data(users->index(sourceRow, column, sourceParent), Qt::DisplayRole).toString();
	});
}

void UserProxy::setFilter(ListFilter* newFilter) {
	filter = newFilter;
	connect(filter, &ListFilter::changed, this, [this] {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
		beginFilterChange();
		preparation = filter->prepare();
		endFilterChange();
#else
		preparation = filter->prepare();
		invalidateFilter();
#endif
	});
}

QStringList UserProxy::filterColumns() {
	const UserModel names;
	QStringList columns;
	for(int i = 0; i < UserModel::ColumnCount; ++i) {
		columns << names.headerData(i, Qt::Horizontal).toString();
	}
	return columns;
}

QVector<bool> UserProxy::filterNumbers() {
	QVector<bool> numbers(UserModel::ColumnCount, false);
	numbers[UserModel::Shared] = true;
	return numbers;
}

} // namespace nox
