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

#include "SearchFrame.h"

#include "Convert.h"
#include "Core.h"
#include "FileDialogs.h"
#include "FilePickers.h"
#include "FormArea.h"
#include "ListFilter.h"
#include "MagnetDialog.h"
#include "MenuTitle.h"
#include "StatusRow.h"
#include "TableState.h"
#include "UserActions.h"
#include "UserCommands.h"
#include "UserMenu.h"
#include "WorkQueue.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QSet>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QTimer>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <set>

#include <dcpp/core/geo/GeoManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/search/SearchResult.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

const char* const SearchFrame::id = "Search";

namespace {

enum Column { File, Hits, User, Type, Size, Path, Slots, Connection, Hub, ExactSize, Ip, Tth, Cid, ColumnCount };
const bool numericalColumn[ColumnCount] = { false, true, false, false, true, false, true, false, false, true, false, false, false };
const int columnWidth[ColumnCount] = { 200, 50, 100, 60, 80, 100, 50, 70, 150, 100, 100, 300, 300 };
const char* const columnName[ColumnCount] = {
	QT_TRANSLATE_NOOP("nox::SearchFrame", "File"), QT_TRANSLATE_NOOP("nox::SearchFrame", "Hits"),
	QT_TRANSLATE_NOOP("nox::SearchFrame", "User"), QT_TRANSLATE_NOOP("nox::SearchFrame", "Type"),
	QT_TRANSLATE_NOOP("nox::SearchFrame", "Size"), QT_TRANSLATE_NOOP("nox::SearchFrame", "Path"),
	QT_TRANSLATE_NOOP("nox::SearchFrame", "Slots"), QT_TRANSLATE_NOOP("nox::SearchFrame", "Connection"),
	QT_TRANSLATE_NOOP("nox::SearchFrame", "Hub"), QT_TRANSLATE_NOOP("nox::SearchFrame", "Exact size"),
	QT_TRANSLATE_NOOP("nox::SearchFrame", "IP"), QT_TRANSLATE_NOOP("nox::SearchFrame", "TTH"),
	QT_TRANSLATE_NOOP("nox::SearchFrame", "CID")
};

enum { OptionOnlyOp = 0, OptionOnlySecure = 1 };
enum { UrlRole = Qt::UserRole, OpRole, SecureRole };
enum { SortRole = Qt::UserRole + 10 };

QStringList& lastSearches() {
	static QStringList list;
	return list;
}

/** What a name in a result is shown as (control characters out). */
QString display(const std::string& text) {
	return qs(dcpp::Text::toDisplayName(text));
}

QString nicksOfCid(const dcpp::CID& cid) {
	return display(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(cid)));
}

/** A row more in the list of hubs. It is as wide as the list, whatever its text is: a longer one ends with an ellipsis, and the
tool tip has the rest. */
QListWidgetItem* addHubRow(QListWidget* list, const QString& text, const QString& tip) {
	auto* item = new QListWidgetItem(text, list);
	item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
	item->setSizeHint(QSize(0, list->fontMetrics().height() + 4));
	item->setToolTip(tip);
	return item;
}

QString hubTip(const QString& name, const QString& url) {
	return name.isEmpty() ? url : name + QLatin1Char('\n') + url;
}

} // namespace

/** One row of the results: a file or directory, with the results of all the users that have it. */
struct SearchEntry {
	std::vector<dcpp::SearchResultPtr> srs;
	SearchEntry* parent = nullptr;
	std::vector<std::unique_ptr<SearchEntry>> children;
	int row = 0;
	QString columns[ColumnCount];
	QString countryCode;

	bool isDirectory() const { return srs.front()->getType() == dcpp::SearchResult::TYPE_DIRECTORY; }

	void update() {
		using dcpp::SearchResult;
		using dcpp::Util;
		const auto& sr = srs.front();
		for(auto& column : columns) {
			column.clear();
		}
		if(sr->getType() == SearchResult::TYPE_FILE) {
			const auto& file = sr->getFile();
			if(file.rfind('\\') == std::string::npos) {
				columns[File] = display(file);
			} else {
				columns[File] = display(Util::getFileName(file, '\\'));
				columns[Path] = qs(Util::getFilePath(file, '\\'));
			}
			auto ext = qs(Util::getFileExt(ss(columns[File])));
			if(ext.startsWith(QLatin1Char('.'))) {
				ext.remove(0, 1);
			}
			columns[Type] = ext;
			columns[Size] = qs(Util::formatBytes(sr->getSize()));
			columns[ExactSize] = qs(Util::formatExactSize(sr->getSize()));
			columns[Tth] = qs(sr->getTTH().toBase32());
		} else {
			columns[File] = display(sr->getFileName());
			columns[Path] = qs(sr->getFile());
			columns[Type] = QObject::tr("Directory");
			if(sr->getSize() > 0) {
				columns[Size] = qs(Util::formatBytes(sr->getSize()));
				columns[ExactSize] = qs(Util::formatExactSize(sr->getSize()));
			}
		}

		columns[Hits] = parent ? QString() : QString::number(srs.size());

		if(srs.size() > 1) {
			countryCode.clear();
			std::set<std::string> nicks, hubs;
			qint64 freeSlots = 0, slots = 0;
			for(auto& hit : srs) {
				const auto names = dcpp::ClientManager::getInstance()->getNicks(hit->getUser().user->getCID());
				nicks.insert(names.empty() ? std::string() : names.front());
				hubs.insert(hit->getHubName());
				freeSlots += hit->getFreeSlots();
				slots += hit->getSlots();
			}
			columns[User] = display(Util::toString(dcpp::StringList(nicks.begin(), nicks.end())));
			columns[Hub] = display(Util::toString(dcpp::StringList(hubs.begin(), hubs.end())));
			columns[Slots] = QString::number(freeSlots) + QLatin1Char('/') + QString::number(slots);
		} else {
			columns[User] = nicksOfCid(sr->getUser().user->getCID());
			columns[Connection] = qs(dcpp::ClientManager::getInstance()->getConnection(sr->getUser().user->getCID()));
			columns[Slots] = qs(sr->getSlotString());
			const auto& ip = sr->getIP();
			std::string country;
			if(auto* geo = dcpp::GeoManager::getInstance()) {
				const auto location = geo->lookup(ip);
				countryCode = qs(location.code);
				country = location.format(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::COUNTRY_FORMAT));
			}
			columns[Ip] = country.empty() ? qs(ip) : QObject::tr("%1 (%2)").arg(qs(country), qs(ip));
			columns[Hub] = qs(sr->getHubName());
			columns[Cid] = qs(sr->getUser().user->getCID().toBase32());
		}
	}

	/** What the list filter compares: the text, but a number for the columns that are numbers. */
	QString filterText(int column) const {
		const auto& sr = srs.front();
		switch(column) {
		case Hits: return QString::number(srs.size());
		case Size:
		case ExactSize: return QString::number(sr->getSize());
		case Slots: {
			qint64 freeSlots = 0;
			for(const auto& hit : srs) {
				freeSlots += hit->getFreeSlots();
			}
			return QString::number(freeSlots);
		}
		}
		return columns[column];
	}

	QVariant sortKey(int column) const {
		const auto& sr = srs.front();
		switch(column) {
		case Hits: return static_cast<qint64>(srs.size());
		case Size:
		case ExactSize: return static_cast<qint64>(sr->getSize());
		case Type: return QString(isDirectory() ? QLatin1Char('0') : QLatin1Char('1')) + columns[Type];
		case Slots: {
			qint64 freeSlots = 0, slots = 0;
			for(const auto& hit : srs) {
				freeSlots += hit->getFreeSlots();
				slots += hit->getSlots();
			}
			return std::min<qint64>(freeSlots, 1000000000000) * 1000000 + slots;
		}
		}
		return columns[column];
	}
};

/** The results: files at the top, and under a file with several users what each of them has. */
class SearchModel : public QAbstractItemModel {
public:
	using QAbstractItemModel::QAbstractItemModel;

	SearchEntry* entry(const QModelIndex& index) const { return static_cast<SearchEntry*>(index.internalPointer()); }
	int rootCount() const { return static_cast<int>(roots.size()); }
	SearchEntry* root(int i) const { return roots[static_cast<size_t>(i)].get(); }
	int total() const { return count; }

	SearchEntry* addRoot(const dcpp::SearchResultPtr& result) {
		auto entry = std::make_unique<SearchEntry>();
		entry->srs.push_back(result);
		entry->update();
		entry->row = rootCount();
		auto* raw = entry.get();
		beginInsertRows(QModelIndex(), raw->row, raw->row);
		roots.push_back(std::move(entry));
		++count;
		endInsertRows();
		return raw;
	}

	SearchEntry* addChild(SearchEntry* parent, const dcpp::SearchResultPtr& result) {
		auto entry = std::make_unique<SearchEntry>();
		entry->srs.push_back(result);
		entry->parent = parent;
		entry->update();
		entry->row = static_cast<int>(parent->children.size());
		auto* raw = entry.get();
		beginInsertRows(indexOf(parent), raw->row, raw->row);
		parent->children.push_back(std::move(entry));
		++count;
		endInsertRows();
		return raw;
	}

	void refresh(SearchEntry* entry) {
		entry->update();
		const auto first = indexOf(entry);
		Q_EMIT dataChanged(first, first.siblingAtColumn(ColumnCount - 1));
	}

	void refreshAll() {
		for(auto& root : roots) {
			refresh(root.get());
			for(auto& child : root->children) {
				refresh(child.get());
			}
		}
	}

	void remove(const std::set<SearchEntry*>& entries) {
		for(auto* entry : entries) {
			// An entry whose parent goes too is gone with it.
			if(entry->parent && entries.count(entry->parent)) {
				continue;
			}
			auto& list = entry->parent ? entry->parent->children : roots;
			const int row = entry->row;
			beginRemoveRows(indexOf(entry->parent), row, row);
			count -= 1 + static_cast<int>(entry->children.size());
			list.erase(list.begin() + row);
			for(size_t i = static_cast<size_t>(row); i < list.size(); ++i) {
				list[i]->row = static_cast<int>(i);
			}
			endRemoveRows();
		}
	}

	void clear() {
		beginResetModel();
		roots.clear();
		count = 0;
		endResetModel();
	}

	QModelIndex indexOf(const SearchEntry* entry, int column = 0) const {
		return entry ? createIndex(entry->row, column, const_cast<SearchEntry*>(entry)) : QModelIndex();
	}

	QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override {
		if(row < 0 || column < 0 || column >= ColumnCount) {
			return QModelIndex();
		}
		if(!parent.isValid()) {
			return row < rootCount() ? createIndex(row, column, roots[static_cast<size_t>(row)].get()) : QModelIndex();
		}
		const auto* p = entry(parent);
		return row < static_cast<int>(p->children.size()) ? createIndex(row, column, p->children[static_cast<size_t>(row)].get()) : QModelIndex();
	}

	QModelIndex parent(const QModelIndex& child) const override {
		if(!child.isValid()) {
			return QModelIndex();
		}
		const auto* e = entry(child);
		return e->parent ? createIndex(e->parent->row, 0, e->parent) : QModelIndex();
	}

	int rowCount(const QModelIndex& parent = QModelIndex()) const override {
		if(parent.column() > 0) {
			return 0;
		}
		return parent.isValid() ? static_cast<int>(entry(parent)->children.size()) : rootCount();
	}

	int columnCount(const QModelIndex& = QModelIndex()) const override { return ColumnCount; }

	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
		if(orientation != Qt::Horizontal || section < 0 || section >= ColumnCount) {
			return QVariant();
		}
		if(role == Qt::DisplayRole) {
			return QCoreApplication::translate("nox::SearchFrame", columnName[section]);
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
		const auto* e = entry(index);
		const int column = index.column();
		switch(role) {
		case Qt::DisplayRole: return e->columns[column];
		case Qt::DecorationRole: {
			if(column != File) {
				return QVariant();
			}
			return e->isDirectory() ? directoryIcon() : fileIcon(e->columns[File]);
		}
		case Qt::TextAlignmentRole: return numericalColumn[column] ? QVariant(static_cast<int>(Qt::AlignRight | Qt::AlignVCenter)) : QVariant();
		case SortRole: return e->sortKey(column);
		case Qt::ToolTipRole: return column == Path || column == File ? QVariant(qs(e->srs.front()->getFile())) : QVariant();
		}
		return QVariant();
	}

private:
	std::vector<std::unique_ptr<SearchEntry>> roots;
	int count = 0;
};

/** Sorting, and the filter of the window: a row is shown when it passes or one of the rows under it does. */
class SearchProxy : public QSortFilterProxyModel {
public:
	explicit SearchProxy(QObject* parent) : QSortFilterProxyModel(parent) {
		setSortRole(SortRole);
		setSortCaseSensitivity(Qt::CaseInsensitive);
		setRecursiveFilteringEnabled(true);
	}

	std::function<bool (const SearchEntry&)> accepts;

	int visible(const QModelIndex& parent = QModelIndex()) const {
		int n = 0;
		for(int i = 0; i < rowCount(parent); ++i) {
			++n;
			n += visible(index(i, 0, parent));
		}
		return n;
	}

protected:
	bool filterAcceptsRow(int row, const QModelIndex& parent) const override {
		if(!accepts) {
			return true;
		}
		const auto index = sourceModel()->index(row, 0, parent);
		return accepts(*static_cast<SearchEntry*>(index.internalPointer()));
	}
};

struct SearchFrame::HubData {
	QString url, name;
	bool op = false, secure = false;
};

/** The core's side: results, hubs coming and going, and the search types that changed. */
class SearchFrame::Listener : public dcpp::SearchManagerListener, public dcpp::ClientManagerListener, public dcpp::SettingsManagerListener {
public:
	explicit Listener(SearchFrame* owner) : owner(owner) {
		dcpp::ClientManager::getInstance()->addListener(this);
		dcpp::SearchManager::getInstance()->addListener(this);
		dcpp::SettingsManager::getInstance()->addListener(this);
	}

	~Listener() override {
		dcpp::SettingsManager::getInstance()->removeListener(this);
		dcpp::SearchManager::getInstance()->removeListener(this);
		dcpp::ClientManager::getInstance()->removeListener(this);
	}

	static HubData hubData(dcpp::Client* client) {
		HubData data;
		data.url = qs(client->getHubUrl());
		data.name = qs(client->getHubName());
		data.op = client->getMyIdentity().isOp();
		data.secure = client->isSecure();
		return data;
	}

private:
	void post(std::function<void (SearchFrame*)> work) {
		owner->queue->add([o = owner, work = std::move(work)] { work(o); });
	}

	void on(dcpp::SearchManagerListener::SR, const dcpp::SearchResultPtr& result) noexcept override {
		owner->queue->addLine(std::string(), result->getFile().size(), [o = owner, result] { o->addResult(result); });
	}

	void on(dcpp::ClientManagerListener::ClientConnected, dcpp::Client* client) noexcept override {
		++connections;
		const auto data = hubData(client);
		post([data](SearchFrame* frame) { frame->hubAdded(data); });
	}
	void on(dcpp::ClientManagerListener::ClientUpdated, dcpp::Client* client) noexcept override {
		// Only as the hub is in the end: it can send new names without end. (After it left and came back it is told anew, behind those two.)
		const auto data = hubData(client);
		owner->queue->addLast(client->getHubUrl() + ' ' + std::to_string(connections), [o = owner, data] { o->hubChanged(data); });
	}
	void on(dcpp::ClientManagerListener::ClientDisconnected, dcpp::Client* client) noexcept override {
		++connections;
		const auto url = qs(client->getHubUrl());
		post([url](SearchFrame* frame) { frame->hubRemoved(url); });
	}

	void on(dcpp::SettingsManagerListener::SearchTypesChanged) noexcept override {
		post([](SearchFrame* frame) { frame->fillFileType(frame->fileType->currentText()); });
	}

	SearchFrame* owner;
	/** How often a hub has come or gone. */
	std::atomic<unsigned> connections { 0 };
};

SearchFrame::SearchFrame(const QString& text, int type, const QString& hub, QWidget* parent) : Frame(QString::fromLatin1(id), parent), scope(hub), initialType(type) {
	setTitle(tr("Search"));
	setIcon(resIcon("Search"));
	setHelpId("IDH_SEARCH");
	auto* settings = dcpp::SettingsManager::getInstance();

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(4, 4, 4, 2);
	outer->setSpacing(4);
	splitter = new QSplitter(Qt::Horizontal, this);
	splitter->setChildrenCollapsible(false);
	outer->addWidget(splitter, 1);

	// What to search for. (It is scrolled in a low window: the main window can be made small enough for a small screen.)
	auto* form = new QWidget;
	options = new FormArea(form, splitter);
	auto* optionsLayout = new QVBoxLayout(form);
	optionsLayout->setContentsMargins(0, 0, 0, 0);
	{
		auto* box = new GroupBox(tr("Search for"), form);
		setHelp(box, "IDH_SEARCH_SEARCH_FOR");
		auto* grid = new QVBoxLayout(box);
		searchEdit = new QComboBox(box);
		searchEdit->setObjectName(QStringLiteral("searchBox"));
		limitWidth(searchEdit, 12);
		searchEdit->setEditable(true);
		searchEdit->setInsertPolicy(QComboBox::NoInsert);
		searchEdit->lineEdit()->setPlaceholderText(tr("Enter search here"));
		for(auto it = lastSearches().crbegin(); it != lastSearches().crend(); ++it) {
			searchEdit->addItem(*it);
		}
		searchEdit->setCurrentIndex(-1);
		grid->addWidget(searchEdit);
		auto* buttons = new QHBoxLayout();
		auto* purge = new QPushButton(tr("Purge"), box);
		setHelp(purge, "IDH_SEARCH_PURGE");
		auto* search = new QPushButton(tr("Search"), box);
		search->setObjectName(QStringLiteral("searchButton"));
		search->setDefault(true);
		setHelp(search, "IDH_SEARCH_SEARCH");
		buttons->addWidget(purge);
		buttons->addWidget(search);
		grid->addLayout(buttons);
		optionsLayout->addWidget(box);
		connect(purge, &QPushButton::clicked, this, [this] {
			searchEdit->clear();
			searchEdit->clearEditText();
			lastSearches().clear();
		});
		connect(search, &QPushButton::clicked, this, &SearchFrame::runSearch);
		connect(searchEdit->lineEdit(), &QLineEdit::returnPressed, this, &SearchFrame::runSearch);
	}
	{
		auto* box = new GroupBox(tr("Size"), form);
		setHelp(box, "IDH_SEARCH_SIZE");
		auto* row = new QHBoxLayout(box);
		mode = new QComboBox(box);
		mode->addItems({ tr("Normal"), tr("At least"), tr("At most") });
		sizeEdit = new QLineEdit(box);
		sizeEdit->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[0-9]*")), sizeEdit));
		sizeUnit = new QComboBox(box);
		sizeUnit->addItems({ tr("B"), tr("KiB"), tr("MiB"), tr("GiB") });
		sizeUnit->setCurrentIndex(2);
		row->addWidget(mode);
		row->addWidget(sizeEdit, 1);
		row->addWidget(sizeUnit);
		optionsLayout->addWidget(box);
	}
	{
		auto* box = new GroupBox(tr("File type"), form);
		setHelp(box, "IDH_SEARCH_TYPE");
		auto* row = new QVBoxLayout(box);
		fileType = new QComboBox(box);
		fileType->setObjectName(QStringLiteral("fileType"));
		limitWidth(fileType, 12);
		row->addWidget(fileType);
		optionsLayout->addWidget(box);
		fillFileType(text.isEmpty() ? qs(settings->get(dcpp::SettingsManager::LAST_SEARCH_TYPE))
			: qs(dcpp::SearchManager::getTypeStr(initialType)));
	}
	{
		auto* box = new GroupBox(tr("Search options"), form);
		auto* column = new QVBoxLayout(box);
		onlyFree = new QCheckBox(tr("Only users with free slots"), box);
		onlyFree->setChecked(settings->get(dcpp::SettingsManager::SEARCH_ONLY_FREE_SLOTS));
		setHelp(onlyFree, "IDH_SEARCH_SLOTS");
		hideShared = new QCheckBox(tr("Hide files already in share"), box);
		hideShared->setChecked(settings->get(dcpp::SettingsManager::SEARCH_FILTER_SHARED));
		setHelp(hideShared, "IDH_SEARCH_SHARE");
		column->addWidget(onlyFree);
		column->addWidget(hideShared);
		optionsLayout->addWidget(box);
	}
	{
		auto* box = new GroupBox(tr("Hubs"), form);
		setHelp(box, "IDH_SEARCH_HUBS");
		auto* column = new QVBoxLayout(box);
		hubs = new QListWidget(box);
		hubs->setAccessibleName(tr("Hubs"));
		hubs->setObjectName(QStringLiteral("hubs"));
		column->addWidget(hubs);
		for(const auto& label : { tr("Hubs where I'm op"), tr("Hubs with secure transfers") }) {
			addHubRow(hubs, label, label)->setCheckState(Qt::Unchecked);
		}
		optionsLayout->addWidget(box, 1);
		connect(hubs, &QListWidget::itemChanged, this, &SearchFrame::hubItemChanged);
	}

	// The results.
	auto* resultsSide = new QWidget(splitter);
	auto* resultsLayout = new QVBoxLayout(resultsSide);
	resultsLayout->setContentsMargins(0, 0, 0, 0);
	model = new SearchModel(this);
	proxy = new SearchProxy(this);
	proxy->setSourceModel(model);
	view = new QTreeView(resultsSide);
	view->setAccessibleName(tr("Search results"));
	view->setObjectName(QStringLiteral("results"));
	view->setModel(proxy);
	view->setSortingEnabled(true);
	view->setSelectionMode(QAbstractItemView::ExtendedSelection);
	view->setSelectionBehavior(QAbstractItemView::SelectRows);
	view->setContextMenuPolicy(Qt::CustomContextMenu);
	view->setUniformRowHeights(true);
	view->setAllColumnsShowFocus(true);
	for(int i = 0; i < ColumnCount; ++i) {
		view->header()->resizeSection(i, columnWidth[i]);
	}
	restoreColumns(view->header(), qs(settings->get(dcpp::SettingsManager::SEARCHFRAME_ORDER)), qs(settings->get(dcpp::SettingsManager::SEARCHFRAME_WIDTHS)));
	settings->setDefault(dcpp::SettingsManager::SEARCHFRAME_SORT, tableSortSetting(Hits, false));
	restoreSort(view, settings->get(dcpp::SettingsManager::SEARCHFRAME_SORT));
	resultsLayout->addWidget(view, 1);
	{
		auto* row = new QHBoxLayout();
		row->addWidget(new QLabel(tr("Filter search results:"), resultsSide));
		QStringList names;
		QVector<bool> numerical;
		for(int i = 0; i < ColumnCount; ++i) {
			names << model->headerData(i, Qt::Horizontal).toString();
			numerical << numericalColumn[i];
		}
		filter = new ListFilter(names, numerical, resultsSide);
		filter->setPlaceholder(tr("Filter search results"));
		setHelp(filter, "IDH_SEARCH_FILTER");
		row->addWidget(filter, 1);
		resultsLayout->addLayout(row);
	}
	splitter->setStretchFactor(0, 0);
	splitter->setStretchFactor(1, 1);
	{
		// The options take the share of the window that was left to them last time.
		const double fraction = std::clamp(static_cast<double>(settings->get(dcpp::SettingsManager::SEARCH_PANED_POS)), 0.05, 0.6);
		splitter->setSizes({ static_cast<int>(fraction * 1000), static_cast<int>((1 - fraction) * 1000) });
		restored = true;
	}

	// The status line.
	{
		auto* row = new StatusRow(this);
		showOptions = new QCheckBox(tr("Show options"), this);
		showOptions->setChecked(true);
		row->addLeadingWidget(showOptions);
		statusLabel = row->message();
		countLabel = row->addCell("count");
		droppedLabel = row->addCell("dropped");
		outer->addWidget(row);
		connect(showOptions, &QCheckBox::toggled, options, &QWidget::setVisible);
	}

	countdown = new QTimer(this);
	countdown->setInterval(1000);
	connect(countdown, &QTimer::timeout, this, &SearchFrame::eachSecond);

	proxy->accepts = [this](const SearchEntry& entry) {
		return filter->isEmpty() || filter->match(preparation, [&entry](int column) { return entry.filterText(column); });
	};
	connect(filter, &ListFilter::changed, this, &SearchFrame::updateList);
	connect(view, &QTreeView::doubleClicked, this, [this] { downloadSelected(); });
	connect(view, &QTreeView::customContextMenuRequested, this, &SearchFrame::contextMenu);
	connect(onlyFree, &QCheckBox::toggled, this, [](bool on) { dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::SEARCH_ONLY_FREE_SLOTS, on); });
	connect(hideShared, &QCheckBox::toggled, this, [](bool on) { dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::SEARCH_FILTER_SHARED, on); });
	auto* remove = new QShortcut(QKeySequence::Delete, view);
	remove->setContext(Qt::WidgetShortcut);
	connect(remove, &QShortcut::activated, this, &SearchFrame::removeSelected);
	connect(new QShortcut(QKeySequence(Qt::ALT | Qt::Key_I), this), &QShortcut::activated, this, [this] { filter->textBox()->setFocus(); });
	updateStatusCount();

	// The hubs that are connected now, and the ones that come after.
	{
		auto* clients = dcpp::ClientManager::getInstance();
		std::vector<HubData> connected;
		{
			auto lock = clients->lock();
			for(auto* client : clients->getClients()) {
				if(client->isConnected()) {
					connected.push_back(Listener::hubData(client));
				}
			}
		}
		for(const auto& data : connected) {
			hubAdded(data);
		}
	}
	queue = new WorkQueue(this);
	connect(queue, &WorkQueue::linesLeftOut, this, [this](const QString&, quint64 count) { addDropped(static_cast<int>(std::min<quint64>(count, 1000000000))); });
	listener = std::make_unique<Listener>(this);

	if(!text.isEmpty()) {
		lastSearches().push_back(text);
		searchEdit->insertItem(0, text);
		searchEdit->setCurrentIndex(0);
		runSearch();
	} else {
		mode->setCurrentIndex(1);
	}
	searchEdit->setFocus();
}

SearchFrame::~SearchFrame() {
	// Nothing more is told to the window once it goes.
	listener.reset();
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::SEARCHFRAME_ORDER, ss(columnOrder(view->header())));
	settings->set(dcpp::SettingsManager::SEARCHFRAME_WIDTHS, ss(columnWidths(view->header())));
	settings->set(dcpp::SettingsManager::SEARCHFRAME_SORT, sortSetting(view));
	const auto sizes = splitter->sizes();
	if(sizes.size() == 2 && sizes[0] + sizes[1] > 0 && showOptions->isChecked() && options->width() > 0) {
		settings->set(dcpp::SettingsManager::SEARCH_PANED_POS, static_cast<float>(sizes[0]) / static_cast<float>(sizes[0] + sizes[1]));
	}
}

QString SearchFrame::statusText() const {
	return statusLabel->text() + QLatin1Char('|') + countLabel->text() + QLatin1Char('|') + droppedLabel->text();
}

void SearchFrame::refreshCountries() {
	model->refreshAll();
	proxy->invalidate();
}

int SearchFrame::resultCount() const {
	return model->total();
}

int SearchFrame::shownCount() const {
	return proxy->visible();
}

void SearchFrame::setStatus(const QString& text) {
	statusLabel->setText(text);
}

void SearchFrame::setSearchTitle(const QString& text) {
	setTitle(tr("Search - %1").arg(text));
}

void SearchFrame::fillFileType(const QString& select) {
	struct Item {
		QString name;
		int type;
	};
	std::vector<Item> items;
	for(int type = dcpp::SearchManager::TYPE_ANY; type != dcpp::SearchManager::TYPE_LAST; ++type) {
		items.push_back({ qs(dcpp::SearchManager::getTypeStr(type)), type });
	}
	for(const auto& type : dcpp::SettingsManager::getInstance()->getSearchTypes()) {
		// The numbers 1 to 6 are the predefined types; the others are the user's own.
		if(type.first.size() > 1 || type.first[0] < '1' || type.first[0] > '6') {
			items.push_back({ qs(type.first), dcpp::SearchManager::TYPE_ANY });
		}
	}
	std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.name.compare(b.name, Qt::CaseInsensitive) < 0; });
	fileType->clear();
	int selected = -1;
	for(const auto& item : items) {
		fileType->addItem(item.name, item.type);
		if(selected < 0 && item.name == select) {
			selected = fileType->count() - 1;
		}
	}
	fileType->setCurrentIndex(selected < 0 ? 0 : selected);
}

bool SearchFrame::applyHubOptions(QListWidgetItem* item, bool op, bool secure) {
	const bool onlyOp = hubs->item(OptionOnlyOp)->checkState() == Qt::Checked;
	const bool onlySecure = hubs->item(OptionOnlySecure)->checkState() == Qt::Checked;
	if(!onlyOp && !onlySecure) {
		return false;
	}
	item->setCheckState((!onlyOp || op) && (!onlySecure || secure) ? Qt::Checked : Qt::Unchecked);
	return true;
}

void SearchFrame::hubAdded(const HubData& data) {
	for(int i = 2; i < hubs->count(); ++i) {
		if(hubs->item(i)->data(UrlRole).toString() == data.url) {
			return;
		}
	}
	updatingHubs = true;
	auto* item = addHubRow(hubs, data.name.isEmpty() ? data.url : data.name, hubTip(data.name, data.url));
	item->setData(UrlRole, data.url);
	item->setData(OpRole, data.op);
	item->setData(SecureRole, data.secure);
	if(!applyHubOptions(item, data.op, data.secure)) {
		// A search for one hub stays in that hub, also when other hubs connect or reconnect.
		item->setCheckState(scope.isEmpty() || dcpp::hubHintsEqual(ss(data.url), ss(scope)) ? Qt::Checked : Qt::Unchecked);
	}
	updatingHubs = false;
}

void SearchFrame::hubChanged(const HubData& data) {
	for(int i = 2; i < hubs->count(); ++i) {
		auto* item = hubs->item(i);
		if(item->data(UrlRole).toString() == data.url) {
			updatingHubs = true;
			item->setText(data.name.isEmpty() ? data.url : data.name);
			item->setToolTip(hubTip(data.name, data.url));
			item->setData(OpRole, data.op);
			item->setData(SecureRole, data.secure);
			applyHubOptions(item, data.op, data.secure);
			updatingHubs = false;
			return;
		}
	}
}

void SearchFrame::hubRemoved(const QString& url) {
	for(int i = 2; i < hubs->count(); ++i) {
		if(hubs->item(i)->data(UrlRole).toString() == url) {
			updatingHubs = true;
			delete hubs->takeItem(i);
			updatingHubs = false;
			return;
		}
	}
}

void SearchFrame::hubItemChanged(QListWidgetItem* item) {
	if(updatingHubs) {
		return;
	}
	const int row = hubs->row(item);
	if(row != OptionOnlyOp && row != OptionOnlySecure) {
		return;
	}
	updatingHubs = true;
	if(item->checkState() == Qt::Checked) {
		// The hubs that are not of the kind are left out, and the two options are exclusive (as radio buttons).
		for(int i = 2; i < hubs->count(); ++i) {
			auto* hub = hubs->item(i);
			if(!hub->data(row == OptionOnlyOp ? OpRole : SecureRole).toBool()) {
				hub->setCheckState(Qt::Unchecked);
			}
		}
		hubs->item(row == OptionOnlyOp ? OptionOnlySecure : OptionOnlyOp)->setCheckState(Qt::Unchecked);
	}
	updatingHubs = false;
}

void SearchFrame::runSearch() {
	auto* settings = dcpp::SettingsManager::getInstance();
	if(initialType == dcpp::SearchManager::TYPE_ANY) {
		const auto text = ss(fileType->currentText());
		if(text != settings->get(dcpp::SettingsManager::LAST_SEARCH_TYPE)) {
			settings->set(dcpp::SettingsManager::LAST_SEARCH_TYPE, text);
		}
	}

	QString s = searchEdit->currentText().trimmed();
	if(s.isEmpty()) {
		return;
	}

	int type = fileType->currentData().toInt();
	if(type == dcpp::SearchManager::TYPE_TTH) {
		s = s.simplified().remove(QLatin1Char(' '));
		if(!magnet::isTth(s)) {
			const auto message = tr("Invalid input value for TTH search");
			setStatus(message);
			setSearchTitle(message);
			return;
		}
	}

	dcpp::StringList clients;
	for(int i = 2; i < hubs->count(); ++i) {
		if(hubs->item(i)->checkState() == Qt::Checked) {
			clients.push_back(ss(hubs->item(i)->data(UrlRole).toString()));
		}
	}
	if(clients.empty()) {
		bool connected = scope.isEmpty();
		for(int i = 2; !connected && i < hubs->count(); ++i) {
			connected = dcpp::hubHintsEqual(ss(hubs->item(i)->data(UrlRole).toString()), ss(scope));
		}
		if(!connected) {
			const auto message = tr("Not connected to the hub this search is for");
			setStatus(message);
			setSearchTitle(message);
		}
		return;
	}

	double bytes = sizeEdit->text().toDouble();
	switch(sizeUnit->currentIndex()) {
	case 1: bytes *= 1024.0; break;
	case 2: bytes *= 1024.0 * 1024.0; break;
	case 3: bytes *= 1024.0 * 1024.0 * 1024.0; break;
	}
	const auto wanted = static_cast<int64_t>(bytes);

	model->clear();

	// New searches go to the top of the drop-down list.
	if(!lastSearches().contains(s)) {
		const int limit = std::max(settings->get(dcpp::SettingsManager::SEARCH_HISTORY) - 1, 0);
		if(searchEdit->count() > limit && searchEdit->count() > 0) {
			searchEdit->removeItem(limit);
		}
		searchEdit->insertItem(0, s);
		while(lastSearches().size() > limit) {
			lastSearches().removeFirst();
		}
		lastSearches().push_back(s);
		searchEdit->setCurrentIndex(0);
	}

	currentSearch = s.split(QLatin1Char(' '), Qt::SkipEmptyParts);
	// The words that start with - are for the results to leave out; they are not sent.
	QStringList words;
	for(const auto& word : currentSearch) {
		if(!word.startsWith(QLatin1Char('-'))) {
			words << word;
		}
	}
	const QString sent = words.join(QLatin1Char(' '));
	token = QString::number(dcpp::Util::rand());

	auto sizeMode = static_cast<dcpp::SearchManager::SizeModes>(mode->currentIndex());
	if(wanted == 0) {
		sizeMode = dcpp::SearchManager::SIZE_DONTCARE;
	}

	// The extensions of a type that is a list of them.
	dcpp::StringList extensions;
	try {
		if(type == dcpp::SearchManager::TYPE_ANY) {
			extensions = settings->getExtensions(ss(fileType->currentText()));
		} else if(type > dcpp::SearchManager::TYPE_ANY && type < dcpp::SearchManager::TYPE_DIRECTORY) {
			extensions = settings->getExtensions(std::string(1, static_cast<char>('0' + type)));
		}
	} catch(const dcpp::SearchTypeException&) {
		type = dcpp::SearchManager::TYPE_ANY;
	}

	setStatus(tr("Searching for %1...").arg(sent));
	countLabel->setText(QString());
	droppedLabel->setText(QString());
	dropped = 0;
	isHash = type == dcpp::SearchManager::TYPE_TTH;
	setSearchTitle(sent);
	updateStatusCount();

	searchedHubs.clear();
	auto* searches = dcpp::SearchManager::getInstance();
	if(searches->okToSearch()) {
		searches->search(clients, ss(sent), wanted, static_cast<dcpp::SearchManager::TypeModes>(type), sizeMode, ss(token), extensions);
		for(const auto& hub : clients) {
			searchedHubs << qs(hub);
		}
		if(settings->get(dcpp::SettingsManager::CLEAR_SEARCH)) {
			// Only cleared when the search was sent.
			searchEdit->clearEditText();
		}
	} else {
		const auto wait = searches->timeToSearch();
		const auto message = wait == 1 ? tr("Searching too soon, next search in %1 second").arg(wait) : tr("Searching too soon, next search in %1 seconds").arg(wait);
		setStatus(message);
		setSearchTitle(message);
		countdown->start();
	}
}

void SearchFrame::eachSecond() {
	const int wait = dcpp::SearchManager::getInstance()->timeToSearch();
	if(wait > 0) {
		const auto message = wait == 1 ? tr("Searching too soon, next search in %1 second").arg(wait) : tr("Searching too soon, next search in %1 seconds").arg(wait);
		setStatus(message);
		setSearchTitle(message);
		return;
	}
	countdown->stop();
	setStatus(tr("Ready to search..."));
	setTitle(tr("Search - Ready to search..."));
}

void SearchFrame::addDropped(int count) {
	dropped = std::min(dropped, 1000000000) + count;
	droppedLabel->setText(tr("%1 dropped").arg(dropped));
}

void SearchFrame::updateStatusCount() {
	const int current = proxy->visible();
	const int all = model->total();
	if(current >= all) {
		countLabel->setText(current == 1 ? tr("%1 item").arg(current) : tr("%1 items").arg(current));
	} else {
		countLabel->setText(tr("%1 / %2 items").arg(current).arg(all));
	}
}

void SearchFrame::updateList() {
	preparation = filter->prepare();
	proxy->invalidate();
	updateStatusCount();
}

void SearchFrame::addResult(const dcpp::SearchResultPtr& psr) {
	using dcpp::SearchResult;
	auto& sr = *psr;

	// Check that this is really a relevant search result...
	if(currentSearch.isEmpty()) {
		return;
	}
	if(!sr.getToken().empty() /* NMDC searches have no token */ && sr.getToken() != ss(token)) {
		addDropped();
		return;
	}
	// Without a token, the answer to another search for the same thing looks like one to ours.
	if(!scope.isEmpty() && sr.getToken().empty()) {
		const bool searched = std::any_of(searchedHubs.begin(), searchedHubs.end(), [&sr](const QString& hub) {
			return dcpp::hubHintsEqual(ss(hub), sr.getUser().hint);
		});
		if(!searched) {
			addDropped();
			return;
		}
	}
	if(isHash) {
		if(sr.getType() != SearchResult::TYPE_FILE || dcpp::TTHValue(ss(currentSearch.front())) != sr.getTTH()) {
			addDropped();
			return;
		}
	} else {
		for(const auto& word : currentSearch) {
			const bool negative = word.startsWith(QLatin1Char('-'));
			if((!negative && dcpp::Util::findSubString(sr.getFile(), ss(word)) == std::string::npos) ||
				(negative && word.size() != 1 && dcpp::Util::findSubString(sr.getFile(), ss(word.mid(1))) != std::string::npos))
			{
				addDropped();
				return;
			}
		}
	}

	// Drop results for files that are already shared.
	if(hideShared->isChecked() && dcpp::ShareManager::getInstance()->isTTHShared(sr.getTTH())) {
		addDropped();
		return;
	}
	// Reject results without free slots.
	if(onlyFree->isChecked() && sr.getFreeSlots() < 1) {
		addDropped();
		return;
	}

	// Check the earlier results for duplicates, and for the same file from another user.
	SearchEntry* parent = nullptr;
	for(int i = 0; i < model->rootCount() && !parent; ++i) {
		auto* root = model->root(i);
		for(const auto& other : root->srs) {
			const bool sameUser = sr.getUser() == other->getUser();
			if(sameUser && sr.getFile() == other->getFile()) {
				return;
			}
			if(sr.getType() == SearchResult::TYPE_FILE && other->getType() == SearchResult::TYPE_FILE && sr.getTTH() == other->getTTH()) {
				if(sameUser || sr.getSize() != other->getSize()) {
					return;
				}
				// A parent for the new result. With the second user the first one is shown among the children too.
				parent = root;
				if(root->srs.size() == 1) {
					const auto first = other;
					model->addChild(root, first);
				}
				root->srs.push_back(psr);
				model->refresh(root);
				break;
			}
		}
	}

	if(parent) {
		model->addChild(parent, psr);
	} else {
		model->addRoot(psr);
	}
	updateStatusCount();
	markDirty(dcpp::SettingsManager::BOLD_SEARCH);
}

QVector<SearchEntry*> SearchFrame::selected() const {
	QVector<SearchEntry*> result;
	for(const auto& index : view->selectionModel()->selectedRows()) {
		result.push_back(model->entry(proxy->mapToSource(index)));
	}
	return result;
}

void SearchFrame::removeSelected() {
	std::set<SearchEntry*> entries;
	for(auto* entry : selected()) {
		entries.insert(entry);
	}
	model->remove(entries);
	updateStatusCount();
}

void SearchFrame::downloadSelected() {
	download(Download::Folder, filepickers::downloadFolder());
}

void SearchFrame::download(Download how, const QString& target) {
	using dcpp::QueueManager;
	int total = 0, ignored = 0;
	QString error;
	const bool shift = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
	const auto folder = how == Download::Target ? target : systemFolder(target);

	auto addFile = [&](SearchEntry* entry, const QString& path) {
		for(const auto& sr : entry->srs) {
			++total;
			try {
				QueueManager::getInstance()->add(ss(path), sr->getSize(), sr->getTTH(), sr->getUser());
			} catch(const dcpp::Exception& e) {
				++ignored;
				error = qs(e.getError());
			}
		}
		if(shift) {
			QueueManager::getInstance()->setPriority(ss(path), dcpp::QueueItem::HIGHEST);
		}
	};
	auto addDirectory = [&](SearchEntry* entry, const QString& directory) {
		++total;
		QueueManager::getInstance()->addDirectory(directory.isEmpty() ? entry->srs.front()->getFile() : ss(directory),
			entry->srs.front()->getUser(), ss(folder), shift ? dcpp::QueueItem::HIGHEST : dcpp::QueueItem::DEFAULT);
	};

	for(auto* entry : selected()) {
		if(how == Download::Whole) {
			addDirectory(entry, entry->isDirectory() ? QString() : entry->columns[Path]);
		} else if(entry->isDirectory()) {
			addDirectory(entry, QString());
		} else if(how == Download::Target) {
			addFile(entry, target);
		} else {
			addFile(entry, folder + entry->columns[File]);
		}
	}
	if(total) {
		setStatus(ignored ? tr("%1 / %2 sources ignored: %3").arg(ignored).arg(total).arg(error) : total == 1 ? tr("%1 source added").arg(total) : tr("%1 sources added").arg(total));
	}
}

void SearchFrame::downloadTo() {
	const auto items = selected();
	if(items.size() == 1 && !items.front()->isDirectory()) {
		const auto path = filedialogs::saveFile(this, tr("Download to..."), filepickers::downloadToFolder() + items.front()->columns[File]);
		if(!path.isEmpty()) {
			filepickers::addLastDir(QFileInfo(path).absolutePath());
			download(Download::Target, path);
		}
		return;
	}
	const auto folder = filedialogs::folder(this, tr("Download to..."), filepickers::downloadToFolder());
	if(!folder.isEmpty()) {
		filepickers::addLastDir(folder);
		download(Download::Folder, folder);
	}
}

void SearchFrame::downloadWholeTo() {
	const auto folder = filedialogs::folder(this, tr("Download whole directory to..."), filepickers::downloadToFolder());
	if(!folder.isEmpty()) {
		filepickers::addLastDir(folder);
		download(Download::Whole, folder);
	}
}

void SearchFrame::viewAsText() {
	try {
		for(auto* entry : selected()) {
			const auto& sr = entry->srs.front();
			if(sr->getType() == dcpp::SearchResult::TYPE_FILE) {
				dcpp::QueueManager::getInstance()->add(dcpp::Util::getTempPath() + sr->getFileName(), sr->getSize(), sr->getTTH(), sr->getUser(),
					dcpp::QueueItem::FLAG_CLIENT_VIEW | dcpp::QueueItem::FLAG_TEXT);
			}
		}
	} catch(const dcpp::Exception& e) {
		setStatus(qs(e.getError()));
	}
}

void SearchFrame::contextMenu(const QPoint& position) {
	std::unique_ptr<QMenu> menu(makeMenu());
	if(menu) {
		menu->exec(view->viewport()->mapToGlobal(position));
	}
}

QMenu* SearchFrame::makeMenu() {
	const auto items = selected();
	if(items.isEmpty()) {
		return nullptr;
	}
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto favoriteDirs = favorites->getFavoriteDirs();

	// What the chosen results have in common: one hash, the users.
	bool hasTth = true;
	dcpp::TTHValue tth;
	QString name;
	qint64 firstSize = 0;
	bool first = true;
	QVector<UserRow> users;
	QStringList hints;
	for(auto* entry : items) {
		const auto& sr = entry->srs.front();
		if(first) {
			tth = sr->getTTH();
			name = entry->columns[File];
			firstSize = sr->getSize();
			first = false;
		} else if(hasTth && tth != sr->getTTH()) {
			hasTth = false;
		}
		for(const auto& hit : entry->srs) {
			const auto cid = qs(hit->getUser().user->getCID().toBase32());
			const bool known = std::any_of(users.begin(), users.end(), [&cid](const UserRow& row) { return row.cid == cid; });
			if(!known) {
				UserRow row;
				row.cid = cid;
				const auto nicks = dcpp::ClientManager::getInstance()->getNicks(hit->getUser().user->getCID());
				row.nick = nicks.empty() ? QString() : qs(nicks.front());
				users.push_back(row);
				hints << qs(hit->getUser().hint);
			}
		}
	}
	const bool hash = hasTth && static_cast<bool>(tth);

	auto* menu = new QMenu(this);
	setMenuTitle(menu, hasTth ? fileIcon(name) : icon(), hasTth ? name : tr("%1 results").arg(items.size()));

	auto* downloadAction = menu->addAction(resIcon("Download"), tr("&Download"), this, [this] { downloadSelected(); });
	{
		QFont bold = downloadAction->font();
		bold.setBold(true);
		downloadAction->setFont(bold);
	}
	// Download to... (the favorite folders, a folder to browse for, the last ones, and where the file already goes).
	{
		auto* sub = menu->addMenu(tr("Download to..."));
		for(const auto& dir : favoriteDirs) {
			const auto path = qs(dir.first);
			sub->addAction(qs(dir.second), this, [this, path] { download(Download::Folder, path); });
		}
		if(!favoriteDirs.empty()) {
			sub->addSeparator();
		}
		sub->addAction(tr("&Browse..."), this, [this] { downloadTo(); });
		const auto& recent = filepickers::lastDirs();
		if(!recent.isEmpty()) {
			sub->addSeparator();
			for(auto it = recent.crbegin(); it != recent.crend(); ++it) {
				const auto path = *it;
				sub->addAction(path, this, [this, path] { download(Download::Folder, path); });
			}
		}
		if(hash) {
			targets.clear();
			for(const auto& target : dcpp::QueueManager::getInstance()->getTargets(tth)) {
				targets << qs(target);
			}
			if(!targets.isEmpty()) {
				sub->addSeparator();
				for(const auto& path : targets) {
					sub->addAction(path, this, [this, path] { download(Download::Target, path); });
				}
			}
		}
	}
	menu->addAction(tr("Download whole directory"), this, [this] { download(Download::Whole, filepickers::downloadFolder()); });
	{
		auto* sub = menu->addMenu(tr("Download whole directory to..."));
		for(const auto& dir : favoriteDirs) {
			const auto path = qs(dir.first);
			sub->addAction(qs(dir.second), this, [this, path] { download(Download::Whole, path); });
		}
		if(!favoriteDirs.empty()) {
			sub->addSeparator();
		}
		sub->addAction(tr("&Browse..."), this, [this] { downloadWholeTo(); });
		const auto& recent = filepickers::lastDirs();
		if(!recent.isEmpty()) {
			sub->addSeparator();
			for(auto it = recent.crbegin(); it != recent.crend(); ++it) {
				const auto path = *it;
				sub->addAction(path, this, [this, path] { download(Download::Whole, path); });
			}
		}
	}
	menu->addAction(tr("&View as text"), this, [this] { viewAsText(); });

	if(hash) {
		menu->addSeparator();
		const auto hashText = qs(tth.toBase32());
		const auto where = scope;
		menu->addAction(resIcon("Search"), tr("Search for alternates"), this, [this, hashText, where] {
			Q_EMIT searchRequested(hashText, dcpp::SearchManager::TYPE_TTH, where);
		});
		menu->addAction(resIcon("Magnet"), tr("Copy magnet link to clipboard"), this, [hashText, name, firstSize] {
			QGuiApplication::clipboard()->setText(magnet::make(hashText, name, firstSize));
		});
	}

	menu->addSeparator();
	{
		const auto hub = hints.isEmpty() ? QString() : hints.front();
		const auto file = items.size() == 1 ? qs(dcpp::Util::getFilePath(items.front()->srs.front()->getFile(), '\\')) : QString();
		const auto row = users.isEmpty() ? UserRow() : users.front();
		menu->addAction(resIcon("OpenFileList"), tr("Get file list"), this, [this, row, hub, file] {
			Q_EMIT fileListRequested(row.cid, hub, row.nick, file);
		})->setEnabled(users.size() == 1);
		UserMenuActions actions;
		actions.privateMessage = [this, hub](const UserRow& user) { Q_EMIT privateChatRequested(user.cid, hub, user.nick); };
		auto* userMenu = makeUserMenu(menu, hub, users, actions);
		for(auto* action : userMenu->actions()) {
			menu->addAction(action);
		}
	}

	// A user that is in more than one hub: the one to connect through.
	if(users.size() == 1) {
		const dcpp::CID cid(ss(users.front().cid));
		std::vector<std::pair<std::string, std::string>> connected;
		for(const auto& hub : dcpp::ClientManager::getInstance()->getHubs(cid)) {
			const bool known = std::any_of(connected.begin(), connected.end(), [&hub](const std::pair<std::string, std::string>& item) {
				return dcpp::hubHintsEqual(item.first, hub.first);
			});
			if(!known) {
				connected.push_back(hub);
			}
		}
		if(connected.size() > 1) {
			auto* through = menu->addMenu(tr("Connect through..."));
			for(const auto& hub : connected) {
				const auto url = qs(hub.first);
				const auto hubName = qs(hub.second);
				auto* action = through->addAction(hubName.isEmpty() ? url : tr("%1 (%2)").arg(hubName, url), this, [this, cid, url, hubName] {
					auto set = [&](SearchEntry* entry) {
						for(auto& hit : entry->srs) {
							if(hit->getUser().user->getCID() == cid) {
								hit->getUser().hint = ss(url);
							}
						}
					};
					for(int i = 0; i < model->rootCount(); ++i) {
						set(model->root(i));
						for(auto& child : model->root(i)->children) {
							set(child.get());
						}
					}
					setStatus(tr("%1 will connect through %2").arg(nicksOfCid(cid), hubName.isEmpty() ? url : hubName));
				});
				action->setCheckable(true);
				action->setChecked(dcpp::hubHintsEqual(ss(hints.front()), hub.first));
			}
		}
	}

	menu->addSeparator();
	menu->addAction(resIcon("Remove"), tr("&Remove"), this, [this] { removeSelected(); });
	addCopyMenu(menu, view);

	// The commands of the hubs the results are from, run for each result (once for each user when the command says so).
	{
		struct Hit {
			QString cid, hub, path, tth, name;
			qint64 size;
			bool file;
		};
		auto hits = std::make_shared<std::vector<Hit>>();
		QStringList hubList;
		for(auto* entry : items) {
			for(const auto& hit : entry->srs) {
				Hit each;
				each.cid = qs(hit->getUser().user->getCID().toBase32());
				each.hub = qs(hit->getUser().hint);
				each.path = qs(hit->getFile());
				each.file = hit->getType() == dcpp::SearchResult::TYPE_FILE;
				each.tth = each.file ? qs(hit->getTTH().toBase32()) : QString();
				each.name = qs(dcpp::Util::getFileName(hit->getFile()));
				each.size = hit->getSize();
				hits->push_back(each);
				if(!hubList.contains(each.hub)) {
					hubList << each.hub;
				}
			}
		}
		addUserCommands(menu, dcpp::UserCommand::CONTEXT_SEARCH, hubList, this,
			[hits](const dcpp::UserCommand& command, const LineParams& params) {
				QSet<QString> done;
				for(const auto& hit : *hits) {
					if(command.once()) {
						if(done.contains(hit.cid)) {
							continue;
						}
						done.insert(hit.cid);
					}
					const auto link = hit.file ? magnet::make(hit.tth, hit.name, hit.size) : QString();
					sendUserCommand(hit.cid, hit.hub, command, params, fileCommandParams(hit.file, hit.path, hit.size, hit.tth, link));
				}
			});
	}
	return menu;
}

} // namespace nox
