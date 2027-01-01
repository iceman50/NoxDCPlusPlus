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

#include "QueueFrame.h"

#include "Convert.h"
#include "Core.h"
#include "FileDialogs.h"
#include "MagnetDialog.h"
#include "MenuTitle.h"
#include "StatusRow.h"
#include "TableState.h"
#include "WorkQueue.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMenu>
#include <QMessageBox>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <map>

#include <dcpp/core/version.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

const char* const QueueFrame::id = "Queue";

namespace {

enum Column { Target, Status, Size, Downloaded, Priority, Users, Path, ExactSize, Errors, Added, Tth, Type, ColumnCount };
const bool numericalColumn[ColumnCount] = { false, false, true, true, false, false, false, true, false, false, false, false };
const int columnWidth[ColumnCount] = { 200, 300, 80, 110, 75, 200, 200, 100, 200, 100, 300, 60 };
const char* const columnName[ColumnCount] = {
	QT_TRANSLATE_NOOP("nox::QueueFrame", "Filename"), QT_TRANSLATE_NOOP("nox::QueueFrame", "Status"),
	QT_TRANSLATE_NOOP("nox::QueueFrame", "Size"), QT_TRANSLATE_NOOP("nox::QueueFrame", "Downloaded"),
	QT_TRANSLATE_NOOP("nox::QueueFrame", "Priority"), QT_TRANSLATE_NOOP("nox::QueueFrame", "Users"),
	QT_TRANSLATE_NOOP("nox::QueueFrame", "Path"), QT_TRANSLATE_NOOP("nox::QueueFrame", "Exact size"),
	QT_TRANSLATE_NOOP("nox::QueueFrame", "Errors"), QT_TRANSLATE_NOOP("nox::QueueFrame", "Added"),
	QT_TRANSLATE_NOOP("nox::QueueFrame", "TTH"), QT_TRANSLATE_NOOP("nox::QueueFrame", "Type")
};

enum { SortRole = Qt::UserRole + 10 };
enum ItemStatus { Waiting, Running, Finished };

QString tr(const char* text) {
	return QCoreApplication::translate("nox::QueueFrame", text);
}

QString display(const std::string& text) {
	return qs(dcpp::Text::toDisplayName(text));
}

QString nicksOf(const dcpp::HintedUser& user) {
	return display(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(user.user->getCID())));
}

} // namespace

/** A file of the queue, with what the window shows of it. */
struct QueueEntry {
	QString target, path, name;
	qint64 size = 0, downloaded = 0, added = 0;
	int priority = 0, status = Waiting, flags = 0;
	dcpp::TTHValue tth;
	dcpp::QueueItem::SourceList sources, badSources;
	/** The row in the list of the window; -1 when it is not shown. */
	int row = -1;
	bool stale = true;
	QString columns[ColumnCount];

	static std::shared_ptr<QueueEntry> make(const dcpp::QueueItem& qi) {
		auto entry = std::make_shared<QueueEntry>();
		entry->target = qs(qi.getTarget());
		entry->path = qs(dcpp::Util::getFilePath(qi.getTarget()));
		entry->name = qs(dcpp::Util::getFileName(qi.getTarget()));
		entry->size = qi.getSize();
		entry->added = static_cast<qint64>(qi.getAdded());
		entry->tth = qi.getTTH();
		entry->flags = qi.getFlags();
		entry->assign(qi);
		return entry;
	}

	/** What changes while the file is in the queue. */
	void assign(const dcpp::QueueItem& qi) {
		priority = qi.getPriority();
		status = qi.isRunning() ? Running : qi.isFinished() ? Finished : Waiting;
		downloaded = qi.getDownloadedBytes();
		sources = qi.getSources();
		badSources = qi.getBadSources();
		stale = true;
	}

	bool isList() const { return (flags & dcpp::QueueItem::FLAG_USER_LIST) != 0; }
	qint64 countedSize() const { return std::max<qint64>(size, 0); }

	const QString& column(int c) {
		if(stale) {
			update();
		}
		return columns[c];
	}

	void update() {
		using dcpp::QueueItem;
		using dcpp::Util;
		stale = false;
		columns[Target] = name;

		int online = 0;
		QStringList users;
		for(const auto& source : sources) {
			if(source.getUser().user->isOnline()) {
				++online;
			}
			const auto nicks = nicksOf(source.getUser());
			users << (source.getQueuePosition() ? tr("%1 (queued: %2)").arg(nicks).arg(source.getQueuePosition()) : nicks);
		}
		columns[Users] = users.isEmpty() ? tr("No users") : users.join(QStringLiteral(", "));

		if(status == Waiting) {
			if(online > 0) {
				columns[Status] = sources.size() == 1 ? tr("Waiting (User online)")
					: tr("Waiting (%1 of %2 users online)").arg(online).arg(sources.size());
			} else if(sources.empty()) {
				columns[Status] = tr("No users to download from");
			} else if(sources.size() == 1) {
				columns[Status] = tr("User offline");
			} else {
				columns[Status] = tr("All %1 users offline").arg(sources.size());
			}
		} else if(status == Running) {
			columns[Status] = tr("Running...");
		} else {
			columns[Status] = tr("Finished");
		}

		columns[Size] = size == -1 ? tr("Unknown") : qs(Util::formatBytes(size));
		columns[ExactSize] = size == -1 ? tr("Unknown") : qs(Util::formatExactSize(size));
		columns[Downloaded] = size > 0 ? qs(Util::formatBytes(downloaded) + " (" + Util::toString(static_cast<double>(downloaded) * 100.0 / static_cast<double>(size)) + "%)") : QString();

		switch(priority) {
		case QueueItem::PAUSED: columns[Priority] = tr("Paused"); break;
		case QueueItem::LOWEST: columns[Priority] = tr("Lowest"); break;
		case QueueItem::LOW: columns[Priority] = tr("Low"); break;
		case QueueItem::NORMAL: columns[Priority] = tr("Normal"); break;
		case QueueItem::HIGH: columns[Priority] = tr("High"); break;
		case QueueItem::HIGHEST: columns[Priority] = tr("Highest"); break;
		default: columns[Priority].clear(); break;
		}

		columns[Path] = path;

		QStringList errors;
		for(const auto& source : badSources) {
			if(source.isSet(QueueItem::Source::FLAG_REMOVED)) {
				continue;
			}
			QString why;
			if(source.isSet(QueueItem::Source::FLAG_FILE_NOT_AVAILABLE)) {
				why = tr("File not available");
			} else if(source.isSet(QueueItem::Source::FLAG_PASSIVE)) {
				why = tr("Passive user");
			} else if(source.isSet(QueueItem::Source::FLAG_CRC_FAILED)) {
				why = tr("CRC32 inconsistency (SFV-Check)");
			} else if(source.isSet(QueueItem::Source::FLAG_BAD_TREE)) {
				why = tr("Full tree does not match TTH root");
			} else if(source.isSet(QueueItem::Source::FLAG_NO_TREE)) {
				why = tr("No full tree available");
			} else if(source.isSet(QueueItem::Source::FLAG_SLOW_SOURCE)) {
				why = tr("Source too slow");
			} else if(source.isSet(QueueItem::Source::FLAG_NO_TTHF)) {
				why = tr("Remote client does not fully support TTH - cannot download");
			} else if(source.isSet(QueueItem::Source::FLAG_UNTRUSTED)) {
				why = tr("User certificate not trusted");
			} else if(source.isSet(QueueItem::Source::FLAG_UNENCRYPTED)) {
				why = tr("Remote ADC client does not use TLS encryption");
			}
			errors << nicksOf(source.getUser()) + QStringLiteral(" (") + why + QLatin1Char(')');
		}
		columns[Errors] = errors.isEmpty() ? tr("No errors") : errors.join(QStringLiteral(", "));

		columns[Added] = qs(Util::formatTime("%Y-%m-%d %H:%M", static_cast<time_t>(added)));
		columns[Tth] = tth ? qs(tth.toBase32()) : QString();
		if((flags & (QueueItem::FLAG_USER_LIST | QueueItem::FLAG_PARTIAL_LIST)) != 0) {
			columns[Type] = tr("File List");
		} else {
			columns[Type] = qs(Util::getFileExt(ss(target)));
			if(columns[Type].startsWith(QLatin1Char('.'))) {
				columns[Type].remove(0, 1);
			}
		}
	}

	QVariant sortKey(int column) {
		switch(column) {
		case Size: case ExactSize: return static_cast<qlonglong>(size);
		case Priority: return priority;
		case Downloaded: return static_cast<qlonglong>(downloaded);
		case Added: return static_cast<qlonglong>(added);
		default: return this->column(column);
		}
	}
};

/** The files shown on the right: a flat list of the files of one folder (all of them when there is no tree). */
class QueueFilesModel : public QAbstractTableModel {
public:
	using QAbstractTableModel::QAbstractTableModel;

	QueueEntry* entry(const QModelIndex& index) const {
		return index.isValid() && index.row() < static_cast<int>(rows.size()) ? rows[static_cast<size_t>(index.row())] : nullptr;
	}

	void setRows(std::vector<QueueEntry*> list) {
		beginResetModel();
		for(auto* old : rows) {
			old->row = -1;
		}
		rows = std::move(list);
		for(size_t i = 0; i < rows.size(); ++i) {
			rows[i]->row = static_cast<int>(i);
		}
		endResetModel();
	}

	void add(QueueEntry* entry) {
		const int row = static_cast<int>(rows.size());
		beginInsertRows(QModelIndex(), row, row);
		entry->row = row;
		rows.push_back(entry);
		endInsertRows();
	}

	void remove(QueueEntry* entry) {
		const int row = entry->row;
		if(row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<size_t>(row)] != entry) {
			return;
		}
		beginRemoveRows(QModelIndex(), row, row);
		rows.erase(rows.begin() + row);
		entry->row = -1;
		for(size_t i = static_cast<size_t>(row); i < rows.size(); ++i) {
			rows[i]->row = static_cast<int>(i);
		}
		endRemoveRows();
	}

	void changed(QueueEntry* entry) {
		if(entry->row >= 0) {
			Q_EMIT dataChanged(index(entry->row, 0), index(entry->row, ColumnCount - 1));
		}
	}

	int rowCount(const QModelIndex& parent = QModelIndex()) const override {
		return parent.isValid() ? 0 : static_cast<int>(rows.size());
	}

	int columnCount(const QModelIndex& parent = QModelIndex()) const override {
		return parent.isValid() ? 0 : ColumnCount;
	}

	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
		if(orientation != Qt::Horizontal || section < 0 || section >= ColumnCount) {
			return QVariant();
		}
		if(role == Qt::DisplayRole) {
			return QCoreApplication::translate("nox::QueueFrame", columnName[section]);
		}
		if(role == Qt::TextAlignmentRole && numericalColumn[section]) {
			return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
		}
		return QVariant();
	}

	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
		auto* e = entry(index);
		if(!e) {
			return QVariant();
		}
		const int column = index.column();
		switch(role) {
		case Qt::DisplayRole: return e->column(column);
		case Qt::DecorationRole: return column == Target ? QVariant(fileIcon(e->target)) : QVariant();
		case Qt::TextAlignmentRole: return numericalColumn[column] ? QVariant(static_cast<int>(Qt::AlignRight | Qt::AlignVCenter)) : QVariant();
		case SortRole: return e->sortKey(column);
		case Qt::ToolTipRole: return column == Target || column == Path ? QVariant(e->target) : QVariant();
		}
		return QVariant();
	}

private:
	std::vector<QueueEntry*> rows;
};

class QueueFilesProxy : public QSortFilterProxyModel {
public:
	explicit QueueFilesProxy(QObject* parent) : QSortFilterProxyModel(parent) {
		setSortRole(SortRole);
		setSortCaseSensitivity(Qt::CaseInsensitive);
	}
};

namespace {

/** A folder of the tree on the left. */
struct DirNode {
	QString dir, text;
	bool lists = false;
	DirNode* parent = nullptr;
	int row = 0;
	std::vector<std::unique_ptr<DirNode>> children;
};

/** The folders that hold files, one node for each part of the path. */
struct Trie {
	QString dir, part;
	bool files = false;
	Trie* parent = nullptr;
	std::map<QString, std::unique_ptr<Trie>> kids;
};

QString rootText(const QString& dir) {
	return dir.size() > 1 && dir.endsWith(QLatin1Char(PATH_SEPARATOR)) ? dir.left(dir.size() - 1) : dir;
}

bool before(const QString& a, const QString& b) {
	return QString::compare(a, b, Qt::CaseInsensitive) < 0;
}

std::unique_ptr<DirNode> convert(const Trie& trie, const QString& text, DirNode* parent) {
	auto node = std::make_unique<DirNode>();
	node->dir = trie.dir;
	node->text = text;
	node->parent = parent;
	std::vector<const Trie*> order;
	for(const auto& kid : trie.kids) {
		order.push_back(kid.second.get());
	}
	std::sort(order.begin(), order.end(), [](const Trie* a, const Trie* b) { return before(a->part, b->part); });
	for(const auto* kid : order) {
		auto child = convert(*kid, kid->part, node.get());
		child->row = static_cast<int>(node->children.size());
		node->children.push_back(std::move(child));
	}
	return node;
}

} // namespace

/** The folders of the queue as a tree. Where the paths share their beginning there is one root (like the Windows
window, the parent of a lone folder is its root), and from there on a node for each part of the path. */
class QueueDirModel : public QAbstractItemModel {
public:
	using QAbstractItemModel::QAbstractItemModel;

	void rebuild(const QStringList& dirs, const QString& lists) {
		Trie top;
		for(const auto& dir : dirs) {
			Trie* node = &top;
			int start = 0;
			for(int at = dir.indexOf(QLatin1Char(PATH_SEPARATOR), start); at >= 0; at = dir.indexOf(QLatin1Char(PATH_SEPARATOR), start)) {
				if(at == start && start > 0) {
					start = at + 1;
					continue;
				}
				const QString part = at == 0 ? QString(QLatin1Char(PATH_SEPARATOR)) : dir.mid(start, at - start);
				auto& kid = node->kids[part];
				if(!kid) {
					kid = std::make_unique<Trie>();
					kid->dir = dir.left(at + 1);
					kid->part = part;
					kid->parent = node;
				}
				node = kid.get();
				start = at + 1;
			}
			if(start < dir.size()) {
				// No separator at the end: the rest is a name of its own.
				auto& kid = node->kids[dir.mid(start)];
				if(!kid) {
					kid = std::make_unique<Trie>();
					kid->dir = dir;
					kid->part = dir.mid(start);
					kid->parent = node;
				}
				node = kid.get();
			}
			node->files = true;
		}

		std::vector<std::unique_ptr<DirNode>> list;
		const Trie* shared = &top;
		while(!shared->files && shared->kids.size() == 1) {
			shared = shared->kids.begin()->second.get();
		}
		if(shared != &top && shared->files && shared->parent && shared->parent != &top) {
			shared = shared->parent;
		}
		if(shared != &top) {
			list.push_back(convert(*shared, rootText(shared->dir), nullptr));
		} else {
			for(const auto& kid : top.kids) {
				list.push_back(convert(*kid.second, rootText(kid.second->dir), nullptr));
			}
		}
		if(!lists.isEmpty()) {
			auto node = std::make_unique<DirNode>();
			node->dir = lists;
			node->text = QCoreApplication::translate("nox::QueueFrame", "File Lists");
			node->lists = true;
			list.push_back(std::move(node));
		}
		std::sort(list.begin(), list.end(), [](const std::unique_ptr<DirNode>& a, const std::unique_ptr<DirNode>& b) { return before(a->text, b->text); });
		for(size_t i = 0; i < list.size(); ++i) {
			list[i]->row = static_cast<int>(i);
		}

		beginResetModel();
		roots = std::move(list);
		endResetModel();
	}

	DirNode* node(const QModelIndex& index) const { return static_cast<DirNode*>(index.internalPointer()); }
	QString dirOf(const QModelIndex& index) const { return index.isValid() ? node(index)->dir : QString(); }
	QString textOf(const QModelIndex& index) const { return index.isValid() ? node(index)->text : QString(); }

	/** The node of a folder; the one of the file lists only when no other has the folder. */
	QModelIndex indexOfDir(const QString& dir) const {
		const DirNode* found = nullptr;
		visit([&](const DirNode& n) {
			if(n.dir == dir && (!found || (found->lists && !n.lists))) {
				found = &n;
			}
		});
		return found ? indexOf(found) : QModelIndex();
	}

	/** The folder and every folder under it. */
	QStringList subtree(const QString& dir) const {
		QStringList result;
		const auto start = indexOfDir(dir);
		if(!start.isValid()) {
			return result;
		}
		std::function<void (const DirNode*)> walk = [&](const DirNode* n) {
			result << n->dir;
			for(const auto& child : n->children) {
				walk(child.get());
			}
		};
		walk(node(start));
		return result;
	}

	QStringList children(const QString& dir) const {
		QStringList result;
		const auto start = indexOfDir(dir);
		if(start.isValid()) {
			for(const auto& child : node(start)->children) {
				result << child->dir;
			}
		}
		return result;
	}

	QStringList texts() const {
		QStringList result;
		visit([&](const DirNode& n) { result << n.text + QLatin1Char('|') + n.dir; });
		return result;
	}

	QModelIndex indexOf(const DirNode* n) const {
		return n ? createIndex(n->row, 0, const_cast<DirNode*>(n)) : QModelIndex();
	}

	QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override {
		if(row < 0 || column != 0) {
			return QModelIndex();
		}
		if(!parent.isValid()) {
			return row < static_cast<int>(roots.size()) ? createIndex(row, 0, roots[static_cast<size_t>(row)].get()) : QModelIndex();
		}
		const auto* p = node(parent);
		return row < static_cast<int>(p->children.size()) ? createIndex(row, 0, p->children[static_cast<size_t>(row)].get()) : QModelIndex();
	}

	QModelIndex parent(const QModelIndex& child) const override {
		if(!child.isValid()) {
			return QModelIndex();
		}
		const auto* p = node(child)->parent;
		return p ? createIndex(p->row, 0, const_cast<DirNode*>(p)) : QModelIndex();
	}

	int rowCount(const QModelIndex& parent = QModelIndex()) const override {
		if(parent.column() > 0) {
			return 0;
		}
		return parent.isValid() ? static_cast<int>(node(parent)->children.size()) : static_cast<int>(roots.size());
	}

	int columnCount(const QModelIndex& = QModelIndex()) const override { return 1; }

	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
		if(!index.isValid()) {
			return QVariant();
		}
		switch(role) {
		case Qt::DisplayRole: return node(index)->text;
		case Qt::DecorationRole: return directoryIcon();
		case Qt::ToolTipRole: return node(index)->dir;
		}
		return QVariant();
	}

private:
	void visit(const std::function<void (const DirNode&)>& work) const {
		std::function<void (const DirNode&)> walk = [&](const DirNode& n) {
			work(n);
			for(const auto& child : n.children) {
				walk(*child);
			}
		};
		for(const auto& root : roots) {
			walk(*root);
		}
	}

	std::vector<std::unique_ptr<DirNode>> roots;
};

/** The core's side: files that come, go and change, and what a check of a file found. */
class QueueFrame::Listener : public dcpp::QueueManagerListener {
public:
	explicit Listener(QueueFrame* owner) : owner(owner), queue(new WorkQueue(owner)) { }
	~Listener() override { dcpp::QueueManager::getInstance()->removeListener(this); }

	void attach() { dcpp::QueueManager::getInstance()->addListener(this); }

private:
	void post(std::function<void (QueueFrame*)> work) {
		// (A folder with a hundred thousand files can come at once: the window goes on answering meanwhile.)
		queue->add([o = owner, work = std::move(work)] { work(o); });
	}

	void updated(dcpp::QueueItem* qi) {
		auto entry = QueueEntry::make(*qi);
		post([entry](QueueFrame* frame) { frame->onUpdated(entry); });
	}

	void recheck(const std::string& target, const char* message) {
		const auto name = qs(target);
		post([name, message](QueueFrame* frame) { frame->onMessage(name, QCoreApplication::translate("nox::QueueFrame", message)); });
	}

	void on(dcpp::QueueManagerListener::Added, dcpp::QueueItem* qi) noexcept override {
		auto entry = QueueEntry::make(*qi);
		post([entry](QueueFrame* frame) { frame->onAdded(entry); });
	}
	void on(dcpp::QueueManagerListener::Removed, dcpp::QueueItem* qi) noexcept override {
		const auto target = qs(qi->getTarget());
		post([target](QueueFrame* frame) { frame->onRemoved(target); });
	}
	void on(dcpp::QueueManagerListener::Moved, dcpp::QueueItem* qi, const std::string& oldTarget) noexcept override {
		auto entry = QueueEntry::make(*qi);
		const auto old = qs(oldTarget);
		post([entry, old](QueueFrame* frame) {
			frame->onRemoved(old);
			frame->onAdded(entry);
		});
	}
	void on(dcpp::QueueManagerListener::SourcesUpdated, dcpp::QueueItem* qi) noexcept override { updated(qi); }
	void on(dcpp::QueueManagerListener::StatusUpdated, dcpp::QueueItem* qi) noexcept override { updated(qi); }
	void on(dcpp::QueueManagerListener::Finished, dcpp::QueueItem* qi, const std::string&, int64_t) noexcept override { updated(qi); }

	void on(dcpp::QueueManagerListener::RecheckStarted, const std::string& target) noexcept override { recheck(target, QT_TRANSLATE_NOOP("nox::QueueFrame", "Started...")); }
	void on(dcpp::QueueManagerListener::RecheckNoFile, const std::string& target) noexcept override { recheck(target, QT_TRANSLATE_NOOP("nox::QueueFrame", "Unfinished file not found")); }
	void on(dcpp::QueueManagerListener::RecheckFileTooSmall, const std::string& target) noexcept override { recheck(target, QT_TRANSLATE_NOOP("nox::QueueFrame", "Unfinished file too small")); }
	void on(dcpp::QueueManagerListener::RecheckDownloadsRunning, const std::string& target) noexcept override { recheck(target, QT_TRANSLATE_NOOP("nox::QueueFrame", "Downloads running, please disconnect them")); }
	void on(dcpp::QueueManagerListener::RecheckNoTree, const std::string& target) noexcept override { recheck(target, QT_TRANSLATE_NOOP("nox::QueueFrame", "No full tree available")); }
	void on(dcpp::QueueManagerListener::RecheckAlreadyFinished, const std::string& target) noexcept override { recheck(target, QT_TRANSLATE_NOOP("nox::QueueFrame", "File is already finished")); }
	void on(dcpp::QueueManagerListener::RecheckDone, const std::string& target) noexcept override { recheck(target, QT_TRANSLATE_NOOP("nox::QueueFrame", "Done.")); }

	QueueFrame* owner;
	WorkQueue* queue;
};

QueueFrame::QueueFrame(QWidget* parent) : Frame(QString::fromLatin1(id), parent) {
	setTitle(tr("Download Queue"));
	setIcon(resIcon("Queue"));
	setHelpId("IDH_QUEUE");
	auto* settings = dcpp::SettingsManager::getInstance();

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);

	toolbar = new QToolBar(this);
	toolbar->setAccessibleName(tr("Toolbar"));
	toolbar->setObjectName(QStringLiteral("queueToolbar"));
	toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
	startAction = toolbar->addAction(resIcon("Play"), tr("Start"), this, [this] { setPriority(dcpp::QueueItem::NORMAL); });
	pauseAction = toolbar->addAction(resIcon("Pause"), tr("Pause"), this, [this] { setPriority(dcpp::QueueItem::PAUSED); });
	increaseAction = toolbar->addAction(resIcon("Increment"), tr("Increase priority"), this, [this] { changePriority(true); });
	decreaseAction = toolbar->addAction(resIcon("Decrement"), tr("Decrease priority"), this, [this] { changePriority(false); });
	removeAction = toolbar->addAction(resIcon("RemoveQueue"), tr("Remove file"), this, [this] { removeChosen(); });
	startAction->setObjectName(QStringLiteral("queueStart"));
	pauseAction->setObjectName(QStringLiteral("queuePause"));
	increaseAction->setObjectName(QStringLiteral("queueIncrease"));
	decreaseAction->setObjectName(QStringLiteral("queueDecrease"));
	removeAction->setObjectName(QStringLiteral("queueRemove"));
	setHelp(startAction, "IDH_QUEUE_TOOLBAR_START");
	setHelp(pauseAction, "IDH_QUEUE_TOOLBAR_PAUSE");
	setHelp(increaseAction, "IDH_QUEUE_TOOLBAR_INCREASE_PRIO");
	setHelp(decreaseAction, "IDH_QUEUE_TOOLBAR_DECREASE_PRIO");
	setHelp(removeAction, "IDH_QUEUE_TOOLBAR_REMOVE_FILE");
	outer->addWidget(toolbar);

	splitter = new QSplitter(Qt::Horizontal, this);
	splitter->setChildrenCollapsible(false);
	dirModel = new QueueDirModel(this);
	dirs = new QTreeView(splitter);
	dirs->setAccessibleName(tr("Folders"));
	dirs->setObjectName(QStringLiteral("queueDirs"));
	dirs->setModel(dirModel);
	dirs->setHeaderHidden(true);
	dirs->setSelectionMode(QAbstractItemView::SingleSelection);
	dirs->setContextMenuPolicy(Qt::CustomContextMenu);
	dirs->setUniformRowHeights(true);
	setHelp(dirs, "IDH_QUEUE");

	filesModel = new QueueFilesModel(this);
	proxy = new QueueFilesProxy(this);
	proxy->setSourceModel(filesModel);
	files = new QTreeView(splitter);
	files->setAccessibleName(tr("Files"));
	files->setObjectName(QStringLiteral("queueFiles"));
	files->setModel(proxy);
	files->setRootIsDecorated(false);
	files->setSortingEnabled(true);
	files->setSelectionMode(QAbstractItemView::ExtendedSelection);
	files->setSelectionBehavior(QAbstractItemView::SelectRows);
	files->setContextMenuPolicy(Qt::CustomContextMenu);
	files->setUniformRowHeights(true);
	files->setAllColumnsShowFocus(true);
	setHelp(files, "IDH_QUEUE");
	for(int i = 0; i < ColumnCount; ++i) {
		files->header()->resizeSection(i, columnWidth[i]);
	}
	restoreColumns(files->header(), qs(settings->get(dcpp::SettingsManager::QUEUEFRAME_ORDER)), qs(settings->get(dcpp::SettingsManager::QUEUEFRAME_WIDTHS)));
	settings->setDefault(dcpp::SettingsManager::QUEUEFRAME_SORT, tableSortSetting(Target, true));
	restoreSort(files, settings->get(dcpp::SettingsManager::QUEUEFRAME_SORT));

	splitter->addWidget(dirs);
	splitter->addWidget(files);
	splitter->setStretchFactor(0, 0);
	splitter->setStretchFactor(1, 1);
	const double fraction = std::clamp(static_cast<double>(settings->get(dcpp::SettingsManager::QUEUE_PANED_POS)), 0.05, 0.7);
	splitter->setSizes({ static_cast<int>(fraction * 1000), static_cast<int>((1 - fraction) * 1000) });
	outer->addWidget(splitter, 1);

	// The status bar of the window: the tree switch, what is going on, what is shown, what the queue holds.
	{
		auto* row = new StatusRow(this);
		row->setContentsMargins(4, 0, 4, 2);
		showTree = new QCheckBox(tr("Show tree"), this);
		showTree->setObjectName(QStringLiteral("showTree"));
		showTree->setChecked(settings->get(dcpp::SettingsManager::QUEUEFRAME_SHOW_TREE));
		setHelp(showTree, "IDH_QUEUE_SHOW_TREE");
		row->addLeadingWidget(showTree);
		messageLabel = row->message();
		const auto addCell = [row](const char* name, const char* help) {
			auto* cell = row->addCell(name);
			setHelp(cell, help);
			return cell;
		};
		partialCount = addCell("partialCount", "IDH_QUEUE_PARTIAL_COUNT");
		partialBytes = addCell("partialBytes", "IDH_QUEUE_PARTIAL_BYTES");
		totalCount = addCell("totalCount", "IDH_QUEUE_TOTAL_COUNT");
		totalBytesLabel = addCell("totalBytes", "IDH_QUEUE_TOTAL_BYTES");
		outer->addWidget(row);
	}
	dirs->setVisible(showTree->isChecked());

	// What the tree and the list tell about the chosen things.
	connect(dirs->selectionModel(), &QItemSelectionModel::selectionChanged, this, &QueueFrame::treeSelectionChanged);
	connect(dirs, &QTreeView::clicked, this, [this] { setUsingDirs(true); });
	connect(files->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
		if(!loading) {
			setUsingDirs(false);
			statusDirty = true;
		}
	});
	connect(files, &QTreeView::clicked, this, [this] { setUsingDirs(false); });
	connect(dirs, &QTreeView::expanded, this, [this](const QModelIndex& index) {
		if(!loading) {
			expanded.insert(dirModel->dirOf(index));
		}
	});
	connect(dirs, &QTreeView::collapsed, this, [this](const QModelIndex& index) {
		if(!loading) {
			expanded.remove(dirModel->dirOf(index));
		}
	});
	connect(dirs, &QTreeView::customContextMenuRequested, this, &QueueFrame::dirsMenu);
	connect(files, &QTreeView::customContextMenuRequested, this, &QueueFrame::filesMenu);
	connect(showTree, &QCheckBox::toggled, this, [this](bool on) {
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::QUEUEFRAME_SHOW_TREE, on);
		dirs->setVisible(on);
		if(!on) {
			setUsingDirs(false);
		}
		updateFiles();
	});

	auto shortcut = [this](QWidget* where, const QKeySequence& keys, std::function<void ()> work) {
		auto* s = new QShortcut(keys, where);
		s->setContext(Qt::WidgetShortcut);
		connect(s, &QShortcut::activated, this, std::move(work));
	};
	shortcut(files, QKeySequence(QKeySequence::Delete), [this] { removeSelectedFiles(); });
	shortcut(files, QKeySequence(Qt::Key_Plus), [this] { changePriority(true); });
	shortcut(files, QKeySequence(Qt::Key_Minus), [this] { changePriority(false); });
	shortcut(dirs, QKeySequence(QKeySequence::Delete), [this] { removeSelectedDir(); });

	refresh = new QTimer(this);
	connect(refresh, &QTimer::timeout, this, &QueueFrame::updateStatus);
	refresh->start(500);

	// Listen and read the queue in one locked step: an event between the two would otherwise reach the window after
	// a list that already has its effect (an item removed meanwhile would be updated, one added meanwhile listed twice).
	listener = std::make_unique<Listener>(this);
	std::vector<std::shared_ptr<QueueEntry>> list;
	dcpp::QueueManager::getInstance()->lockedOperation([this, &list](const dcpp::QueueItem::StringMap& queue) {
		listener->attach();
		for(const auto& item : queue) {
			list.push_back(QueueEntry::make(*item.second));
		}
	});
	addQueueList(list);
	reEvaluateToolbar();
}

QueueFrame::~QueueFrame() {
	// Nothing more is told to the window once it goes.
	listener.reset();
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::QUEUEFRAME_ORDER, ss(columnOrder(files->header())));
	settings->set(dcpp::SettingsManager::QUEUEFRAME_WIDTHS, ss(columnWidths(files->header())));
	settings->set(dcpp::SettingsManager::QUEUEFRAME_SORT, sortSetting(files));
	const auto sizes = splitter->sizes();
	if(sizes.size() == 2 && sizes[0] + sizes[1] > 0 && showTree->isChecked() && dirs->width() > 0) {
		settings->set(dcpp::SettingsManager::QUEUE_PANED_POS, static_cast<float>(sizes[0]) / static_cast<float>(sizes[0] + sizes[1]));
	}
}

int QueueFrame::shownCount() const {
	return filesModel->rowCount();
}

QString QueueFrame::statusText(int item) const {
	const StatusCell* cells[] = { partialCount, partialBytes, totalCount, totalBytesLabel };
	return item >= 0 && item < 4 ? cells[item]->text() : item == 4 ? messageLabel->text() : QString();
}

QStringList QueueFrame::dirTexts() const {
	return dirModel->texts();
}

bool QueueFrame::selectDir(const QString& dir) {
	flush();
	const auto index = dirModel->indexOfDir(dir);
	if(!index.isValid()) {
		return false;
	}
	for(auto parent = index.parent(); parent.isValid(); parent = parent.parent()) {
		dirs->expand(parent);
	}
	dirs->setCurrentIndex(index);
	return true;
}

void QueueFrame::flush() {
	if(treeDirty) {
		rebuildTree();
	}
	statusDirty = true;
	totalDirty = true;
	updateStatus();
}

QueueEntry* QueueFrame::find(const QString& target) const {
	const auto it = entries.constFind(target);
	return it == entries.constEnd() ? nullptr : it->get();
}

void QueueFrame::addQueueList(const std::vector<std::shared_ptr<QueueEntry>>& list) {
	for(const auto& entry : list) {
		addEntry(entry, false);
	}
	rebuildTree();
	updateFiles();
	updateStatus();
}

void QueueFrame::addEntry(const std::shared_ptr<QueueEntry>& entry, bool single) {
	if(entries.contains(entry->target)) {
		onRemoved(entry->target);
	}
	auto* raw = entry.get();
	entries.insert(raw->target, entry);
	if(!raw->isList()) {
		totalBytes += static_cast<quint64>(raw->countedSize());
	}
	++totalItems;
	totalDirty = statusDirty = true;

	auto& list = directories[raw->path];
	const bool newDir = list.isEmpty();
	list.push_back(raw);
	if(newDir) {
		scheduleTree();
		if(single) {
			visibleDir = raw->path;
		}
	}
	if(!showTree->isChecked() || raw->path == curDir) {
		filesModel->add(raw);
	}
}

void QueueFrame::scheduleTree() {
	if(!treeDirty) {
		treeDirty = true;
		QTimer::singleShot(0, this, [this] {
			if(treeDirty) {
				rebuildTree();
			}
		});
	}
}

void QueueFrame::onAdded(const std::shared_ptr<QueueEntry>& entry) {
	addEntry(entry, true);
	updateStatus();
}

void QueueFrame::onRemoved(const QString& target) {
	auto* entry = find(target);
	if(!entry) {
		return;
	}
	// The entry stays alive until the end of this function.
	const auto hold = entries.value(target);
	filesModel->remove(entry);
	if(!entry->isList()) {
		totalBytes -= static_cast<quint64>(entry->countedSize());
	}
	--totalItems;
	totalDirty = statusDirty = true;
	auto it = directories.find(entry->path);
	if(it != directories.end()) {
		it->removeOne(entry);
		if(it->isEmpty()) {
			directories.erase(it);
			scheduleTree();
		}
	}
	entries.remove(target);
	// A file that went (finished or removed) is news; a user's file list is not.
	if(!hold->isList()) {
		markDirty(dcpp::SettingsManager::BOLD_QUEUE);
	}
}

void QueueFrame::onUpdated(const std::shared_ptr<QueueEntry>& update) {
	auto* entry = find(update->target);
	if(!entry) {
		// Not listed here (it went meanwhile); there is nothing to update.
		return;
	}
	entry->priority = update->priority;
	entry->status = update->status;
	entry->downloaded = update->downloaded;
	entry->sources = update->sources;
	entry->badSources = update->badSources;
	entry->stale = true;
	filesModel->changed(entry);
	statusDirty = true;
}

void QueueFrame::onMessage(const QString& target, const QString& message) {
	messageLabel->setText(tr("Integrity check: %1 (%2)").arg(message, target));
}

void QueueFrame::rebuildTree() {
	treeDirty = false;
	QStringList normal;
	QString lists;
	for(auto it = directories.constBegin(); it != directories.constEnd(); ++it) {
		bool hasNormal = false, hasList = false;
		for(const auto* entry : it.value()) {
			(entry->isList() ? hasList : hasNormal) = true;
		}
		if(hasNormal) {
			normal << it.key();
		}
		if(hasList) {
			lists = it.key();
		}
	}
	fileListsDir = lists;

	loading = true;
	dirModel->rebuild(normal, lists);
	// The first folders stay open, and what was open stays so.
	for(int i = 0; i < dirModel->rowCount(); ++i) {
		const auto index = dirModel->index(i, 0);
		const auto dir = dirModel->dirOf(index);
		if(!seenRoots.contains(dir)) {
			seenRoots.insert(dir);
			expanded.insert(dir);
		}
	}
	std::function<void (const QModelIndex&)> open = [&](const QModelIndex& parent) {
		for(int i = 0; i < dirModel->rowCount(parent); ++i) {
			const auto index = dirModel->index(i, 0, parent);
			if(expanded.contains(dirModel->dirOf(index))) {
				dirs->expand(index);
			}
			open(index);
		}
	};
	open(QModelIndex());
	if(!visibleDir.isEmpty()) {
		const auto index = dirModel->indexOfDir(visibleDir);
		for(auto parent = index.parent(); parent.isValid(); parent = parent.parent()) {
			dirs->expand(parent);
			expanded.insert(dirModel->dirOf(parent));
		}
		visibleDir.clear();
	}
	bool kept = false;
	if(!curDir.isEmpty()) {
		const auto index = dirModel->indexOfDir(curDir);
		if(index.isValid()) {
			dirs->setCurrentIndex(index);
			kept = true;
		}
	}
	loading = false;
	if(!kept && !curDir.isEmpty()) {
		curDir.clear();
		updateFiles();
	}
}

void QueueFrame::updateFiles() {
	const bool wasLoading = loading;
	loading = true;
	std::vector<QueueEntry*> rows;
	if(showTree->isChecked()) {
		const auto it = directories.constFind(curDir);
		if(it != directories.constEnd()) {
			rows.assign(it.value().begin(), it.value().end());
		}
	} else {
		rows.reserve(static_cast<size_t>(entries.size()));
		for(const auto& entry : entries) {
			rows.push_back(entry.get());
		}
	}
	filesModel->setRows(std::move(rows));
	loading = wasLoading;
	statusDirty = true;
	reEvaluateToolbar();
}

/** Others can claim any size for their files, so a sum can be more than a number for a size holds. */
static qint64 shownSize(quint64 bytes) {
	return static_cast<qint64>(std::min<quint64>(bytes, std::numeric_limits<qint64>::max()));
}

qint64 QueueFrame::totalSize() const {
	return shownSize(totalBytes);
}

void QueueFrame::updateStatus() {
	if(statusDirty || totalDirty) {
		statusDirty = false;
		const auto selection = files->selectionModel()->selectedRows();
		int count = static_cast<int>(selection.size());
		quint64 bytes = 0;
		if(count < 2) {
			count = filesModel->rowCount();
			if(showTree->isChecked()) {
				for(int i = 0; i < count; ++i) {
					bytes += static_cast<quint64>(filesModel->entry(filesModel->index(i, 0))->countedSize());
				}
			} else {
				bytes = totalBytes;
			}
		} else {
			for(const auto& index : selection) {
				bytes += static_cast<quint64>(filesModel->entry(proxy->mapToSource(index))->countedSize());
			}
		}
		partialCount->setText(tr("Items: %1").arg(count));
		partialBytes->setText(tr("Size: %1").arg(qs(dcpp::Util::formatBytes(shownSize(bytes)))));
	}
	if(totalDirty) {
		totalDirty = false;
		totalCount->setText(tr("Files: %1").arg(totalItems));
		totalBytesLabel->setText(tr("Size: %1").arg(qs(dcpp::Util::formatBytes(totalSize()))));
	}
}

void QueueFrame::setUsingDirs(bool on) {
	usingDirs = on;
	reEvaluateToolbar();
}

void QueueFrame::reEvaluateToolbar() {
	const int count = usingDirs ? static_cast<int>(dirs->selectionModel()->selectedRows().size()) : static_cast<int>(files->selectionModel()->selectedRows().size());
	for(auto* action : { startAction, pauseAction, increaseAction, decreaseAction, removeAction }) {
		action->setEnabled(count != 0);
	}
}

void QueueFrame::treeSelectionChanged() {
	if(loading) {
		return;
	}
	setUsingDirs(true);
	const auto selection = dirs->selectionModel()->selectedRows();
	curDir = selection.isEmpty() ? QString() : dirModel->dirOf(selection.front());
	updateFiles();
}

QVector<QueueEntry*> QueueFrame::selectedFiles() const {
	QVector<QueueEntry*> result;
	for(const auto& index : files->selectionModel()->selectedRows()) {
		if(auto* entry = filesModel->entry(proxy->mapToSource(index))) {
			result.push_back(entry);
		}
	}
	return result;
}

QVector<QueueEntry*> QueueFrame::entriesUnder(const QString& dir) const {
	QVector<QueueEntry*> result;
	for(const auto& name : dirModel->subtree(dir)) {
		result += directories.value(name);
	}
	return result;
}

void QueueFrame::setPriority(int priority) {
	auto* queue = dcpp::QueueManager::getInstance();
	const auto p = static_cast<dcpp::QueueItem::Priority>(priority);
	if(usingDirs) {
		for(auto* entry : entriesUnder(curDir)) {
			queue->setPriority(ss(entry->target), p);
		}
	} else {
		for(auto* entry : selectedFiles()) {
			queue->setPriority(ss(entry->target), p);
		}
	}
}

void QueueFrame::changeOne(QueueEntry* entry, bool increase) {
	using dcpp::QueueItem;
	auto p = static_cast<QueueItem::Priority>(entry->priority);
	if((increase && p == QueueItem::HIGHEST) || (!increase && p == QueueItem::PAUSED)) {
		return;
	}
	switch(p) {
	case QueueItem::HIGHEST: p = increase ? QueueItem::HIGHEST : QueueItem::HIGH; break;
	case QueueItem::HIGH: p = increase ? QueueItem::HIGHEST : QueueItem::NORMAL; break;
	case QueueItem::NORMAL: p = increase ? QueueItem::HIGH : QueueItem::LOW; break;
	case QueueItem::LOW: p = increase ? QueueItem::NORMAL : QueueItem::LOWEST; break;
	case QueueItem::LOWEST: p = increase ? QueueItem::LOW : QueueItem::PAUSED; break;
	case QueueItem::PAUSED: p = QueueItem::LOWEST; break;
	default: return;
	}
	dcpp::QueueManager::getInstance()->setPriority(ss(entry->target), p);
}

void QueueFrame::changePriority(bool increase) {
	if(usingDirs) {
		for(auto* entry : entriesUnder(curDir)) {
			changeOne(entry, increase);
		}
	} else {
		for(auto* entry : selectedFiles()) {
			changeOne(entry, increase);
		}
	}
}

bool QueueFrame::confirmRemoval() {
	return !dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_ITEM_REMOVAL)
		|| QMessageBox::question(this, QStringLiteral(APPNAME), tr("Really remove?")) == QMessageBox::Yes;
}

void QueueFrame::removeChosen() {
	if(usingDirs) {
		removeSelectedDir();
	} else {
		removeSelectedFiles();
	}
}

void QueueFrame::removeSelectedFiles() {
	const auto chosen = selectedFiles();
	if(chosen.isEmpty() || !confirmRemoval()) {
		return;
	}
	QStringList targets;
	for(const auto* entry : chosen) {
		targets << entry->target;
	}
	for(const auto& target : targets) {
		dcpp::QueueManager::getInstance()->remove(ss(target));
	}
}

void QueueFrame::removeSelectedDir() {
	if(curDir.isEmpty() || !dirs->selectionModel()->hasSelection() || !confirmRemoval()) {
		return;
	}
	QStringList targets;
	for(const auto* entry : entriesUnder(curDir)) {
		targets << entry->target;
	}
	for(const auto& target : targets) {
		dcpp::QueueManager::getInstance()->remove(ss(target));
	}
}

void QueueFrame::recheckSelected() {
	for(const auto* entry : selectedFiles()) {
		dcpp::QueueManager::getInstance()->recheck(ss(entry->target));
	}
}

void QueueFrame::moveSelectedTo(const QString& target) {
	const auto chosen = selectedFiles();
	auto* queue = dcpp::QueueManager::getInstance();
	if(chosen.size() == 1) {
		queue->move(ss(chosen.front()->target), ss(target));
	} else {
		const auto folder = systemFolder(target);
		for(const auto* entry : chosen) {
			queue->move(ss(entry->target), ss(folder + entry->name));
		}
	}
}

void QueueFrame::moveDirEntries(const QString& dir, const QString& target) {
	for(const auto& child : dirModel->children(dir)) {
		// The folder keeps its name under the new one.
		moveDirEntries(child, target + qs(dcpp::Util::getLastDir(ss(child))) + QLatin1Char(PATH_SEPARATOR));
	}
	QStringList moves;
	for(const auto* entry : directories.value(dir)) {
		moves << entry->target << entry->name;
	}
	for(int i = 0; i + 1 < moves.size(); i += 2) {
		dcpp::QueueManager::getInstance()->move(ss(moves[i]), ss(target + moves[i + 1]));
	}
}

void QueueFrame::moveDirTo(const QString& target) {
	if(!curDir.isEmpty()) {
		moveDirEntries(curDir, systemFolder(target));
	}
}

void QueueFrame::moveChosen() {
	if(usingDirs) {
		if(curDir.isEmpty()) {
			return;
		}
		const auto folder = filedialogs::folder(this, tr("Move/Rename"), curDir);
		if(!folder.isEmpty()) {
			moveDirTo(folder);
		}
		return;
	}
	const auto chosen = selectedFiles();
	if(chosen.size() == 1) {
		const auto name = filedialogs::saveFile(this, tr("Move/Rename"), chosen.front()->target);
		if(!name.isEmpty()) {
			moveSelectedTo(name);
		}
	} else if(chosen.size() > 1) {
		const auto folder = filedialogs::folder(this, tr("Move/Rename"), showTree->isChecked() ? curDir : QString());
		if(!folder.isEmpty()) {
			moveSelectedTo(folder);
		}
	}
}

void QueueFrame::addPriorityMenu(QMenu* menu) {
	using dcpp::QueueItem;
	auto* sub = menu->addMenu(tr("Set priority"));
	const std::pair<QString, int> levels[] = {
		{ tr("Paused"), QueueItem::PAUSED }, { tr("Lowest"), QueueItem::LOWEST }, { tr("Low"), QueueItem::LOW },
		{ tr("Normal"), QueueItem::NORMAL }, { tr("High"), QueueItem::HIGH }, { tr("Highest"), QueueItem::HIGHEST }
	};
	for(const auto& level : levels) {
		const int value = level.second;
		sub->addAction(level.first, this, [this, value] { setPriority(value); });
	}
}

namespace {

/** A submenu with the users of some sources (the ones that are online, or all of them); disabled when it is empty. */
void addUsersMenu(QMenu* menu, QObject* context, const QString& title, const dcpp::QueueItem::SourceList& sources, bool offline,
	const std::function<void (const dcpp::HintedUser&)>& handler)
{
	auto* sub = menu->addMenu(title);
	for(const auto& source : sources) {
		const auto user = source.getUser();
		if(offline || user.user->isOnline()) {
			sub->addAction(nicksOf(user), context, [user, handler] { handler(user); });
		}
	}
	sub->menuAction()->setEnabled(!sub->actions().isEmpty());
}

} // namespace

QMenu* QueueFrame::makeFilesMenu() {
	const auto chosen = selectedFiles();
	if(chosen.isEmpty()) {
		return nullptr;
	}
	auto* menu = new QMenu(this);
	auto* queue = dcpp::QueueManager::getInstance();
	if(chosen.size() == 1) {
		auto* entry = chosen.front();
		const auto target = ss(entry->target);
		setMenuTitle(menu, fileIcon(entry->name), entry->name);
		if(entry->tth) {
			const auto hash = qs(entry->tth.toBase32());
			const auto name = entry->name;
			const auto size = entry->size;
			menu->addAction(resIcon("Search"), tr("Search for alternates"), this, [this, hash] {
				Q_EMIT searchRequested(hash, dcpp::SearchManager::TYPE_TTH, QString());
			});
			menu->addAction(resIcon("Magnet"), tr("Copy magnet link to clipboard"), this, [hash, name, size] {
				QGuiApplication::clipboard()->setText(magnet::make(hash, name, size));
			});
		}
		menu->addAction(tr("&Move/Rename"), this, [this] { moveChosen(); });
		menu->addAction(tr("Re&check integrity"), this, [this] { recheckSelected(); });
		addPriorityMenu(menu);
		addUsersMenu(menu, this, tr("&Get file list"), entry->sources, false, [this](const dcpp::HintedUser& user) {
			Q_EMIT fileListRequested(qs(user.user->getCID().toBase32()), qs(user.hint), nicksOf(user), QString());
		});
		addUsersMenu(menu, this, tr("&Send private message"), entry->sources, false, [this](const dcpp::HintedUser& user) {
			Q_EMIT privateChatRequested(qs(user.user->getCID().toBase32()), qs(user.hint), nicksOf(user));
		});
		menu->addSeparator();

		// Sources that failed can be given another try; sources can be taken away.
		{
			const auto bad = entry->badSources;
			addUsersMenu(menu, this, tr("Re-add source"), bad, true, [this, queue, target](const dcpp::HintedUser& user) {
				try {
					queue->readd(target, user);
				} catch(const dcpp::Exception& e) {
					messageLabel->setText(qs(e.getError()));
				}
			});
			auto* sub = qobject_cast<QMenu*>(menu->actions().last()->menu());
			auto* all = new QAction(tr("All"), sub);
			connect(all, &QAction::triggered, this, [queue, target, bad] {
				for(const auto& source : bad) {
					queue->readd(target, source.getUser());
				}
			});
			auto* first = sub->actions().isEmpty() ? nullptr : sub->actions().first();
			sub->insertAction(first, all);
			sub->insertSeparator(first);
			sub->setEnabled(!bad.empty());
			menu->actions().last()->setEnabled(!bad.empty());
		}
		{
			const auto sources = entry->sources;
			addUsersMenu(menu, this, tr("Remove source"), sources, true, [queue, target](const dcpp::HintedUser& user) {
				queue->removeSource(target, user.user, dcpp::QueueItem::Source::FLAG_REMOVED);
			});
			auto* sub = qobject_cast<QMenu*>(menu->actions().last()->menu());
			auto* all = new QAction(tr("All"), sub);
			connect(all, &QAction::triggered, this, [queue, target, sources] {
				for(const auto& source : sources) {
					queue->removeSource(target, source.getUser().user, dcpp::QueueItem::Source::FLAG_REMOVED);
				}
			});
			auto* first = sub->actions().isEmpty() ? nullptr : sub->actions().first();
			sub->insertAction(first, all);
			sub->insertSeparator(first);
			menu->actions().last()->setEnabled(!sources.empty());
		}
		addUsersMenu(menu, this, tr("Remove user from queue"), entry->sources, true, [queue](const dcpp::HintedUser& user) {
			queue->removeSource(user.user, dcpp::QueueItem::Source::FLAG_REMOVED);
		});
		menu->addAction(tr("&Remove"), this, [this] { removeChosen(); });
	} else {
		setMenuTitle(menu, icon(), tr("%1 files").arg(chosen.size()));
		menu->addAction(tr("&Move/Rename"), this, [this] { moveChosen(); });
		menu->addAction(tr("Re&check integrity"), this, [this] { recheckSelected(); });
		addPriorityMenu(menu);
		menu->addSeparator();
		menu->addAction(tr("&Remove"), this, [this] { removeChosen(); });
	}
	addCopyMenu(menu, files);
	return menu;
}

QMenu* QueueFrame::makeDirMenu() {
	if(curDir.isEmpty() || !dirs->selectionModel()->hasSelection()) {
		return nullptr;
	}
	auto* menu = new QMenu(this);
	setMenuTitle(menu, directoryIcon(), dirModel->textOf(dirs->selectionModel()->selectedRows().front()));
	addPriorityMenu(menu);
	menu->addAction(tr("&Move/Rename"), this, [this] { moveChosen(); });
	menu->addSeparator();
	menu->addAction(tr("&Remove"), this, [this] { removeChosen(); });
	return menu;
}

void QueueFrame::filesMenu(const QPoint& position) {
	std::unique_ptr<QMenu> menu(makeFilesMenu());
	if(menu) {
		setUsingDirs(false);
		menu->exec(files->viewport()->mapToGlobal(position));
	}
}

void QueueFrame::dirsMenu(const QPoint& position) {
	const auto index = dirs->indexAt(position);
	if(index.isValid()) {
		dirs->setCurrentIndex(index);
	}
	std::unique_ptr<QMenu> menu(makeDirMenu());
	if(menu) {
		setUsingDirs(true);
		menu->exec(dirs->viewport()->mapToGlobal(position));
	}
}

} // namespace nox
