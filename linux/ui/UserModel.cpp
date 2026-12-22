/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "UserModel.h"

#include "Core.h"
#include "UserMenu.h"
#include "UserStyle.h"
#include "settings/Icons.h"

#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QLocale>
#include <QPalette>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

UserModel::UserModel(QObject* parent) : QAbstractTableModel(parent) { }

void UserModel::apply(const QVector<UserOp>& operations) {
	// Users that are new go in as one block; anything that has to see them first (a removal, a second report of
	// the same user) puts them in before it goes on.
	QVector<UserRow> fresh;
	QHash<QString, int> freshIndex;
	const auto flush = [&] {
		if(fresh.isEmpty()) {
			return;
		}
		beginInsertRows(QModelIndex(), static_cast<int>(rows.size()), static_cast<int>(rows.size() + fresh.size() - 1));
		for(const auto& row: fresh) {
			byId.insert(row.cid, static_cast<int>(rows.size()));
			if(!row.hidden) {
				total += row.shared;
				++visible;
			}
			rows.push_back(row);
		}
		endInsertRows();
		fresh.clear();
		freshIndex.clear();
	};

	for(const auto& op: operations) {
		switch(op.kind) {
		case UserOp::Upsert: {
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
			flush();
			remove(op.row.cid);
			break;
		case UserOp::Clear:
			flush();
			clear();
			break;
		}
	}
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

const UserRow* UserModel::find(const QString& cid) const {
	const auto it = byId.constFind(cid);
	return it == byId.constEnd() ? nullptr : &rows[it.value()];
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
	const int at = byId.value(row.cid);
	if(!rows[at].hidden) {
		total -= rows[at].shared;
		--visible;
	}
	if(!row.hidden) {
		total += row.shared;
		++visible;
	}
	rows[at] = row;
	Q_EMIT dataChanged(createIndex(at, 0), createIndex(at, ColumnCount - 1));
}

void UserModel::remove(const QString& cid) {
	const auto it = byId.constFind(cid);
	if(it == byId.constEnd()) {
		return;
	}
	const int at = it.value();
	beginRemoveRows(QModelIndex(), at, at);
	if(!rows[at].hidden) {
		total -= rows[at].shared;
		--visible;
	}
	rows.remove(at);
	byId.remove(cid);
	for(int i = at; i < rows.size(); ++i) {
		byId[rows[i].cid] = i;
	}
	endRemoveRows();
}

int UserModel::rowCount(const QModelIndex& parent) const {
	return parent.isValid() ? 0 : static_cast<int>(rows.size());
}

int UserModel::columnCount(const QModelIndex& parent) const {
	return parent.isValid() ? 0 : ColumnCount;
}

QString UserModel::sizeText(qint64 bytes) {
	if(bytes <= 0) {
		return QStringLiteral("0 B");
	}
	return QLocale().formattedDataSize(bytes, 2, QLocale::DataSizeIecFormat);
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
	case Qt::DecorationRole:
		// The icon of the user on the nick, the flag of their country on the IP, as in the Windows list.
		if(column == Nick) {
			return userIcon(row.bot, row.away, row.noConnect, row.noSlot, row.op);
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
			return userInfoText(row);
		}
		return data(modelIndex, Qt::DisplayRole);
	}
	return QVariant();
}

QVariant UserModel::headerData(int section, Qt::Orientation orientation, int role) const {
	if(orientation != Qt::Horizontal || role != Qt::DisplayRole) {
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
	const auto* user = static_cast<const UserModel*>(sourceModel())->at(sourceRow);
	if(user && user->hidden) {
		return false;
	}
	return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);
}

} // namespace nox
