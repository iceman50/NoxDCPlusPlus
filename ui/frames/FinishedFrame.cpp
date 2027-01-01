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

#include "FinishedFrame.h"

#include "Convert.h"
#include "Core.h"
#include "MenuTitle.h"
#include "StatusRow.h"
#include "TableState.h"
#include "UserMenu.h"
#include "WorkQueue.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"
#ifdef Q_OS_WIN
#include "win/ShellMenu.h"
#endif

#include <QAbstractItemModel>
#include <QAction>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QMenu>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QTabWidget>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <vector>

#include <dcpp/events/LogManager.h>
#include <dcpp/filelist/DirectoryListing.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/modules/FinishedItem.h>
#include <dcpp/modules/FinishedManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

namespace {

enum { SortRole = Qt::UserRole + 10, FullRole };

enum FileColumn { FileName, FilePath, FileNicks, FileTransferred, FileSize, FilePercentage, FileSpeed, FileCrc, FileTime, FileElapsed, FileColumnCount };
enum UserColumn { UserNick, UserHub, UserTransferred, UserSpeed, UserFiles, UserTime, UserElapsed, UserColumnCount };
const int maxColumns = FileColumnCount;

const bool fileNumerical[FileColumnCount] = { false, false, false, true, true, true, true, false, false, true };
const int fileWidth[FileColumnCount] = { 125, 250, 250, 80, 80, 80, 100, 80, 125, 125 };
const char* const fileName[FileColumnCount] = {
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Filename"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "Path"),
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Nicks"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "Transferred"),
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "File size"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "% transferred"),
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Speed"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "CRC Checked"),
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Time"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "Elapsed")
};

const bool userNumerical[UserColumnCount] = { false, false, true, true, false, false, true };
const int userWidth[UserColumnCount] = { 125, 125, 80, 100, 300, 125, 125 };
const char* const userName[UserColumnCount] = {
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Nick"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "Hub"),
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Transferred"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "Speed"),
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Files"), QT_TRANSLATE_NOOP("nox::FinishedFrame", "Time"),
	QT_TRANSLATE_NOOP("nox::FinishedFrame", "Elapsed")
};

QString display(const std::string& text) {
	return qs(dcpp::Text::toDisplayName(text));
}

QString clock(time_t time) {
	return qs(dcpp::Util::formatTime("%Y-%m-%d %H:%M:%S", time));
}

QString speedOf(qint64 bytesPerSecond) {
	return qs(dcpp::Util::formatBytes(bytesPerSecond) + "/s");
}

} // namespace

/** A file or a user of the lists, with what the window shows of it (a copy: the core changes its own while the window
reads). */
struct FinishedRow {
	/** The path of a file, the CID of a user. */
	QString key;
	QString text[maxColumns];
	qlonglong number[maxColumns] = {};
	bool full = true;
	qint64 transferred = 0, milliSeconds = 0, averageSpeed = 0;
	int row = -1;

	std::string file;
	dcpp::HintedUserList users;
	dcpp::HintedUser user;
	dcpp::FinishedFileItemPtr fileItem;
	dcpp::FinishedUserItemPtr userItem;

	static std::shared_ptr<FinishedRow> makeFile(const std::string& file, const dcpp::FinishedFileItemPtr& item) {
		auto row = std::make_shared<FinishedRow>();
		row->key = qs(file);
		row->file = file;
		row->fileItem = item;
		row->refresh();
		return row;
	}

	static std::shared_ptr<FinishedRow> makeUser(const dcpp::HintedUser& user, const dcpp::FinishedUserItemPtr& item) {
		auto row = std::make_shared<FinishedRow>();
		row->key = qs(user.user->getCID().toBase32());
		row->user = user;
		row->userItem = item;
		row->refresh();
		return row;
	}

	/** Reads the item again. */
	void refresh() {
		auto lock = dcpp::FinishedManager::getInstance()->lock();
		if(fileItem) {
			const auto& e = *fileItem;
			text[FileName] = qs(dcpp::Util::getFileName(file));
			text[FilePath] = qs(dcpp::Util::getFilePath(file));
			text[FileSize] = qs(dcpp::Util::formatBytes(e.getFileSize()));
			number[FileSize] = e.getFileSize();
			dcpp::StringList nicks;
			users = e.getUsers();
			for(const auto& i : users) {
				nicks.push_back(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(i.user->getCID())));
			}
			text[FileNicks] = display(dcpp::Util::toString(nicks));
			text[FileTransferred] = qs(dcpp::Util::formatBytes(e.getTransferred()));
			number[FileTransferred] = e.getTransferred();
			const double percentage = e.getTransferredPercentage();
			text[FilePercentage] = qs(dcpp::Util::toString(percentage) + '%');
			number[FilePercentage] = qRound64(percentage * 1000);
			text[FileSpeed] = speedOf(e.getAverageSpeed());
			number[FileSpeed] = e.getAverageSpeed();
			text[FileCrc] = e.getCrc32Checked() ? QCoreApplication::translate("nox::FinishedFrame", "Yes") : QCoreApplication::translate("nox::FinishedFrame", "No");
			text[FileTime] = clock(e.getTime());
			number[FileTime] = static_cast<qlonglong>(e.getTime());
			text[FileElapsed] = qs(dcpp::Util::formatSeconds(e.getMilliSeconds() / 1000));
			number[FileElapsed] = e.getMilliSeconds();
			full = e.isFull();
			transferred = e.getTransferred();
			milliSeconds = e.getMilliSeconds();
			averageSpeed = e.getAverageSpeed();
		} else if(userItem) {
			const auto& e = *userItem;
			const auto& cid = user.user->getCID();
			auto* clients = dcpp::ClientManager::getInstance();
			text[UserNick] = display(dcpp::Util::toString(clients->getNicks(cid)));
			text[UserHub] = display(dcpp::Util::toString(clients->getHubNames(cid)));
			text[UserTransferred] = qs(dcpp::Util::formatBytes(e.getTransferred()));
			number[UserTransferred] = e.getTransferred();
			text[UserSpeed] = speedOf(e.getAverageSpeed());
			number[UserSpeed] = e.getAverageSpeed();
			text[UserFiles] = qs(dcpp::Util::toString(e.getFiles()));
			text[UserTime] = clock(e.getTime());
			number[UserTime] = static_cast<qlonglong>(e.getTime());
			text[UserElapsed] = qs(dcpp::Util::formatSeconds(e.getMilliSeconds() / 1000));
			number[UserElapsed] = e.getMilliSeconds();
			transferred = e.getTransferred();
			milliSeconds = e.getMilliSeconds();
			averageSpeed = e.getAverageSpeed();
		}
	}
};

/** The rows of one grouping. */
class FinishedModel : public QAbstractTableModel {
public:
	FinishedModel(bool byUser, QObject* parent) : QAbstractTableModel(parent), byUser(byUser) { }

	int columns() const { return byUser ? int(UserColumnCount) : int(FileColumnCount); }
	FinishedRow* rowAt(int row) const { return row >= 0 && row < static_cast<int>(rows.size()) ? rows[row].get() : nullptr; }
	FinishedRow* find(const QString& key) const {
		const auto it = byKey.constFind(key);
		return it == byKey.constEnd() ? nullptr : it.value();
	}

	void add(const std::shared_ptr<FinishedRow>& row) {
		const int at = static_cast<int>(rows.size());
		beginInsertRows(QModelIndex(), at, at);
		row->row = at;
		rows.push_back(row);
		byKey.insert(row->key, row.get());
		endInsertRows();
	}

	void refresh(FinishedRow* row) {
		row->refresh();
		Q_EMIT dataChanged(index(row->row, 0), index(row->row, columns() - 1));
	}

	void remove(const QString& key) {
		auto* row = find(key);
		if(!row) {
			return;
		}
		const int at = row->row;
		beginRemoveRows(QModelIndex(), at, at);
		byKey.remove(key);
		rows.erase(rows.begin() + at);
		for(int i = at; i < static_cast<int>(rows.size()); ++i) {
			rows[i]->row = i;
		}
		endRemoveRows();
	}

	void clear() {
		beginResetModel();
		rows.clear();
		byKey.clear();
		endResetModel();
	}

	int rowCount(const QModelIndex& parent = QModelIndex()) const override {
		return parent.isValid() ? 0 : static_cast<int>(rows.size());
	}

	int columnCount(const QModelIndex& parent = QModelIndex()) const override {
		return parent.isValid() ? 0 : columns();
	}

	bool numerical(int column) const { return byUser ? userNumerical[column] : fileNumerical[column]; }

	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
		if(orientation != Qt::Horizontal || section < 0 || section >= columns()) {
			return QVariant();
		}
		if(role == Qt::DisplayRole) {
			return QCoreApplication::translate("nox::FinishedFrame", byUser ? userName[section] : fileName[section]);
		}
		if(role == Qt::TextAlignmentRole && numerical(section)) {
			return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
		}
		return QVariant();
	}

	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
		auto* row = index.isValid() ? rowAt(index.row()) : nullptr;
		if(!row) {
			return QVariant();
		}
		const int column = index.column();
		switch(role) {
		case Qt::DisplayRole: return row->text[column];
		case Qt::DecorationRole: return column == 0 ? QVariant(byUser ? resIcon("User") : fileIcon(row->key)) : QVariant();
		case Qt::TextAlignmentRole: return numerical(column) ? QVariant(static_cast<int>(Qt::AlignRight | Qt::AlignVCenter)) : QVariant();
		case Qt::ToolTipRole: return !byUser && (column == FileName || column == FilePath) ? QVariant(row->key) : QVariant();
		case SortRole:
			// The time sorts by the moment, the other numbers by their value.
			return numerical(column) || (byUser ? column == UserTime : column == FileTime) ? QVariant(row->number[column]) : QVariant(row->text[column]);
		case FullRole: return row->full;
		}
		return QVariant();
	}

private:
	bool byUser;
	std::vector<std::shared_ptr<FinishedRow>> rows;
	QHash<QString, FinishedRow*> byKey;
};

/** Sorts, and (for the downloads) lets the fully downloaded files through only. */
class FinishedProxy : public QSortFilterProxyModel {
public:
	explicit FinishedProxy(QObject* parent) : QSortFilterProxyModel(parent) {
		setSortRole(SortRole);
		setSortCaseSensitivity(Qt::CaseInsensitive);
		setDynamicSortFilter(true);
	}

	void setOnlyFull(bool on) {
		if(on != only) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
			beginFilterChange();
			only = on;
			endFilterChange();
#else
			only = on;
			invalidateFilter();
#endif
		}
	}

	FinishedRow* rowAt(const QModelIndex& index) const {
		return static_cast<FinishedModel*>(sourceModel())->rowAt(mapToSource(index).row());
	}

protected:
	bool filterAcceptsRow(int sourceRow, const QModelIndex&) const override {
		if(!only) {
			return true;
		}
		auto* row = static_cast<FinishedModel*>(sourceModel())->rowAt(sourceRow);
		return !row || row->full;
	}

private:
	bool only = false;
};

class FinishedFrame::Listener : public dcpp::FinishedManagerListener {
public:
	Listener(FinishedFrame* owner, bool upload) : owner(owner), queue(new WorkQueue(owner)), upload(upload) {
		dcpp::FinishedManager::getInstance()->addListener(this);
	}
	~Listener() override { dcpp::FinishedManager::getInstance()->removeListener(this); }

private:
	void post(std::function<void (FinishedFrame*)> work) {
		queue->add([o = owner, work = std::move(work)] { work(o); });
	}

	// The rows are made on the thread of the window: the items belong to the core and change under its lock.
	void on(dcpp::FinishedManagerListener::AddedFile, bool up, const std::string& file, const dcpp::FinishedFileItemPtr& item) noexcept override {
		if(up == upload) {
			post([file, item](FinishedFrame* frame) { frame->onAdded(false, FinishedRow::makeFile(file, item)); });
		}
	}
	void on(dcpp::FinishedManagerListener::AddedUser, bool up, const dcpp::HintedUser& user, const dcpp::FinishedUserItemPtr& item) noexcept override {
		if(up == upload) {
			post([user, item](FinishedFrame* frame) { frame->onAdded(true, FinishedRow::makeUser(user, item)); });
		}
	}
	void on(dcpp::FinishedManagerListener::UpdatedFile, bool up, const std::string& file, const dcpp::FinishedFileItemPtr&) noexcept override {
		if(up == upload) {
			const auto key = qs(file);
			post([key](FinishedFrame* frame) { frame->onUpdated(false, key); });
		}
	}
	void on(dcpp::FinishedManagerListener::UpdatedUser, bool up, const dcpp::HintedUser& user) noexcept override {
		if(up == upload) {
			const auto key = qs(user.user->getCID().toBase32());
			post([key](FinishedFrame* frame) { frame->onUpdated(true, key); });
		}
	}
	void on(dcpp::FinishedManagerListener::RemovedFile, bool up, const std::string& file) noexcept override {
		if(up == upload) {
			const auto key = qs(file);
			post([key](FinishedFrame* frame) { frame->onRemoved(false, key); });
		}
	}
	void on(dcpp::FinishedManagerListener::RemovedUser, bool up, const dcpp::HintedUser& user) noexcept override {
		if(up == upload) {
			const auto key = qs(user.user->getCID().toBase32());
			post([key](FinishedFrame* frame) { frame->onRemoved(true, key); });
		}
	}
	void on(dcpp::FinishedManagerListener::RemovedAll, bool up) noexcept override {
		if(up == upload) {
			post([](FinishedFrame* frame) { frame->onRemovedAll(); });
		}
	}

	FinishedFrame* owner;
	WorkQueue* queue;
	bool upload;
};

namespace {

/** What the setting of a table is called for the window of the downloads or of the uploads. */
struct TableSettings {
	dcpp::SettingsManager::StrSetting order, widths;
	dcpp::SettingsManager::IntSetting sort;
};

TableSettings filesSettings(bool upload) {
	return upload
		? TableSettings { dcpp::SettingsManager::FINISHED_UL_FILES_ORDER, dcpp::SettingsManager::FINISHED_UL_FILES_WIDTHS, dcpp::SettingsManager::FINISHED_UL_FILES_SORT }
		: TableSettings { dcpp::SettingsManager::FINISHED_DL_FILES_ORDER, dcpp::SettingsManager::FINISHED_DL_FILES_WIDTHS, dcpp::SettingsManager::FINISHED_DL_FILES_SORT };
}

TableSettings usersSettings(bool upload) {
	return upload
		? TableSettings { dcpp::SettingsManager::FINISHED_UL_USERS_ORDER, dcpp::SettingsManager::FINISHED_UL_USERS_WIDTHS, dcpp::SettingsManager::FINISHED_UL_USERS_SORT }
		: TableSettings { dcpp::SettingsManager::FINISHED_DL_USERS_ORDER, dcpp::SettingsManager::FINISHED_DL_USERS_WIDTHS, dcpp::SettingsManager::FINISHED_DL_USERS_SORT };
}

QTreeView* makeTable(QWidget* parent, const char* name, QSortFilterProxyModel* proxy, int columns, const int* widths, const TableSettings& settings, int timeColumn) {
	auto* view = new QTreeView(parent);
	view->setObjectName(QString::fromLatin1(name));
	view->setModel(proxy);
	view->setRootIsDecorated(false);
	view->setSortingEnabled(true);
	view->setSelectionMode(QAbstractItemView::ExtendedSelection);
	view->setSelectionBehavior(QAbstractItemView::SelectRows);
	view->setContextMenuPolicy(Qt::CustomContextMenu);
	view->setUniformRowHeights(true);
	view->setAllColumnsShowFocus(true);
	for(int i = 0; i < columns; ++i) {
		view->header()->resizeSection(i, widths[i]);
	}
	auto* manager = dcpp::SettingsManager::getInstance();
	restoreColumns(view->header(), qs(manager->get(settings.order)), qs(manager->get(settings.widths)));
	manager->setDefault(settings.sort, tableSortSetting(timeColumn, true));
	restoreSort(view, manager->get(settings.sort));
	return view;
}

void saveTable(QTreeView* view, const TableSettings& settings) {
	auto* manager = dcpp::SettingsManager::getInstance();
	manager->set(settings.order, ss(columnOrder(view->header())));
	manager->set(settings.widths, ss(columnWidths(view->header())));
	manager->set(settings.sort, sortSetting(view));
}

} // namespace

const char* FinishedFrame::idOf(bool upload) {
	return upload ? "FinishedUL" : "FinishedDL";
}

FinishedFrame::FinishedFrame(bool upload, QWidget* parent) : Frame(QString::fromLatin1(idOf(upload)), parent), upload(upload) {
	setTitle(upload ? tr("Finished Uploads") : tr("Finished Downloads"));
	setIcon(resIcon(upload ? "FinishedUL" : "FinishedDL"));
	const char* help = upload ? "IDH_FINISHED_UL" : "IDH_FINISHED_DL";
	setHelpId(help);
	auto* manager = dcpp::SettingsManager::getInstance();

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);

	tabs = new QTabWidget(this);
	tabs->setObjectName(QStringLiteral("finishedTabs"));
	fileModel = new FinishedModel(false, this);
	userModel = new FinishedModel(true, this);
	fileProxy = new FinishedProxy(this);
	fileProxy->setSourceModel(fileModel);
	userProxy = new FinishedProxy(this);
	userProxy->setSourceModel(userModel);
	files = makeTable(tabs, "finishedFiles", fileProxy, FileColumnCount, fileWidth, filesSettings(upload), FileTime);
	users = makeTable(tabs, "finishedUsers", userProxy, UserColumnCount, userWidth, usersSettings(upload), UserTime);
	files->setAccessibleName(tr("Files"));
	users->setAccessibleName(tr("Users"));
	setHelp(files, help);
	setHelp(users, help);
	tabs->addTab(files, resIcon("GroupedByFiles"), tr("Grouped by files"));
	tabs->addTab(users, resIcon("GroupedByUsers"), tr("Grouped by users"));
	outer->addWidget(tabs, 1);

	// The status bar of the window: the switch of the downloads, then what the list in view comes to.
	{
		auto* row = new StatusRow(this);
		row->setContentsMargins(4, 0, 4, 2);
		if(!upload) {
			onlyFull = new QCheckBox(tr("Only show fully downloaded files"), this);
			onlyFull->setObjectName(QStringLiteral("onlyFull"));
			onlyFull->setChecked(manager->get(dcpp::SettingsManager::FINISHED_DL_ONLY_FULL));
			setHelp(onlyFull, "IDH_FINISHED_DL_ONLY_FULL");
			row->addLeadingWidget(onlyFull);
			fileProxy->setOnlyFull(onlyFull->isChecked());
		}
		connect(row->message(), &StatusMessage::doubleClicked, this, [upload] {
			QDesktopServices::openUrl(QUrl::fromLocalFile(qs(dcpp::Util::validateFileName(
				dcpp::LogManager::getInstance()->getPath(upload ? dcpp::LogManager::UPLOAD : dcpp::LogManager::DOWNLOAD)))));
		});
		const auto addCell = [row](const char* name, const char* help) {
			auto* cell = row->addCell(name);
			setHelp(cell, help);
			return cell;
		};
		countLabel = addCell("count", upload ? "IDH_FINISHED_UL_COUNT" : "IDH_FINISHED_DL_COUNT");
		bytesLabel = addCell("bytes", upload ? "IDH_FINISHED_UL_BYTES" : "IDH_FINISHED_DL_BYTES");
		speedLabel = addCell("speed", upload ? "IDH_FINISHED_UL_SPEED" : "IDH_FINISHED_DL_SPEED");
		outer->addWidget(row);
	}
	if(onlyFull) {
		connect(onlyFull, &QCheckBox::toggled, this, [this](bool on) {
			dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::FINISHED_DL_ONLY_FULL, on);
			fileProxy->setOnlyFull(on);
			updateStatus();
		});
		// The switch is about the files, so it is only there for them.
		connect(tabs, &QTabWidget::currentChanged, this, [this](int tab) { onlyFull->setVisible(tab == 0); });
	}
	connect(tabs, &QTabWidget::currentChanged, this, [this] { updateStatus(); });
	connect(files, &QTreeView::customContextMenuRequested, this, [this](const QPoint& position) {
		std::unique_ptr<QMenu> menu(makeFilesMenu());
		if(menu) {
			menu->exec(files->viewport()->mapToGlobal(position));
		}
	});
	connect(users, &QTreeView::customContextMenuRequested, this, [this](const QPoint& position) {
		std::unique_ptr<QMenu> menu(makeUsersMenu());
		if(menu) {
			menu->exec(users->viewport()->mapToGlobal(position));
		}
	});
	connect(files, &QTreeView::doubleClicked, this, [this] { openChosen(); });

	auto shortcut = [this](QWidget* where, const QKeySequence& keys, std::function<void ()> work) {
		auto* s = new QShortcut(keys, where);
		s->setContext(Qt::WidgetShortcut);
		connect(s, &QShortcut::activated, this, std::move(work));
	};
	shortcut(files, QKeySequence(Qt::Key_Return), [this] { openChosen(); });
	shortcut(files, QKeySequence(Qt::Key_Enter), [this] { openChosen(); });
	shortcut(files, QKeySequence(QKeySequence::Delete), [this] { removeChosenFiles(); });
	shortcut(users, QKeySequence(QKeySequence::Delete), [this] { removeChosenUsers(); });

	// Listen and read what the core keeps in one locked step, so that nothing is lost or listed twice in between.
	auto* finished = dcpp::FinishedManager::getInstance();
	{
		auto lock = finished->lock();
		listener = std::make_unique<Listener>(this, upload);
		for(const auto& item : finished->getMapByFile(upload)) {
			fileModel->add(FinishedRow::makeFile(item.first, item.second));
		}
		for(const auto& item : finished->getMapByUser(upload)) {
			userModel->add(FinishedRow::makeUser(item.first, item.second));
		}
	}
	updateStatus();
	if(onlyFull) {
		onlyFull->setVisible(tabs->currentIndex() == 0);
	}
}

FinishedFrame::~FinishedFrame() {
	// Nothing more is told to the window once it goes.
	listener.reset();
	saveTable(files, filesSettings(upload));
	saveTable(users, usersSettings(upload));
	if(onlyFull) {
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::FINISHED_DL_ONLY_FULL, onlyFull->isChecked());
	}
}

int FinishedFrame::fileCount() const {
	return fileProxy->rowCount();
}

int FinishedFrame::userCount() const {
	return userProxy->rowCount();
}

QString FinishedFrame::statusText(int item) const {
	switch(item) {
	case 0: return countLabel->text();
	case 1: return bytesLabel->text();
	case 2: return speedLabel->text();
	}
	return QString();
}

void FinishedFrame::updateStatus() {
	// What the list in view comes to.
	const bool byUser = tabs->currentIndex() == 1;
	auto* proxy = byUser ? userProxy : fileProxy;
	qint64 bytes = 0, time = 0;
	const int count = proxy->rowCount();
	for(int i = 0; i < count; ++i) {
		if(auto* row = proxy->rowAt(proxy->index(i, 0))) {
			bytes += row->transferred;
			time += row->milliSeconds;
		}
	}
	countLabel->setText(count == 1 ? tr("%1 item").arg(count) : tr("%1 items").arg(count));
	bytesLabel->setText(qs(dcpp::Util::formatBytes(bytes)));
	speedLabel->setText(tr("%1/s").arg(qs(dcpp::Util::formatBytes(time > 0 ? bytes * 1000 / time : 0))));
}

void FinishedFrame::onAdded(bool byUser, const std::shared_ptr<FinishedRow>& row) {
	auto* model = byUser ? userModel : fileModel;
	if(model->find(row->key)) {
		// A file that is there already is only updated.
		onUpdated(byUser, row->key);
		return;
	}
	model->add(row);
	updateStatus();
	if(!byUser) {
		markDirty(upload ? dcpp::SettingsManager::BOLD_FINISHED_UPLOADS : dcpp::SettingsManager::BOLD_FINISHED_DOWNLOADS);
	}
}

void FinishedFrame::onUpdated(bool byUser, const QString& key) {
	auto* model = byUser ? userModel : fileModel;
	if(auto* row = model->find(key)) {
		model->refresh(row);
		updateStatus();
	}
}

void FinishedFrame::onRemoved(bool byUser, const QString& key) {
	(byUser ? userModel : fileModel)->remove(key);
	updateStatus();
}

void FinishedFrame::onRemovedAll() {
	fileModel->clear();
	userModel->clear();
	updateStatus();
}

namespace {

std::vector<FinishedRow*> chosen(QTreeView* view, FinishedProxy* proxy) {
	std::vector<FinishedRow*> result;
	const auto rows = view->selectionModel()->selectedRows();
	for(const auto& index : rows) {
		if(auto* row = proxy->rowAt(index)) {
			result.push_back(row);
		}
	}
	return result;
}

UserRow userRowOf(const dcpp::HintedUser& user) {
	UserRow row;
	auto* clients = dcpp::ClientManager::getInstance();
	row.cid = qs(user.user->getCID().toBase32());
	const auto nicks = clients->getNicks(user.user->getCID());
	row.nick = nicks.empty() ? row.cid : display(nicks.front());
	row.self = user.user == clients->getMe();
	return row;
}

} // namespace

bool FinishedFrame::focusFile(const QString& file) {
	for(int i = 0; i < fileProxy->rowCount(); ++i) {
		const auto index = fileProxy->index(i, 0);
		if(auto* row = fileProxy->rowAt(index); row && row->key == file) {
			tabs->setCurrentIndex(0);
			files->selectionModel()->select(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
			files->setCurrentIndex(index);
			files->scrollTo(index);
			return true;
		}
	}
	return false;
}

QMenu* FinishedFrame::makeFilesMenu() {
	return makeMenu(false);
}

QMenu* FinishedFrame::makeUsersMenu() {
	return makeMenu(true);
}

QMenu* FinishedFrame::makeMenu(bool byUser) {
	auto rows = chosen(byUser ? users : files, byUser ? userProxy : fileProxy);
	if(rows.empty()) {
		return nullptr;
	}
	auto* menu = new QMenu(this);
	if(rows.size() == 1) {
		setMenuTitle(menu, byUser ? resIcon("User") : fileIcon(rows.front()->text[0]), rows.front()->text[0]);
	} else {
		setMenuTitle(menu, byUser ? resIcon("Users") : icon(), byUser ? tr("%1 users").arg(rows.size()) : tr("%1 files").arg(rows.size()));
	}

	if(!byUser) {
		bool allExist = true, compressed = false;
		for(auto* row : rows) {
			allExist = allExist && QFileInfo::exists(row->key);
			const auto ext = qs(dcpp::Util::getFileExt(row->file)).toLower();
			compressed = compressed || ext == QLatin1String(".bz2") || ext == QLatin1String(".zst");
		}
		menu->addAction(tr("&View as text"), this, [this] { viewAsText(); })->setEnabled(allExist && !compressed);
		auto* open = menu->addAction(tr("&Open"), this, [this] { openChosen(); });
		open->setEnabled(allExist);
		QFont bold = open->font();
		bold.setBold(true);
		open->setFont(bold);
		menu->addAction(tr("Open &folder"), this, [this] { openFolder(); });
		menu->addSeparator();
		menu->addAction(tr("&Remove"), this, [this] { removeChosenFiles(); });
		menu->addAction(tr("Remove &all"), this, [this] { removeAll(); });
	} else {
		menu->addAction(tr("&Remove"), this, [this] { removeChosenUsers(); });
		menu->addAction(tr("Remove &all"), this, [this] { removeAll(); });
	}

	// The users of what is chosen: those that sent or got the files, or the ones listed.
	QVector<UserRow> list;
	QString hub;
	for(auto* row : rows) {
		const dcpp::HintedUserList one = byUser ? dcpp::HintedUserList { row->user } : row->users;
		for(const auto& user : one) {
			if(!user.user) {
				continue;
			}
			auto entry = userRowOf(user);
			const bool known = std::any_of(list.begin(), list.end(), [&entry](const UserRow& other) { return other.cid == entry.cid; });
			if(!known) {
				list.push_back(entry);
			}
			if(hub.isEmpty()) {
				hub = qs(user.hint);
			}
		}
	}
	if(!list.isEmpty()) {
		menu->addSeparator();
		UserMenuActions actions;
		actions.privateMessage = [this, hub](const UserRow& user) { Q_EMIT privateChatRequested(user.cid, hub, user.nick); };
		auto* userMenu = makeUserMenu(menu, hub, list, actions);
		for(auto* action : userMenu->actions()) {
			menu->addAction(action);
		}
	}
#ifdef Q_OS_WIN
	if(!byUser) {
		QStringList paths;
		for(auto* row : rows) {
			if(QFileInfo::exists(row->key)) {
				paths << row->key;
			}
		}
		shellmenu::add(menu, paths, this);
	}
#endif
	addCopyMenu(menu, byUser ? users : files);
	return menu;
}

void FinishedFrame::viewAsText() {
	for(auto* row : chosen(files, fileProxy)) {
		Q_EMIT textRequested(row->key);
	}
}

void FinishedFrame::openChosen() {
	for(auto* row : chosen(files, fileProxy)) {
		// Our own file list, or a list of somebody else that we saved: the window of file lists. The rest is a file for the system.
		if(upload && row->file == dcpp::ShareManager::getInstance()->getOwnListFile()) {
			Q_EMIT ownListRequested();
			continue;
		}
		if(auto user = dcpp::DirectoryListing::getUserFromFilename(row->file)) {
			const auto found = std::find_if(row->users.begin(), row->users.end(), [&user](const dcpp::HintedUser& u) { return u.user == user; });
			if(found != row->users.end()) {
				const auto info = userRowOf(*found);
				Q_EMIT listFileRequested(row->key, info.cid, qs(found->hint), info.nick);
				continue;
			}
		}
		QDesktopServices::openUrl(QUrl::fromLocalFile(row->key));
	}
}

void FinishedFrame::openFolder() {
	for(auto* row : chosen(files, fileProxy)) {
		QDesktopServices::openUrl(QUrl::fromLocalFile(qs(dcpp::Util::getFilePath(row->file))));
	}
}

void FinishedFrame::removeChosenFiles() {
	// The rows go when the core tells that they are gone.
	for(auto* row : chosen(files, fileProxy)) {
		dcpp::FinishedManager::getInstance()->remove(upload, row->file);
	}
}

void FinishedFrame::removeChosenUsers() {
	for(auto* row : chosen(users, userProxy)) {
		dcpp::FinishedManager::getInstance()->remove(upload, row->user);
	}
}

void FinishedFrame::removeAll() {
	dcpp::FinishedManager::getInstance()->removeAll(upload);
}

} // namespace nox
