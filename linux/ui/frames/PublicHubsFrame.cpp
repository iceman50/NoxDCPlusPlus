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

#include "PublicHubsFrame.h"

#include "Convert.h"
#include "Core.h"
#include "FavoriteEvents.h"
#include "ListFilter.h"
#include "MenuTitle.h"
#include "StatusRow.h"
#include "TableState.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QAbstractTableModel>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStatusBar>
#include <QTreeView>
#include <QVBoxLayout>

#include <dcpp/core/version.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

const char* const PublicHubsFrame::id = "PublicHubs";

namespace {

enum Column { Status, Name, Description, Users, Address, Country, Shared, MinShare, MinSlots, MaxHubs, MaxUsers, Reliability, Rating, ColumnCount };
const bool numericalColumn[ColumnCount] = { false, false, false, true, false, false, true, true, true, true, true, true, false };

struct HubRow {
	QString name, description, address, country, rating;
	qint64 shared = 0, minShare = 0;
	int users = 0, minSlots = 0, maxHubs = 0, maxUsers = 0;
	double reliability = 0;
	QString status;
	QIcon icon;
};

QString sizeText(qint64 bytes) {
	return qs(dcpp::Util::formatBytes(bytes));
}

} // namespace

class PublicHubsModel : public QAbstractTableModel {
public:
	enum { SortRole = Qt::UserRole + 1 };

	using QAbstractTableModel::QAbstractTableModel;

	void setRows(QVector<HubRow> newRows) {
		beginResetModel();
		rows = std::move(newRows);
		endResetModel();
	}

	/** A hub changed state: the rows with this address. */
	void updateStatus(const QString& url) {
		for(int i = 0; i < rows.size(); ++i) {
			if(rows[i].address.compare(url, Qt::CaseInsensitive) == 0) {
				const auto status = hubStatus(rows[i].address);
				rows[i].status = status.text;
				rows[i].icon = status.icon;
				Q_EMIT dataChanged(index(i, Status), index(i, Status));
			}
		}
	}

	const HubRow* at(int row) const { return row >= 0 && row < rows.size() ? &rows[row] : nullptr; }

	int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : static_cast<int>(rows.size()); }
	int columnCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : ColumnCount; }

	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
		static const char* const names[ColumnCount] = { QT_TR_NOOP("Status"), QT_TR_NOOP("Name"), QT_TR_NOOP("Description"),
			QT_TR_NOOP("Users"), QT_TR_NOOP("Address"), QT_TR_NOOP("Country"), QT_TR_NOOP("Shared"), QT_TR_NOOP("Min share"),
			QT_TR_NOOP("Min slots"), QT_TR_NOOP("Max hubs"), QT_TR_NOOP("Max users"), QT_TR_NOOP("Reliability"), QT_TR_NOOP("Rating") };
		if(orientation == Qt::Horizontal && section >= 0 && section < ColumnCount) {
			if(role == Qt::DisplayRole) {
				return QObject::tr(names[section]);
			}
			if(role == Qt::TextAlignmentRole && numericalColumn[section]) {
				return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
			}
		}
		return QVariant();
	}

	QVariant data(const QModelIndex& index, int role) const override {
		if(!index.isValid() || index.row() >= rows.size()) {
			return QVariant();
		}
		const auto& row = rows[index.row()];
		const int column = index.column();
		if(role == Qt::DecorationRole && column == Status) {
			return row.icon;
		}
		if(role == Qt::TextAlignmentRole && numericalColumn[column]) {
			return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
		}
		if(role == Qt::ToolTipRole && column == Status) {
			return row.status;
		}
		if(role == SortRole) {
			switch(column) {
			case Users: return row.users;
			case Shared: return row.shared;
			case MinShare: return row.minShare;
			case MinSlots: return row.minSlots;
			case MaxHubs: return row.maxHubs;
			case MaxUsers: return row.maxUsers;
			case Reliability: return row.reliability;
			case Status: return row.status;
			}
			role = Qt::DisplayRole;
		}
		if(role != Qt::DisplayRole) {
			return QVariant();
		}
		switch(column) {
		case Status: return QVariant();
		case Name: return row.name;
		case Description: return row.description;
		case Users: return row.users;
		case Address: return row.address;
		case Country: return row.country;
		case Shared: return sizeText(row.shared);
		case MinShare: return sizeText(row.minShare);
		case MinSlots: return row.minSlots;
		case MaxHubs: return row.maxHubs;
		case MaxUsers: return row.maxUsers;
		case Reliability: return qs(dcpp::Util::toString(static_cast<float>(row.reliability)));
		case Rating: return row.rating;
		}
		return QVariant();
	}

private:
	QVector<HubRow> rows;
};

PublicHubsFrame::PublicHubsFrame(FavoriteEvents* events, QWidget* parent) : Frame(QString::fromLatin1(id), parent) {
	setTitle(tr("Public Hubs"));
	setIcon(resIcon("PublicHubs"));
	setHelpId("IDH_PUBLIC_HUBS");

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 2);
	layout->setSpacing(4);

	blacklist = new QPlainTextEdit(this);
	blacklist->setAccessibleName(tr("Blocked hubs"));
	blacklist->setReadOnly(true);
	blacklist->setMaximumHeight(130);
	blacklist->hide();
	layout->addWidget(blacklist);

	model = new PublicHubsModel(this);
	proxy = new QSortFilterProxyModel(this);
	proxy->setSourceModel(model);
	proxy->setSortRole(PublicHubsModel::SortRole);
	proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
	table = new QTreeView(this);
	table->setAccessibleName(tr("Public Hubs"));
	table->setModel(proxy);
	table->setRootIsDecorated(false);
	table->setUniformRowHeights(true);
	table->setSortingEnabled(true);
	table->setSelectionMode(QAbstractItemView::SingleSelection);
	table->setSelectionBehavior(QAbstractItemView::SelectRows);
	table->setContextMenuPolicy(Qt::CustomContextMenu);
	table->setItemsExpandable(false);
	const int widths[ColumnCount] = { 25, 200, 290, 50, 100, 100, 100, 100, 100, 100, 100, 100, 100 };
	for(int i = 0; i < ColumnCount; ++i) {
		table->header()->resizeSection(i, widths[i]);
	}
	auto* settings = dcpp::SettingsManager::getInstance();
	restoreColumns(table->header(), qs(settings->get(dcpp::SettingsManager::PUBLICHUBSFRAME_ORDER)),
		qs(settings->get(dcpp::SettingsManager::PUBLICHUBSFRAME_WIDTHS)));
	settings->setDefault(dcpp::SettingsManager::PUBLICHUBSFRAME_SORT, tableSortSetting(Users, false));
	restoreSort(table, settings->get(dcpp::SettingsManager::PUBLICHUBSFRAME_SORT));
	layout->addWidget(table, 1);

	auto* lower = new QHBoxLayout();
	{
		auto* box = new GroupBox(tr("F&ilter"), this);
		setHelp(box, "IDH_PUBLIC_HUBS_FILTER");
		auto* inner = new QHBoxLayout(box);
		QStringList columns;
		QVector<bool> numerical;
		for(int i = 0; i < ColumnCount; ++i) {
			columns << model->headerData(i, Qt::Horizontal).toString();
			numerical << numericalColumn[i];
		}
		filter = new ListFilter(columns, numerical, box);
		filter->setPlaceholder(tr("Filter hubs"));
		inner->addWidget(filter);
		lower->addWidget(box, 1);
	}
	{
		auto* box = new GroupBox(tr("Configured Public Hub Lists"), this);
		listsBox = box;
		setHelp(box, "IDH_PUBLIC_HUBS_LISTS");
		auto* inner = new QHBoxLayout(box);
		lists = new QComboBox(box);
		limitWidth(lists, 16);
		configureButton = new QPushButton(tr("&Configure"), box);
		refreshButton = new QPushButton(tr("&Refresh"), box);
		setHelp(refreshButton, "IDH_PUBLIC_HUBS_REFRESH");
		inner->addWidget(lists, 1);
		inner->addWidget(configureButton);
		inner->addWidget(refreshButton);
		lower->addWidget(box, 1);
	}
	layout->addLayout(lower);

	{
		auto* row = new StatusRow(this);
		statusLabel = row->message();
		hubsLabel = row->addCell("hubs");
		usersLabel = row->addCell("users");
		setHelp(hubsLabel, "IDH_PUBLIC_HUBS_HUBS");
		setHelp(usersLabel, "IDH_PUBLIC_HUBS_USERS");
		setHelp(statusLabel, "IDH_PUBLIC_HUBS_STATUS");
		layout->addWidget(row);
	}

	connect(filter, &ListFilter::changed, this, &PublicHubsFrame::updateList);
	connect(lists, &QComboBox::activated, this, [this] { listChosen(); });
	connect(configureButton, &QPushButton::clicked, this, &PublicHubsFrame::configure);
	connect(refreshButton, &QPushButton::clicked, this, &PublicHubsFrame::refreshList);
	connect(table, &QTreeView::doubleClicked, this, [this] { connectSelected(); });
	connect(table, &QTreeView::customContextMenuRequested, this, &PublicHubsFrame::contextMenu);
	connect(events, &FavoriteEvents::hubStatusChanged, model, &PublicHubsModel::updateStatus);
	connect(events, &FavoriteEvents::hubListStarting, this, [this](const QString& text) {
		statusLabel->setText(tr("Downloading public hub list... (%1)").arg(text));
	});
	connect(events, &FavoriteEvents::hubListFinished, this, &PublicHubsFrame::finished);

	updateDropDown();
	updateList();

	auto* favorites = dcpp::FavoriteManager::getInstance();
	if(favorites->isDownloading()) {
		statusLabel->setText(tr("Downloading public hub list..."));
		listsBox->setEnabled(false);
	} else if(favorites->getPublicHubs().empty()) {
		favorites->refresh();
	}
}

PublicHubsFrame::~PublicHubsFrame() {
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::PUBLICHUBSFRAME_ORDER, ss(columnOrder(table->header())));
	settings->set(dcpp::SettingsManager::PUBLICHUBSFRAME_WIDTHS, ss(columnWidths(table->header())));
	settings->set(dcpp::SettingsManager::PUBLICHUBSFRAME_SORT, sortSetting(table));
}

QString PublicHubsFrame::statusText() const {
	return statusLabel->text() + QLatin1Char('|') + hubsLabel->text() + QLatin1Char('|') + usersLabel->text();
}

int PublicHubsFrame::visibleHubs() const {
	return proxy->rowCount();
}

void PublicHubsFrame::updateDropDown() {
	lists->clear();
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto names = favorites->getHubLists();
	for(const auto& name : names) {
		lists->addItem(qs(name));
	}
	if(!names.empty()) {
		lists->setCurrentIndex(favorites->getSelectedHubList() % static_cast<int>(names.size()));
	}
}

void PublicHubsFrame::updateList() {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto blacklisted = favorites->blacklisted();
	if(blacklisted.empty()) {
		blacklist->hide();
		blacklist->clear();
	} else {
		blacklist->setPlainText(tr(
			"Warning: fraudulent hub list detected!\n\n"
			"The current hub list (%1) has been blacklisted by NoxDC++ for the following reason:\n"
			"%2\n\n"
			"It is strongly recommended that you do not connect to any of the hubs listed here "
			"and that you remove this hub list from your collection by using the \"Configure\" "
			"button below. Alternatively you can go to Settings / Downloads pane and click "
			"\"Reset Public Hub Lists\" button to get the list of latest known safe and working "
			"public hub list servers.").arg(qs(favorites->getCurrentHubList()), qs(blacklisted)));
		blacklist->show();
	}

	const auto entries = favorites->getPublicHubs();
	const auto preparation = filter->prepare();
	QVector<HubRow> rows;
	rows.reserve(static_cast<qsizetype>(entries.size()));
	qint64 users = 0;
	for(const auto& entry : entries) {
		HubRow row;
		row.name = qs(entry.getName());
		row.description = qs(entry.getDescription());
		row.address = qs(entry.getServer());
		row.country = qs(entry.getCountry());
		row.rating = qs(entry.getRating());
		row.shared = entry.getShared();
		row.minShare = entry.getMinShare();
		row.users = entry.getUsers();
		row.minSlots = entry.getMinSlots();
		row.maxHubs = entry.getMaxHubs();
		row.maxUsers = entry.getMaxUsers();
		row.reliability = entry.getReliability();
		if(!filter->isEmpty()) {
			// What the filter reads: the numbers as they are, the rest as text.
			const auto text = [&row](int column) -> QString {
				switch(column) {
				case Name: return row.name;
				case Description: return row.description;
				case Users: return QString::number(row.users);
				case Address: return row.address;
				case Country: return row.country;
				case Shared: return QString::number(row.shared);
				case MinShare: return QString::number(row.minShare);
				case MinSlots: return QString::number(row.minSlots);
				case MaxHubs: return QString::number(row.maxHubs);
				case MaxUsers: return QString::number(row.maxUsers);
				case Reliability: return qs(dcpp::Util::toString(static_cast<float>(row.reliability)));
				case Rating: return row.rating;
				}
				return QString();
			};
			if(!filter->match(preparation, text)) {
				continue;
			}
		}
		const auto status = hubStatus(row.address);
		row.status = status.text;
		row.icon = status.icon;
		users += row.users;
		rows.push_back(row);
	}
	const int shown = static_cast<int>(rows.size());
	model->setRows(std::move(rows));
	if(entries.size() > static_cast<size_t>(shown)) {
		hubsLabel->setText(tr("Hubs: %1 / %2").arg(shown).arg(entries.size()));
	} else {
		hubsLabel->setText(tr("Hubs: %1").arg(shown));
	}
	usersLabel->setText(tr("Users: %1").arg(users));
}

void PublicHubsFrame::listChosen() {
	listsBox->setEnabled(false);
	dcpp::FavoriteManager::getInstance()->setHubList(lists->currentIndex());
	updateList();
}

void PublicHubsFrame::finished(const QString& text, bool success, bool retryCached) {
	if(success) {
		updateList();
	} else if(retryCached) {
		// The download failed but there is a cached list: ask for that one.
		dcpp::FavoriteManager::getInstance()->refresh(false, true);
	}
	statusLabel->setText(text);
	listsBox->setEnabled(true);
}

void PublicHubsFrame::refreshList() {
	statusLabel->setText(tr("Downloading public hub list..."));
	dcpp::FavoriteManager::getInstance()->refresh(true);
	updateDropDown();
	listsBox->setEnabled(false);
}

namespace {

class HubListsDialog : public StringListDialog {
public:
	HubListsDialog(QWidget* parent, const QStringList& lists) : StringListDialog(parent, lists) { }

protected:
	QString title() const override { return QObject::tr("Configured Public Hub Lists"); }
	QString editTitle() const override { return QObject::tr("Hublist"); }
	QString editDescription() const override { return QObject::tr("Address"); }
	const char* helpId(HelpField field) const override {
		switch(field) {
		case HelpDialog: return "IDH_PUBLIC_HUB_LISTS";
		case HelpEditBox: return "IDH_PUBLIC_HUB_LISTS_EDIT_BOX";
		case HelpList: return "IDH_PUBLIC_HUB_LISTS_LIST";
		case HelpAdd: return "IDH_PUBLIC_HUB_LISTS_ADD";
		case HelpMoveUp: return "IDH_PUBLIC_HUB_LISTS_MOVE_UP";
		case HelpMoveDown: return "IDH_PUBLIC_HUB_LISTS_MOVE_DOWN";
		case HelpEdit: return "IDH_PUBLIC_HUB_LISTS_EDIT";
		case HelpRemove: return "IDH_PUBLIC_HUB_LISTS_REMOVE";
		}
		return nullptr;
	}
	void add(const QString& text) override {
		for(const auto& part : text.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
			insert(part);
		}
	}
	void edit(int row, const QString& text) override {
		ParamDialog dialog(this, editTitle(), editDescription(), text);
		if(dialog.exec() == QDialog::Accepted) {
			bool modified = false;
			for(const auto& part : dialog.value().split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
				if(!modified) {
					modify(row, part);
					modified = true;
				} else {
					insert(part, ++row);
				}
			}
		}
	}
};

} // namespace

void PublicHubsFrame::configure() {
	QStringList current;
	for(const auto& name : dcpp::FavoriteManager::getInstance()->getHubLists()) {
		current << qs(name);
	}
	HubListsDialog dialog(this, current);
	if(dialog.exec() == QDialog::Accepted) {
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::HUBLIST_SERVERS, ss(dialog.values().join(QLatin1Char(';'))));
		dcpp::SettingsManager::getInstance()->save();
		updateDropDown();
	}
}

void PublicHubsFrame::connectSelected() {
	const auto index = table->currentIndex();
	if(!index.isValid()) {
		return;
	}
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::NICK).empty()) {
		QMessageBox::critical(this, QStringLiteral(APPNAME), tr("Please enter a nickname in the settings dialog!"));
		return;
	}
	Q_EMIT openRequested({ index.sibling(index.row(), Address).data().toString() });
}

void PublicHubsFrame::addToFavorites() {
	const auto index = table->currentIndex();
	if(!index.isValid()) {
		return;
	}
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::NICK).empty()) {
		QMessageBox::critical(this, QStringLiteral(APPNAME), tr("Please enter a nickname in the settings dialog!"));
		return;
	}
	const auto* row = model->at(proxy->mapToSource(index).row());
	if(!row) {
		return;
	}
	dcpp::HubEntry entry(ss(row->name), ss(row->address), ss(row->description), std::to_string(row->users));
	dcpp::FavoriteManager::getInstance()->addFavorite(dcpp::FavoriteHubEntry(entry));
}

void PublicHubsFrame::contextMenu(const QPoint& position) {
	const auto index = table->indexAt(position);
	if(!index.isValid()) {
		return;
	}
	table->setCurrentIndex(index);
	QMenu menu(this);
	setMenuTitle(&menu, icon(), index.siblingAtColumn(0).data().toString());
	auto* connectAction = menu.addAction(tr("&Connect"), this, [this] { connectSelected(); });
	auto font = connectAction->font();
	font.setBold(true);
	connectAction->setFont(font);
	menu.addAction(resIcon("FavoriteHubs"), tr("Add To &Favorites"), this, [this] { addToFavorites(); });
	addCopyMenu(&menu, table);
	menu.exec(table->viewport()->mapToGlobal(position));
}

} // namespace nox
