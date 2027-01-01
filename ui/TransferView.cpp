/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "TransferView.h"

#include "MenuTitle.h"
#include "TransferUpdate.h"
#include "Convert.h"
#include "Core.h"
#include "UserCommands.h"
#include "UserMenu.h"
#include "WorkQueue.h"
#include "frames/Frame.h"
#include "frames/MagnetDialog.h"
#include "frames/TableState.h"
#include "settings/Icons.h"
#include "theme/Appearance.h"
#ifdef Q_OS_WIN
#include "win/ShellMenu.h"
#endif

#include <QAbstractItemModel>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMenu>
#include <QPainter>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <mutex>
#include <set>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/UserConnection.h>
#include <dcpp/connection/http/HttpConnection.h>
#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/connection/http/HttpManagerListener.h>
#include <dcpp/core/geo/GeoManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/Transfer.h>
#include <dcpp/transfer/download/Download.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/Upload.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

namespace {

enum Column { File, Path, Status, User, Hub, TimeLeft, Speed, Transferred, Size, Cipher, Ip, Country, ColumnCount };
const bool numericalColumn[ColumnCount] = { false, false, false, false, false, true, true, true, true, false, false, false };
const int columnWidth[ColumnCount] = { 200, 300, 350, 125, 100, 100, 100, 80, 80, 100, 100, 100 };
const char* const columnName[ColumnCount] = {
	QT_TRANSLATE_NOOP("nox::TransferView", "File"), QT_TRANSLATE_NOOP("nox::TransferView", "Path"),
	QT_TRANSLATE_NOOP("nox::TransferView", "Status"), QT_TRANSLATE_NOOP("nox::TransferView", "User"),
	QT_TRANSLATE_NOOP("nox::TransferView", "Hub"), QT_TRANSLATE_NOOP("nox::TransferView", "Time left"),
	QT_TRANSLATE_NOOP("nox::TransferView", "Speed"), QT_TRANSLATE_NOOP("nox::TransferView", "Transferred (Ratio)"),
	QT_TRANSLATE_NOOP("nox::TransferView", "Size"), QT_TRANSLATE_NOOP("nox::TransferView", "Cipher"),
	QT_TRANSLATE_NOOP("nox::TransferView", "IP"), QT_TRANSLATE_NOOP("nox::TransferView", "Country")
};

enum { BarRole = Qt::UserRole + 11, TypeRole };

QString tr(const char* text) {
	return QCoreApplication::translate("nox::TransferView", text);
}

QString display(const std::string& text) {
	return qs(dcpp::Text::toDisplayName(text));
}

QString nicksOf(const dcpp::HintedUser& user) {
	if(!user.user) {
		return QString();
	}
	return display(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(user.user->getCID())));
}

QString hubNamesOf(const dcpp::HintedUser& user) {
	if(!user.user) {
		return QString();
	}
	const auto names = dcpp::ClientManager::getInstance()->getHubNames(user.user->getCID());
	return names.empty() ? tr("Offline") : display(dcpp::Util::toString(names));
}

QString bytes(qint64 value) {
	return qs(dcpp::Util::formatBytes(value));
}

QString perSecond(qint64 value) {
	return tr("%1/s").arg(bytes(value));
}

} // namespace

struct TransferItem;

/** A row of the list: a transfer (a file) or one connection of a transfer. */
struct TransferRow {
	explicit TransferRow(bool isConnection) : isConnection(isConnection) { }
	virtual ~TransferRow() = default;

	virtual TransferItem& transfer() = 0;
	virtual double barPos() const = 0;
	virtual void force() = 0;
	virtual void disconnect() = 0;
	virtual void removeFileFromQueue() = 0;
	virtual void setPriority(dcpp::QueueItem::Priority p) = 0;

	const bool isConnection;
	int row = 0;
	qint64 timeleft = 0, speed = 0, actual = 0, transferred = 0, size = 0;
	QString columns[ColumnCount];
	QString countryCode;
};

struct ConnItem : TransferRow {
	ConnItem(const dcpp::HintedUser& user, const QString& token, TransferItem& parent);

	TransferItem& transfer() override { return parent; }
	double barPos() const override;
	void force() override { dcpp::ConnectionManager::getInstance()->force(user.user); }
	void disconnect() override;
	void removeFileFromQueue() override;
	void setPriority(dcpp::QueueItem::Priority p) override;
	void update(const TransferUpdate& ui);

	dcpp::HintedUser user;
	QString token;
	bool transferFailed = false;
	bool running = false;
	TransferItem& parent;
};

struct TransferItem : TransferRow {
	TransferItem(const dcpp::TTHValue& tth, int type, const QString& path, const QString& tempPath) :
		TransferRow(false), tth(tth), type(type), path(path), tempPath(tempPath) { }

	TransferItem& transfer() override { return *this; }
	double barPos() const override;
	void force() override;
	void disconnect() override;
	void removeFileFromQueue() override;
	void setPriority(dcpp::QueueItem::Priority p) override;
	void update();
	void updatePath() {
		columns[File] = qs(dcpp::Util::getFileName(ss(path)));
		columns[Path] = qs(dcpp::Util::getFilePath(ss(path)));
	}
	// The address of a web download; it has no connections.
	void updateHttp(const TransferUpdate& ui);

	dcpp::TTHValue tth;
	int type;
	QString path, tempPath;
	bool http = false;
	bool httpRunning = false;
	std::vector<std::unique_ptr<ConnItem>> conns;
};

ConnItem::ConnItem(const dcpp::HintedUser& user, const QString& token, TransferItem& parent) :
	TransferRow(true), user(user), token(token), parent(parent)
{
	columns[File] = parent.columns[File];
	columns[Path] = parent.columns[Path];
	columns[User] = nicksOf(user);
	columns[Hub] = hubNamesOf(user);
	columns[Status] = tr("Idle");
}

double ConnItem::barPos() const {
	return running && size > 0 && transferred >= 0 ? static_cast<double>(transferred) / static_cast<double>(size) : -1;
}

void ConnItem::disconnect() {
	dcpp::ConnectionManager::getInstance()->disconnect(user.user, static_cast<dcpp::ConnectionType>(parent.type));
}

void ConnItem::removeFileFromQueue() {
	dcpp::QueueManager::getInstance()->remove(ss(parent.path));
}

void ConnItem::setPriority(dcpp::QueueItem::Priority p) {
	dcpp::QueueManager::getInstance()->setPriority(ss(parent.path), p);
}

void ConnItem::update(const TransferUpdate& ui) {
	const auto previousSize = size;
	if(ui.mask & TransferUpdate::MaskPath) {
		parent.path = ui.path;
		parent.updatePath();
		columns[File] = parent.columns[File];
		columns[Path] = parent.columns[Path];
	}
	if(ui.mask & TransferUpdate::MaskStatus) {
		running = ui.running;
	}
	if(ui.mask & TransferUpdate::MaskStatusString) {
		// "No slots" and the like from the transfers is better than "disconnected" from the connections.
		if(!transferFailed) {
			columns[Status] = ui.statusString;
		}
		transferFailed = ui.transferFailed;
	}
	if(ui.mask & TransferUpdate::MaskTransferred) {
		if(parent.type == dcpp::CONNECTION_TYPE_DOWNLOAD && ui.transferred > transferred) {
			parent.transferred += ui.transferred - transferred;
		}
		actual = ui.actual;
		transferred = ui.transferred;
		size = ui.size;
		if(transferred > 0) {
			columns[Transferred] = tr("%1 (%2)").arg(bytes(transferred), QString::number(static_cast<double>(actual) / static_cast<double>(transferred), 'f', 2));
		} else {
			columns[Transferred].clear();
		}
		if(size != previousSize) {
			columns[Size] = size > 0 ? bytes(size) : QString();
		}
	}
	if(ui.mask & TransferUpdate::MaskSpeed) {
		// The speed is negative at times; that does no good.
		speed = std::max<qint64>(ui.speed, 0);
	}
	if(ui.mask & (TransferUpdate::MaskStatus | TransferUpdate::MaskSpeed)) {
		columns[Speed] = running && speed > 0 ? perSecond(speed) : QString();
	}
	if(ui.mask & (TransferUpdate::MaskStatus | TransferUpdate::MaskTransferred | TransferUpdate::MaskSpeed)) {
		if(running && size > 0 && speed > 0) {
			timeleft = static_cast<qint64>(static_cast<double>(size - transferred) / static_cast<double>(speed));
			columns[TimeLeft] = qs(dcpp::Util::formatSeconds(timeleft));
		} else {
			timeleft = 0;
			columns[TimeLeft].clear();
		}
	}
	if(ui.mask & TransferUpdate::MaskCipher) {
		columns[Cipher] = ui.cipher;
	}
	if(ui.mask & TransferUpdate::MaskIp) {
		columns[Ip] = ui.ip;
	}
	if(ui.mask & TransferUpdate::MaskCountry) {
		columns[Country] = ui.country;
		countryCode = ui.countryCode;
	}
}

void TransferItem::update() {
	if(http) {
		// It has no connections to add up: its own updates say all there is.
		return;
	}
	const auto previousSize = size;
	timeleft = 0;
	speed = 0;
	if(type != dcpp::CONNECTION_TYPE_DOWNLOAD) {
		transferred = 0;
	}
	if(conns.empty()) {
		// Should not be: nothing to say.
		for(auto& column : columns) {
			column.clear();
		}
		return;
	}

	size_t running = 0;
	std::set<std::string> hubs;
	for(const auto& conn : conns) {
		if(type != dcpp::CONNECTION_TYPE_DOWNLOAD) {
			timeleft += conn->timeleft;
			transferred += conn->transferred;
		}
		if(conn->running) {
			++running;
			speed += conn->speed;
		}
		hubs.insert(conn->user.hint);
	}
	if(size == -1) {
		// A file list can have no size yet: it is the one of the first connection.
		size = conns.front()->size;
	}
	if(type == dcpp::CONNECTION_TYPE_DOWNLOAD && size > 0 && speed > 0) {
		timeleft = static_cast<qint64>(std::max(static_cast<double>(size - transferred), 0.0) / static_cast<double>(speed));
	}

	const auto users = conns.size();
	if(users == 1) {
		const auto& conn = *conns.front();
		columns[Status] = conn.columns[Status];
		columns[User] = conn.columns[User];
		columns[Hub] = conn.columns[Hub];
		columns[Cipher] = conn.columns[Cipher];
		columns[Ip] = conn.columns[Ip];
		columns[Country] = conn.columns[Country];
		countryCode = conn.countryCode;
	} else {
		if(type == dcpp::CONNECTION_TYPE_PM) {
			columns[Status] = tr("%1 direct encrypted private message channels").arg(users);
		} else if(running > 0) {
			const QString count = QString::number(running) + QLatin1Char('/') + QString::number(users);
			columns[Status] = type == dcpp::CONNECTION_TYPE_DOWNLOAD ? tr("Downloading from %1 users").arg(count) : tr("Uploading to %1 users").arg(count);
		} else {
			columns[Status] = tr("Idle");
		}
		columns[User] = tr("%1 users").arg(users);
		columns[Hub] = hubs.size() == 1 ? conns.front()->columns[Hub] : tr("%1 hubs").arg(hubs.size());
		columns[Cipher].clear();
		columns[Ip].clear();
		columns[Country].clear();
		countryCode.clear();
	}

	if(type == dcpp::CONNECTION_TYPE_PM) {
		// A chat channel carries no files: sizes and times mean nothing.
		columns[TimeLeft].clear();
		columns[Speed].clear();
		columns[Transferred].clear();
		columns[Size].clear();
	} else {
		columns[TimeLeft] = qs(dcpp::Util::formatSeconds(timeleft));
		columns[Speed] = perSecond(speed);
		columns[Transferred] = bytes(transferred);
		if(size != previousSize || columns[Size].isEmpty()) {
			columns[Size] = bytes(size);
		}
	}
}

double TransferItem::barPos() const {
	if(type == dcpp::CONNECTION_TYPE_DOWNLOAD) {
		// What came is added up from the events, so it may go over the size.
		return size > 0 && transferred >= 0 ? std::min(static_cast<double>(transferred) / static_cast<double>(size), 1.0) : -1;
	}
	// Several users may take different parts of the same file: the bar adds up what each was asked for and has got.
	double done = 0, total = 0;
	bool anyRunning = false;
	for(const auto& conn : conns) {
		anyRunning = anyRunning || conn->running;
		if(conn->size > 0 && conn->transferred >= 0) {
			done += static_cast<double>(std::min(conn->transferred, conn->size));
			total += static_cast<double>(conn->size);
		}
	}
	return anyRunning && total > 0 ? std::min(done / total, 1.0) : -1;
}

void TransferItem::force() {
	for(auto& conn : conns) {
		conn->force();
	}
}

void TransferItem::disconnect() {
	if(http) {
		dcpp::HttpManager::getInstance()->disconnect(ss(path));
		return;
	}
	for(auto& conn : conns) {
		conn->disconnect();
	}
}

void TransferItem::removeFileFromQueue() {
	for(auto& conn : conns) {
		conn->removeFileFromQueue();
	}
}

void TransferItem::setPriority(dcpp::QueueItem::Priority p) {
	for(auto& conn : conns) {
		conn->setPriority(p);
	}
}

void TransferItem::updateHttp(const TransferUpdate& ui) {
	if(ui.mask & TransferUpdate::MaskStatus) {
		httpRunning = ui.running;
	}
	if(ui.mask & TransferUpdate::MaskStatusString) {
		columns[Status] = ui.statusString;
	}
	if(ui.mask & TransferUpdate::MaskTransferred) {
		transferred = ui.transferred;
		size = ui.size;
		columns[Transferred] = transferred > 0 ? bytes(transferred) : QString();
		columns[Size] = size > 0 ? bytes(size) : QString();
	}
	if(ui.mask & TransferUpdate::MaskSpeed) {
		speed = ui.speed;
		columns[Speed] = perSecond(speed);
	}
	if(ui.mask & (TransferUpdate::MaskStatus | TransferUpdate::MaskTransferred | TransferUpdate::MaskSpeed)) {
		if(httpRunning && size > 0 && speed > 0) {
			timeleft = static_cast<qint64>(static_cast<double>(size - transferred) / static_cast<double>(speed));
			columns[TimeLeft] = qs(dcpp::Util::formatSeconds(timeleft));
		} else {
			timeleft = 0;
			columns[TimeLeft].clear();
		}
	}
}

/** The icon of a row: a user, the chat channels, or the file by its type. */
QIcon rowIcon(TransferRow* item) {
	if(item->isConnection) {
		return resIcon("User");
	}
	const auto& transfer = item->transfer();
	return transfer.type == dcpp::CONNECTION_TYPE_PM ? resIcon("UserOn") : fileIcon(transfer.columns[File]);
}

/** The rows: the transfers, and under one that has several connections a row for each of them. */
class TransferModel : public QAbstractItemModel {
public:
	using QAbstractItemModel::QAbstractItemModel;

	TransferRow* row(const QModelIndex& index) const { return static_cast<TransferRow*>(index.internalPointer()); }
	const std::vector<std::unique_ptr<TransferItem>>& transfers() const { return items; }

	QModelIndex indexOf(const TransferRow* item, int column = 0) const {
		return item ? createIndex(item->row, column, const_cast<TransferRow*>(item)) : QModelIndex();
	}

	TransferItem* add(std::unique_ptr<TransferItem> item) {
		auto* raw = item.get();
		const int at = static_cast<int>(items.size());
		beginInsertRows(QModelIndex(), at, at);
		raw->row = at;
		items.push_back(std::move(item));
		endInsertRows();
		return raw;
	}

	void remove(TransferItem* item) {
		const int at = item->row;
		beginRemoveRows(QModelIndex(), at, at);
		items.erase(items.begin() + at);
		for(size_t i = static_cast<size_t>(at); i < items.size(); ++i) {
			items[i]->row = static_cast<int>(i);
		}
		endRemoveRows();
	}

	/** A connection joins a transfer. Its row shows only when the transfer has more than one. */
	ConnItem* add(TransferItem* parent, std::unique_ptr<ConnItem> conn) {
		auto* raw = conn.get();
		const int before = static_cast<int>(parent->conns.size());
		raw->row = before;
		if(before == 0) {
			parent->conns.push_back(std::move(conn));
		} else if(before == 1) {
			// Both rows show from now on.
			beginInsertRows(indexOf(parent), 0, 1);
			parent->conns.push_back(std::move(conn));
			endInsertRows();
		} else {
			beginInsertRows(indexOf(parent), before, before);
			parent->conns.push_back(std::move(conn));
			endInsertRows();
		}
		return raw;
	}

	void remove(ConnItem* conn) {
		auto& list = conn->parent.conns;
		const int at = conn->row;
		const int count = static_cast<int>(list.size());
		if(count == 1) {
			list.erase(list.begin() + at);
			return;
		}
		if(count == 2) {
			// The other one goes back into its transfer's row.
			beginRemoveRows(indexOf(&conn->parent), 0, 1);
			list.erase(list.begin() + at);
			for(size_t i = static_cast<size_t>(at); i < list.size(); ++i) {
				list[i]->row = static_cast<int>(i);
			}
			endRemoveRows();
			return;
		}
		beginRemoveRows(indexOf(&conn->parent), at, at);
		list.erase(list.begin() + at);
		for(size_t i = static_cast<size_t>(at); i < list.size(); ++i) {
			list[i]->row = static_cast<int>(i);
		}
		endRemoveRows();
	}

	void changed(TransferRow* item) {
		// (The only connection of a transfer has no row of its own.)
		if(item->isConnection && static_cast<ConnItem*>(item)->parent.conns.size() < 2) {
			return;
		}
		Q_EMIT dataChanged(indexOf(item), indexOf(item, ColumnCount - 1));
	}

	QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override {
		if(row < 0 || column < 0 || column >= ColumnCount) {
			return QModelIndex();
		}
		if(!parent.isValid()) {
			return row < static_cast<int>(items.size()) ? createIndex(row, column, items[static_cast<size_t>(row)].get()) : QModelIndex();
		}
		auto* p = this->row(parent);
		if(p->isConnection) {
			return QModelIndex();
		}
		const auto& conns = static_cast<TransferItem*>(p)->conns;
		return conns.size() > 1 && row < static_cast<int>(conns.size()) ? createIndex(row, column, conns[static_cast<size_t>(row)].get()) : QModelIndex();
	}

	QModelIndex parent(const QModelIndex& child) const override {
		if(!child.isValid()) {
			return QModelIndex();
		}
		auto* item = row(child);
		return item->isConnection ? indexOf(&static_cast<ConnItem*>(item)->parent) : QModelIndex();
	}

	int rowCount(const QModelIndex& parent = QModelIndex()) const override {
		if(parent.column() > 0) {
			return 0;
		}
		if(!parent.isValid()) {
			return static_cast<int>(items.size());
		}
		auto* p = row(parent);
		if(p->isConnection) {
			return 0;
		}
		const auto count = static_cast<TransferItem*>(p)->conns.size();
		return count > 1 ? static_cast<int>(count) : 0;
	}

	int columnCount(const QModelIndex& = QModelIndex()) const override { return ColumnCount; }

	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
		if(orientation != Qt::Horizontal || section < 0 || section >= ColumnCount) {
			return QVariant();
		}
		if(role == Qt::DisplayRole) {
			return QCoreApplication::translate("nox::TransferView", columnName[section]);
		}
		if(role == Qt::TextAlignmentRole && numericalColumn[section]) {
			return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
		}
		return QVariant();
	}

	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
		if(!index.isValid()) {
			return QVariant();
		}
		auto* item = row(index);
		const int column = index.column();
		switch(role) {
		case Qt::DisplayRole: return item->columns[column];
		case Qt::DecorationRole:
			if(column == File) {
				return rowIcon(item);
			}
			if(column == Ip && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::GET_USER_COUNTRY)) {
				return flagIcon(item->countryCode);
			}
			return QVariant();
		case Qt::TextAlignmentRole: return numericalColumn[column] ? QVariant(static_cast<int>(Qt::AlignRight | Qt::AlignVCenter)) : QVariant();
		case BarRole: return item->barPos();
		case TypeRole: return item->transfer().type;
		case Qt::ToolTipRole: return column == File || column == Path ? QVariant(item->transfer().path) : QVariant();
		}
		return QVariant();
	}

private:
	std::vector<std::unique_ptr<TransferItem>> items;
};

namespace {

int compareNumbers(qint64 a, qint64 b) {
	return a < b ? -1 : a > b ? 1 : 0;
}

/** The order of the rows: downloads, then uploads, then the chat channels; connections that run first; then the column. */
int compareRows(const TransferRow* a, const TransferRow* b, int column) {
	const int typeA = const_cast<TransferRow*>(a)->transfer().type;
	const int typeB = const_cast<TransferRow*>(b)->transfer().type;
	if(typeA != typeB) {
		return typeA < typeB ? -1 : 1;
	}
	if(a->isConnection && b->isConnection) {
		const bool runningA = static_cast<const ConnItem*>(a)->running;
		const bool runningB = static_cast<const ConnItem*>(b)->running;
		if(runningA != runningB) {
			return runningA ? -1 : 1;
		}
	}
	switch(column) {
	case Status:
		if(!a->transferred && !b->transferred) {
			return compareNumbers(a->size, b->size);
		}
		if(!b->transferred) {
			return -1;
		}
		if(!a->transferred) {
			return 1;
		}
		return compareNumbers(a->size / a->transferred, b->size / b->transferred);
	case TimeLeft: return compareNumbers(a->timeleft, b->timeleft);
	case Speed: return compareNumbers(a->speed, b->speed);
	case Transferred: return compareNumbers(a->transferred, b->transferred);
	case Size: return compareNumbers(a->size, b->size);
	default: return QString::compare(a->columns[column], b->columns[column], Qt::CaseInsensitive);
	}
}

} // namespace

class TransferProxy : public QSortFilterProxyModel {
public:
	explicit TransferProxy(QObject* parent) : QSortFilterProxyModel(parent) {
		setDynamicSortFilter(true);
	}

protected:
	bool lessThan(const QModelIndex& left, const QModelIndex& right) const override {
		auto* model = static_cast<TransferModel*>(sourceModel());
		return compareRows(model->row(left), model->row(right), left.column()) < 0;
	}
};

namespace {

/** The status of a download or an upload is drawn as a bar that fills as the file comes. */
class TransferDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
		const int type = index.data(TypeRole).toInt();
		if(index.column() != Status || (type != dcpp::CONNECTION_TYPE_DOWNLOAD && type != dcpp::CONNECTION_TYPE_UPLOAD)) {
			QStyledItemDelegate::paint(painter, option, index);
			return;
		}
		auto* settings = dcpp::SettingsManager::getInstance();
		const bool download = type == dcpp::CONNECTION_TYPE_DOWNLOAD;
		const QColor base = colorOf(settings->get(download ? dcpp::SettingsManager::DOWNLOAD_BG_COLOR : dcpp::SettingsManager::UPLOAD_BG_COLOR));
		const QColor barText = colorOf(settings->get(download ? dcpp::SettingsManager::DOWNLOAD_TEXT_COLOR : dcpp::SettingsManager::UPLOAD_TEXT_COLOR));
		const QColor window = option.palette.color(QPalette::Base);
		const QColor frame = window.lightness() >= 128 ? window.darker(130) : window.lighter(130);
		const QColor well = window.lightness() >= 128 ? window.darker(112) : window.lighter(112);

		// (In a language that is written from right to left the bar begins at the right.)
		const auto placed = [&option](const QRect& where) { return QStyle::visualRect(option.direction, option.rect, where); };
		painter->save();
		QRect rect = option.rect.adjusted(0, 1, -1, -1);
		painter->fillRect(option.rect, window);
		painter->setPen(frame);
		painter->setBrush(well);
		painter->drawRect(placed(rect).adjusted(0, 0, -1, -1));
		// The arrow of a download or an upload is in front of the bar.
		const int iconSize = QApplication::style()->pixelMetric(QStyle::PM_SmallIconSize, &option, option.widget);
		const QRect iconRect(rect.left() + 1, rect.top() + (rect.height() - iconSize) / 2, iconSize, iconSize);
		resIcon(download ? "Download" : "Upload").paint(painter, placed(iconRect));
		rect.setLeft(iconRect.right() + 1);
		const double pos = index.data(BarRole).toDouble();
		QRect bar = rect.adjusted(1, 1, -1, -1);
		if(pos > 0) {
			bar.setWidth(static_cast<int>(bar.width() * std::min(pos, 1.0)));
			QLinearGradient gradient(bar.topLeft(), bar.bottomLeft());
			gradient.setColorAt(0, base.lighter(130));
			gradient.setColorAt(1, base.darker(130));
			painter->fillRect(placed(bar), gradient);
		} else {
			bar.setWidth(0);
		}

		const QString text = index.data(Qt::DisplayRole).toString();
		const QRect textRect = rect.adjusted(6, 0, -2, 0);
		// The status has its own font (the Themes tab of the Experimental window), the program's when there is none.
		const QFont rowFont = Appearance::font(download ? dcpp::SettingsManager::DOWNLOAD_FONT : dcpp::SettingsManager::UPLOAD_FONT);
		const QFontMetrics metrics(rowFont);
		const QString shown = metrics.elidedText(text, Qt::ElideRight, textRect.width());
		painter->setFont(rowFont);
		// What is over the bar is in the color of the text for the bar, the rest in the one of the window.
		painter->setClipRect(placed(QRect(rect.left(), rect.top(), bar.right() - rect.left() + 1, rect.height())));
		painter->setPen(barText);
		painter->drawText(placed(textRect), Qt::AlignVCenter | Qt::AlignLeft, shown);
		painter->setClipRect(placed(QRect(bar.right() + 1, rect.top(), rect.right() - bar.right(), rect.height())));
		painter->setPen(option.palette.color(QPalette::Text));
		painter->drawText(placed(textRect), Qt::AlignVCenter | Qt::AlignLeft, shown);
		painter->restore();
	}
};

/** The core's side. */
void logFailure(dcpp::LogMessage::Severity severity, const std::string& text) {
	// What the list reports as failed is written to the System Log as a warning too. A queue of sources that are
	// offline fails again and again with the same words, so the same line is written once in a quarter of an hour.
	static std::mutex mutex;
	static std::map<std::string, time_t> recent;
	const time_t window = 15 * 60;
	const time_t now = time(nullptr);
	{
		std::lock_guard<std::mutex> lock(mutex);
		const auto found = recent.find(text);
		if(found != recent.end() && now - found->second < window) {
			return;
		}
		if(recent.size() >= 500) {
			for(auto i = recent.begin(); i != recent.end();) {
				i = (now - i->second >= window) ? recent.erase(i) : std::next(i);
			}
			if(recent.size() >= 500) {
				recent.clear();
			}
		}
		recent[text] = now;
	}
	dcpp::LogManager::getInstance()->message(text, severity, "Transfers");
}

QString transferFlags(const dcpp::Transfer* transfer) {
	dcpp::StringList flags;
	transfer->appendFlags(flags);
	QString result;
	for(const auto& flag : flags) {
		result += QLatin1Char('[') + qs(flag) + QLatin1Char(']');
	}
	if(!result.isEmpty()) {
		result += QLatin1Char(' ');
	}
	return result;
}

QString whatIs(dcpp::Transfer* t) {
	if(t->getType() == dcpp::Transfer::TYPE_TREE) {
		return tr("TTH");
	}
	if(t->getType() == dcpp::Transfer::TYPE_FULL_LIST || t->getType() == dcpp::Transfer::TYPE_PARTIAL_LIST) {
		return tr("file list");
	}
	return QStringLiteral("(%1 - %2)").arg(bytes(t->getStartPos()), bytes(t->getStartPos() + t->getSize()));
}

void starting(TransferUpdate& ui, dcpp::Transfer* t) {
	ui.tth = t->getTTH();
	ui.setFile(qs(t->getPath()));
	ui.setStatus(true);
	ui.setTransferred(t->getPos(), t->getActual(), t->getSize());
	const auto& connection = t->getUserConnection();
	ui.setCipher(qs(connection.getTlsInfo()));
	const auto address = connection.getRemoteIp();
	ui.setIp(qs(address));
	const auto location = dcpp::GeoManager::getInstance()->lookup(address);
	ui.setCountry(qs(location.format(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::COUNTRY_FORMAT))), qs(location.code));
}

TransferUpdate httpUpdate(dcpp::HttpConnection* c) {
	TransferUpdate ui(dcpp::CONNECTION_TYPE_DOWNLOAD);
	ui.setHttp();
	ui.setFile(qs(c->getUrl()));
	return ui;
}

} // namespace

class TransferView::Listener : public dcpp::ConnectionManagerListener, public dcpp::DownloadManagerListener,
	public dcpp::UploadManagerListener, public dcpp::QueueManagerListener, public dcpp::HttpManagerListener
{
public:
	explicit Listener(TransferView* owner) : owner(owner), queue(new WorkQueue(owner)) {
		dcpp::ConnectionManager::getInstance()->addListener(this);
		dcpp::DownloadManager::getInstance()->addListener(this);
		dcpp::UploadManager::getInstance()->addListener(this);
		dcpp::QueueManager::getInstance()->addListener(this);
		dcpp::HttpManager::getInstance()->addListener(this);
	}
	~Listener() override {
		dcpp::HttpManager::getInstance()->removeListener(this);
		dcpp::QueueManager::getInstance()->removeListener(this);
		dcpp::UploadManager::getInstance()->removeListener(this);
		dcpp::DownloadManager::getInstance()->removeListener(this);
		dcpp::ConnectionManager::getInstance()->removeListener(this);
	}

private:
	void post(std::function<void (TransferView*)> work) {
		queue->add([o = owner, work = std::move(work)] { work(o); });
	}
	void added(const TransferUpdate& ui) { post([ui](TransferView* v) { v->added(ui); }); }
	void updated(const TransferUpdate& ui) { post([ui](TransferView* v) { v->updated(ui); }); }
	void removed(const TransferUpdate& ui) { post([ui](TransferView* v) { v->removed(ui); }); }

	void on(dcpp::ConnectionManagerListener::Added, dcpp::ConnectionQueueItem* cqi) noexcept override {
		if(cqi->getType() == dcpp::CONNECTION_TYPE_PRIVATE) {
			// Private Send has a queue of its own.
			return;
		}
		TransferUpdate ui(cqi->getUser(), cqi->getType(), qs(cqi->getToken()));
		ui.setStatus(false);
		ui.setStatusString(cqi->getType() == dcpp::CONNECTION_TYPE_PM ? tr("Direct encrypted private message channel") : tr("Connecting"));
		added(ui);
	}

	void on(dcpp::ConnectionManagerListener::Removed, dcpp::ConnectionQueueItem* cqi) noexcept override {
		if(cqi->getType() == dcpp::CONNECTION_TYPE_PRIVATE) {
			return;
		}
		removed(TransferUpdate(cqi->getUser(), cqi->getType(), qs(cqi->getToken())));
	}

	void on(dcpp::ConnectionManagerListener::Failed, dcpp::ConnectionQueueItem* cqi, const std::string& reason) noexcept override {
		if(cqi->getType() == dcpp::CONNECTION_TYPE_PRIVATE) {
			return;
		}
		TransferUpdate ui(cqi->getUser(), cqi->getType(), qs(cqi->getToken()));
		const auto text = cqi->getUser().user->isSet(dcpp::User::OLD_CLIENT) ? tr("Remote client does not fully support TTH - cannot download") : qs(reason);
		logFailure(dcpp::LogMessage::SEV_WARNING, ss(tr("Connection to %1 failed: %2").arg(qs(dcpp::ClientManager::getInstance()->getNick(cqi->getUser())), text)));
		ui.setStatus(false);
		ui.setStatusString(text);
		updated(ui);
	}

	void on(dcpp::ConnectionManagerListener::StatusChanged, dcpp::ConnectionQueueItem* cqi) noexcept override {
		if(cqi->getType() == dcpp::CONNECTION_TYPE_PRIVATE) {
			return;
		}
		TransferUpdate ui(cqi->getUser(), cqi->getType(), qs(cqi->getToken()));
		const bool connecting = cqi->getState() == dcpp::ConnectionQueueItem::CONNECTING;
		if(cqi->getType() == dcpp::CONNECTION_TYPE_DOWNLOAD && cqi->getState() == dcpp::ConnectionQueueItem::ACTIVE && !cqi->getRunning()) {
			// A connection that was made and is kept without a file has no transfer to show.
			removed(ui);
			return;
		}
		ui.setStatus(false);
		ui.setStatusString(connecting ? tr("Connecting") : tr("Waiting to retry"));
		if(connecting && cqi->getType() == dcpp::CONNECTION_TYPE_DOWNLOAD) {
			// A connection that was dropped from the list comes back when it tries again.
			added(ui);
		} else {
			updated(ui);
		}
	}

	void complete(dcpp::Transfer* t, bool download) {
		TransferUpdate ui(t->getHintedUser(), download ? dcpp::CONNECTION_TYPE_DOWNLOAD : dcpp::CONNECTION_TYPE_UPLOAD, qs(t->getUserConnection().getToken()));
		ui.setFile(qs(t->getPath()));
		ui.setStatus(false);
		ui.setStatusString(tr("Idle"));
		ui.setTransferred(t->getPos(), t->getActual(), t->getSize());
		updated(ui);
	}

	void failed(dcpp::Download* d, const std::string& reason) {
		TransferUpdate ui(d->getHintedUser(), dcpp::CONNECTION_TYPE_DOWNLOAD, qs(d->getUserConnection().getToken()), true);
		ui.setFile(qs(d->getPath()));
		ui.setStatus(false);
		ui.setStatusString(qs(reason));
		updated(ui);
	}

	void on(dcpp::DownloadManagerListener::Complete, dcpp::Download* d) noexcept override { complete(d, true); }

	void on(dcpp::DownloadManagerListener::Failed, dcpp::Download* d, const std::string& reason) noexcept override {
		logFailure(dcpp::LogMessage::SEV_WARNING, ss(tr("Download of %1 from %2 failed: %3").arg(qs(d->getTargetFileName()),
			qs(dcpp::ClientManager::getInstance()->getNick(d->getHintedUser())), qs(reason))));
		failed(d, reason);
	}

	void on(dcpp::DownloadManagerListener::Starting, dcpp::Download* d) noexcept override {
		TransferUpdate ui(d->getHintedUser(), dcpp::CONNECTION_TYPE_DOWNLOAD, qs(d->getUserConnection().getToken()));
		starting(ui, d);
		ui.setStatusString(transferFlags(d) + tr("Downloading %1").arg(whatIs(d)));
		// The token goes to this file even if the events came in another order.
		added(ui);
	}

	void on(dcpp::DownloadManagerListener::Requesting, dcpp::Download* d) noexcept override {
		TransferUpdate ui(d->getHintedUser(), dcpp::CONNECTION_TYPE_DOWNLOAD, qs(d->getUserConnection().getToken()));
		starting(ui, d);
		ui.tempPath = qs(d->getTempTarget());
		ui.setStatusString(tr("Requesting %1").arg(whatIs(d)));
		added(ui);
	}

	void on(dcpp::DownloadManagerListener::Tick, const dcpp::DownloadList& list) noexcept override {
		std::vector<TransferUpdate> updates;
		updates.reserve(list.size());
		for(auto* d : list) {
			updates.emplace_back(d->getHintedUser(), dcpp::CONNECTION_TYPE_DOWNLOAD, qs(d->getUserConnection().getToken()));
			updates.back().setTransferred(d->getPos(), d->getActual(), d->getSize());
			updates.back().setSpeed(static_cast<qint64>(d->getAverageSpeed()));
		}
		ticked(std::move(updates));
	}

	void on(dcpp::UploadManagerListener::Complete, dcpp::Upload* u) noexcept override { complete(u, false); }

	void on(dcpp::UploadManagerListener::Starting, dcpp::Upload* u) noexcept override {
		TransferUpdate ui(u->getHintedUser(), dcpp::CONNECTION_TYPE_UPLOAD, qs(u->getUserConnection().getToken()));
		starting(ui, u);
		ui.setStatusString(transferFlags(u) + tr("Uploading %1").arg(whatIs(u)));
		added(ui);
	}

	void on(dcpp::UploadManagerListener::Tick, const dcpp::UploadList& list) noexcept override {
		std::vector<TransferUpdate> updates;
		updates.reserve(list.size());
		for(auto* u : list) {
			updates.emplace_back(u->getHintedUser(), dcpp::CONNECTION_TYPE_UPLOAD, qs(u->getUserConnection().getToken()));
			updates.back().setTransferred(u->getPos(), u->getActual(), u->getSize());
			updates.back().setSpeed(static_cast<qint64>(u->getAverageSpeed()));
		}
		ticked(std::move(updates));
	}

	void ticked(std::vector<TransferUpdate>&& updates) {
		if(!updates.empty()) {
			post([updates = std::move(updates)](TransferView* v) { v->updatedMany(updates); });
		}
	}

	void on(dcpp::QueueManagerListener::CRCFailed, dcpp::Download* d, const std::string& reason) noexcept override {
		// The queue has written this one in its own area of the log.
		failed(d, reason);
	}

	void on(dcpp::HttpManagerListener::Added, dcpp::HttpConnection* c) noexcept override {
		auto ui = httpUpdate(c);
		ui.setStatus(true);
		ui.setStatusString(tr("Downloading"));
		ui.setTransferred(c->getDone(), c->getDone(), c->getSize());
		added(ui);
	}

	void on(dcpp::HttpManagerListener::Updated, dcpp::HttpConnection* c, const uint8_t*, size_t) noexcept override {
		auto ui = httpUpdate(c);
		ui.setTransferred(c->getDone(), c->getDone(), c->getSize());
		ui.setSpeed(static_cast<qint64>(c->getSpeed()));
		updated(ui);
	}

	void on(dcpp::HttpManagerListener::Failed, dcpp::HttpConnection* c, const std::string& error) noexcept override {
		// Without the query or the fragment, which can carry a key or a login.
		const auto url = c->getUrl().substr(0, c->getUrl().find_first_of("?#"));
		logFailure(dcpp::LogMessage::SEV_WARNING, ss(tr("Download of %1 failed: %2").arg(qs(url), qs(error))));
		auto ui = httpUpdate(c);
		ui.setStatus(false);
		ui.setStatusString(qs(error));
		ui.setTransferred(c->getDone(), c->getDone(), c->getSize());
		updated(ui);
	}

	void on(dcpp::HttpManagerListener::Complete, dcpp::HttpConnection* c, dcpp::OutputStream*) noexcept override {
		auto ui = httpUpdate(c);
		ui.setStatus(false);
		ui.setStatusString(tr("Download finished"));
		ui.setTransferred(c->getDone(), c->getDone(), c->getSize());
		updated(ui);
	}

	void on(dcpp::HttpManagerListener::Removed, dcpp::HttpConnection* c) noexcept override { removed(httpUpdate(c)); }

	TransferView* owner;
	WorkQueue* queue;
};

TransferView::TransferView(QWidget* parent) : QWidget(parent) {
	setObjectName(QStringLiteral("transfers"));
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);

	model = new TransferModel(this);
	proxy = new TransferProxy(this);
	proxy->setSourceModel(model);
	list = new QTreeView(this);
	list->setAccessibleName(tr("Transfers"));
	list->setObjectName(QStringLiteral("transferList"));
	list->setModel(proxy);
	list->setSortingEnabled(true);
	list->setSelectionMode(QAbstractItemView::ExtendedSelection);
	list->setSelectionBehavior(QAbstractItemView::SelectRows);
	list->setContextMenuPolicy(Qt::CustomContextMenu);
	list->setUniformRowHeights(true);
	list->setAllColumnsShowFocus(true);
	list->setItemDelegate(new TransferDelegate(list));
	// The colors and fonts of the bars come from the theme: draw them again when it changes.
	connect(&Appearance::instance(), &Appearance::changed, list->viewport(), QOverload<>::of(&QWidget::update));
	for(int i = 0; i < ColumnCount; ++i) {
		list->header()->resizeSection(i, columnWidth[i]);
	}
	restoreColumns(list->header(), qs(settings->get(dcpp::SettingsManager::TRANSFERS_ORDER)), qs(settings->get(dcpp::SettingsManager::TRANSFERS_WIDTHS)));
	settings->setDefault(dcpp::SettingsManager::TRANSFERS_SORT, tableSortSetting(Status, true));
	restoreSort(list, settings->get(dcpp::SettingsManager::TRANSFERS_SORT));
	layout->addWidget(list);

	connect(list, &QTreeView::customContextMenuRequested, this, &TransferView::contextMenu);
	connect(list, &QTreeView::doubleClicked, this, &TransferView::doubleClicked);
	auto* remove = new QShortcut(QKeySequence::Delete, list);
	remove->setContext(Qt::WidgetShortcut);
	connect(remove, &QShortcut::activated, this, &TransferView::disconnectSelected);

	listener = std::make_unique<Listener>(this);
}

TransferView::~TransferView() {
	listener.reset();
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::TRANSFERS_ORDER, ss(columnOrder(list->header())));
	settings->set(dcpp::SettingsManager::TRANSFERS_WIDTHS, ss(columnWidths(list->header())));
	settings->set(dcpp::SettingsManager::TRANSFERS_SORT, sortSetting(list));
}

int TransferView::rowCount() const {
	return static_cast<int>(model->transfers().size());
}

void TransferView::flush() {
	for(auto* transfer : pending) {
		transfer->update();
		model->changed(transfer);
		for(auto& conn : transfer->conns) {
			model->changed(conn.get());
		}
	}
	pending.clear();
}

void TransferView::added(const TransferUpdate& update) {
	if(update.isHttp()) {
		addHttp(update);
	} else {
		addConn(update);
	}
	flush();
}

void TransferView::updated(const TransferUpdate& update) {
	if(update.isHttp()) {
		updateHttp(update);
	} else {
		updateConn(update);
	}
	flush();
}

void TransferView::updatedMany(const std::vector<TransferUpdate>& updates) {
	for(const auto& update : updates) {
		updateConn(update);
	}
	flush();
}

void TransferView::removed(const TransferUpdate& update) {
	if(update.isHttp()) {
		removeHttp(update);
	} else {
		removeConn(update);
	}
	flush();
}

namespace {

ConnItem* findConn(const std::vector<std::unique_ptr<TransferItem>>& items, const QString& token, int type) {
	if(token.isEmpty()) {
		return nullptr;
	}
	for(const auto& transfer : items) {
		if(transfer->type != type || transfer->http) {
			continue;
		}
		for(const auto& conn : transfer->conns) {
			if(conn->token == token) {
				return conn.get();
			}
		}
	}
	return nullptr;
}

TransferItem* findTransfer(const std::vector<std::unique_ptr<TransferItem>>& items, const QString& path, int type) {
	for(const auto& transfer : items) {
		if(!transfer->http && transfer->type == type && transfer->path == path) {
			return transfer.get();
		}
	}
	return nullptr;
}

} // namespace

void TransferView::addConn(const TransferUpdate& ui) {
	TransferItem* transfer = nullptr;
	auto* conn = findConn(model->transfers(), ui.token, ui.type);

	if(ui.mask & TransferUpdate::MaskPath) {
		// A connection with a file that it is for.
		transfer = findTransfer(model->transfers(), ui.path, ui.type);
		if(conn && &conn->parent != transfer) {
			removeConn(ui);
			conn = nullptr;
		}
		if(!transfer) {
			auto item = std::make_unique<TransferItem>(ui.tth, ui.type, ui.path, ui.tempPath);
			item->updatePath();
			transfer = model->add(std::move(item));
			if(ui.type == dcpp::CONNECTION_TYPE_DOWNLOAD) {
				int64_t size = 0, done = 0;
				dcpp::QueueManager::getInstance()->getSizeInfo(size, done, ss(ui.path));
				transfer->size = size;
				transfer->transferred = done;
			} else if(ui.type == dcpp::CONNECTION_TYPE_UPLOAD) {
				transfer->size = dcpp::File::getSize(ss(ui.path));
			}
		}
	} else {
		// A connection that was just made, for no file yet.
		if(conn) {
			// The events of connections and of transfers come from different threads: refresh a row that waits, but
			// do not let a late "added" turn a running transfer into an empty row.
			if(!conn->running) {
				updateConn(ui);
			}
			return;
		}
		// A chat channel is never a file: all of them are under one row. The other connections stay apart until
		// a transfer says which file they are for.
		if(ui.type == dcpp::CONNECTION_TYPE_PM) {
			transfer = findTransfer(model->transfers(), QString(), ui.type);
		}
		if(!transfer) {
			const auto path = ui.type == dcpp::CONNECTION_TYPE_PM ? QString() : qs(ui.user.user->getCID().toBase32());
			transfer = model->add(std::make_unique<TransferItem>(dcpp::TTHValue(), ui.type, path, QString()));
		}
	}

	if(!conn) {
		conn = model->add(transfer, std::make_unique<ConnItem>(ui.user, ui.token, *transfer));
	}
	conn->update(ui);
	pending.insert(transfer);
}

void TransferView::updateConn(const TransferUpdate& ui) {
	if(auto* conn = findConn(model->transfers(), ui.token, ui.type)) {
		conn->update(ui);
		pending.insert(&conn->parent);
	}
}

void TransferView::removeConn(const TransferUpdate& ui) {
	auto* conn = findConn(model->transfers(), ui.token, ui.type);
	if(!conn) {
		return;
	}
	auto& transfer = conn->parent;
	model->remove(conn);
	if(transfer.conns.empty()) {
		pending.remove(&transfer);
		model->remove(&transfer);
	} else {
		pending.insert(&transfer);
	}
}

void TransferView::addHttp(const TransferUpdate& ui) {
	removeHttp(ui);
	auto item = std::make_unique<TransferItem>(dcpp::TTHValue(), dcpp::CONNECTION_TYPE_DOWNLOAD, ui.path, QString());
	item->http = true;
	item->columns[Path] = ui.path;
	const auto slash = ui.path.lastIndexOf(QLatin1Char('/'));
	item->columns[File] = slash >= 0 ? ui.path.mid(slash + 1) : ui.path;
	item->updateHttp(ui);
	model->add(std::move(item));
}

void TransferView::updateHttp(const TransferUpdate& ui) {
	for(const auto& item : model->transfers()) {
		if(item->http && item->path == ui.path) {
			item->updateHttp(ui);
			model->changed(item.get());
			return;
		}
	}
}

void TransferView::removeHttp(const TransferUpdate& ui) {
	for(const auto& item : model->transfers()) {
		if(item->http && item->path == ui.path) {
			model->remove(item.get());
			return;
		}
	}
}

void TransferView::refreshCountries() {
	auto* geo = dcpp::GeoManager::getInstance();
	const auto format = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::COUNTRY_FORMAT);
	for(const auto& transfer : model->transfers()) {
		if(transfer->http) {
			continue;
		}
		for(auto& conn : transfer->conns) {
			const auto location = geo->lookup(ss(conn->columns[Ip]));
			conn->countryCode = qs(location.code);
			conn->columns[Country] = qs(location.format(format));
		}
		pending.insert(transfer.get());
	}
	flush();
}

std::vector<TransferRow*> TransferView::selectedItems() const {
	std::vector<TransferRow*> result;
	for(const auto& index : list->selectionModel()->selectedRows()) {
		if(auto* item = model->row(proxy->mapToSource(index))) {
			result.push_back(item);
		}
	}
	return result;
}

void TransferView::disconnectSelected() {
	for(auto* item : selectedItems()) {
		item->disconnect();
	}
}

void TransferView::forceSelected() {
	for(auto* item : selectedItems()) {
		item->force();
	}
}

void TransferView::removeSelectedFromQueue() {
	for(auto* item : selectedItems()) {
		item->removeFileFromQueue();
	}
}

void TransferView::setPriority(int priority) {
	for(auto* item : selectedItems()) {
		item->setPriority(static_cast<dcpp::QueueItem::Priority>(priority));
	}
}

void TransferView::doubleClicked() {
	// The user of the row, when it has one.
	const auto items = selectedItems();
	if(items.size() != 1) {
		return;
	}
	ConnItem* conn = nullptr;
	if(items.front()->isConnection) {
		conn = static_cast<ConnItem*>(items.front());
	} else if(static_cast<TransferItem*>(items.front())->conns.size() == 1) {
		conn = static_cast<TransferItem*>(items.front())->conns.front().get();
	}
	if(conn && conn->user.user) {
		Q_EMIT privateChatRequested(qs(conn->user.user->getCID().toBase32()), qs(conn->user.hint), conn->columns[User]);
	}
}

void TransferView::contextMenu(const QPoint& position) {
	std::unique_ptr<QMenu> menu(makeMenu());
	if(menu) {
		menu->exec(list->viewport()->mapToGlobal(position));
	}
}

QMenu* TransferView::makeMenu() {
	using dcpp::QueueItem;
	const auto items = selectedItems();
	if(items.empty()) {
		return nullptr;
	}
	auto* menu = new QMenu(this);

	// The users: those of the connections chosen, and of the transfers that have just one.
	QVector<UserRow> users;
	QString hub;
	std::set<std::string> hubs;
	// Who the user commands go to: the user and the hub the connection is in.
	QVector<std::pair<QString, QString>> commandTargets;
	for(auto* item : items) {
		ConnItem* conn = nullptr;
		if(item->isConnection) {
			conn = static_cast<ConnItem*>(item);
		} else if(static_cast<TransferItem*>(item)->conns.size() == 1) {
			conn = static_cast<TransferItem*>(item)->conns.front().get();
		}
		if(!conn || !conn->user.user) {
			continue;
		}
		UserRow row;
		row.cid = qs(conn->user.user->getCID().toBase32());
		row.nick = conn->columns[User];
		row.self = conn->user.user == dcpp::ClientManager::getInstance()->getMe();
		const bool known = std::any_of(users.begin(), users.end(), [&row](const UserRow& other) { return other.cid == row.cid; });
		if(!known) {
			users.push_back(row);
			commandTargets.push_back({ row.cid, qs(conn->user.hint) });
		}
		hubs.insert(conn->user.hint);
		if(hub.isEmpty()) {
			hub = qs(conn->user.hint);
		}
	}

	if(items.size() == 1) {
		auto* item = items.front();
		QString title = item->transfer().columns[File];
		auto icon = rowIcon(item);
		if(item->isConnection || title.isEmpty()) {
			title = item->columns[User];
			icon = resIcon("User");
		}
		setMenuTitle(menu, icon, title);
	} else {
		setMenuTitle(menu, resIcon("UpDownload"), tr("%1 items").arg(items.size()));
	}

	if(!users.isEmpty()) {
		UserMenuActions actions;
		actions.privateMessage = [this, hub](const UserRow& user) { Q_EMIT privateChatRequested(user.cid, hub, user.nick); };
		auto* userMenu = makeUserMenu(menu, hub, users, actions);
		for(auto* action : userMenu->actions()) {
			menu->addAction(action);
		}
	}

	std::vector<TransferItem*> files;
	bool onlyHttp = true, onlyDownloads = true;
	for(auto* item : items) {
		auto& transfer = item->transfer();
		if(!transfer.http) {
			onlyHttp = false;
			if(!transfer.columns[File].isEmpty() && std::find(files.begin(), files.end(), &transfer) == files.end()) {
				files.push_back(&transfer);
			}
		}
		if(transfer.type != dcpp::CONNECTION_TYPE_DOWNLOAD) {
			onlyDownloads = false;
		}
	}
	auto addHashItems = [this](QMenu* where, TransferItem* transfer) {
		if(!transfer->tth) {
			return;
		}
		const auto hash = qs(transfer->tth.toBase32());
		const auto name = transfer->columns[File];
		const auto size = transfer->size;
		where->addAction(resIcon("Search"), tr("Search for alternates"), this, [this, hash] { Q_EMIT searchRequested(hash, dcpp::SearchManager::TYPE_TTH, QString()); });
		where->addAction(resIcon("Magnet"), tr("Copy magnet link to clipboard"), this, [hash, name, size] {
			QGuiApplication::clipboard()->setText(magnet::make(hash, name, size));
		});
	};
	if(files.size() == 1) {
		menu->addSeparator();
		addHashItems(menu, files.front());
	} else if(!files.empty()) {
		menu->addSeparator();
		for(auto* transfer : files) {
			addHashItems(menu->addMenu(fileIcon(transfer->columns[File]), transfer->columns[File]), transfer);
		}
	}
#ifdef Q_OS_WIN
	{
		// The file, or what there is of it while it is downloaded.
		QStringList paths;
		for(const auto* transfer : files) {
			for(const auto& path : { transfer->path, transfer->tempPath }) {
				const QFileInfo file(path);
				if(file.isAbsolute() && file.isFile()) {
					paths << path;
					break;
				}
			}
		}
		shellmenu::add(menu, paths, this);
	}
#endif

	if(!onlyHttp) {
		menu->addSeparator();
		auto* sub = menu->addMenu(tr("Set priority"));
		sub->setEnabled(onlyDownloads);
		const std::pair<QString, int> levels[] = {
			{ tr("Paused"), QueueItem::PAUSED }, { tr("Lowest"), QueueItem::LOWEST }, { tr("Low"), QueueItem::LOW },
			{ tr("Normal"), QueueItem::NORMAL }, { tr("High"), QueueItem::HIGH }, { tr("Highest"), QueueItem::HIGHEST }
		};
		for(const auto& level : levels) {
			const int value = level.second;
			sub->addAction(level.first, this, [this, value] { setPriority(value); });
		}
		menu->addSeparator();
		menu->addAction(tr("&Force attempt"), this, [this] { forceSelected(); })->setEnabled(onlyDownloads);
		menu->addSeparator();
		menu->addAction(tr("&Remove file from queue"), this, [this] { removeSelectedFromQueue(); })->setEnabled(onlyDownloads);
	}
	menu->addSeparator();
	menu->addAction(tr("&Disconnect"), this, [this] { disconnectSelected(); });
	addCopyMenu(menu, list);
	if(!commandTargets.isEmpty()) {
		QStringList hubList;
		for(const auto& address : hubs) {
			hubList << qs(address);
		}
		addUserCommands(menu, dcpp::UserCommand::CONTEXT_USER, hubList, this,
			[commandTargets](const dcpp::UserCommand& command, const LineParams& params) {
				for(const auto& target : commandTargets) {
					sendUserCommand(target.first, target.second, command, params);
				}
			});
	}
	return menu;
}

} // namespace nox
