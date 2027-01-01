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

#include "FavHubsFrame.h"

#include "Convert.h"
#include "Core.h"
#include "FavHubProperties.h"
#include "FavoriteEvents.h"
#include "MenuTitle.h"
#include "TableState.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <set>

#include <dcpp/core/version.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

const char* const FavHubsFrame::id = "FavHubs";

namespace {

const int serverRole = Qt::UserRole + 1;
const int groupRole = Qt::UserRole + 2;

/** The rows of the list as plain values, taken under the favorites lock. */
struct Row {
	QString server, name, description, nick, password, userDescription, group;
};

QVector<Row> currentRows() {
	QVector<Row> rows;
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto lock = favorites->lock();
	for(const auto* entry : favorites->getFavoriteHubs()) {
		Row row;
		row.server = qs(entry->getServer());
		row.name = qs(entry->getName());
		row.description = qs(entry->getHubDescription());
		row.nick = qs(entry->get(dcpp::HubSettings::Nick));
		row.password = QString(static_cast<qsizetype>(entry->getPassword().size()), QLatin1Char('*'));
		row.userDescription = qs(entry->get(dcpp::HubSettings::Description));
		row.group = qs(entry->getGroup());
		rows.push_back(row);
	}
	return rows;
}

bool isHeading(const QTreeWidgetItem* item) {
	return item && item->data(0, groupRole).isValid();
}

/** Draws the row of a group as a heading: its name in bold and a line from there to the end of the list. */
class HeadingDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
		QStyledItemDelegate::paint(painter, option, index);
		if(!index.data(groupRole).isValid()) {
			return;
		}
		QStyleOptionViewItem heading(option);
		initStyleOption(&heading, index);
		const int left = heading.rect.left() + heading.fontMetrics.horizontalAdvance(heading.text) + 12;
		const int right = heading.rect.right() - 4, middle = heading.rect.center().y();
		if(left < right) {
			auto color = heading.palette.color(QPalette::Text);
			color.setAlpha(90);
			painter->save();
			painter->setPen(color);
			const QRect line = QStyle::visualRect(heading.direction, heading.rect, QRect(left, middle, right - left + 1, 1));
			painter->drawLine(line.topLeft(), line.topRight());
			painter->restore();
		}
	}

protected:
	void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override {
		QStyledItemDelegate::initStyleOption(option, index);
		if(index.data(groupRole).isValid()) {
			// The row is disabled so that the keyboard passes over it; it does not look it.
			option->state |= QStyle::State_Enabled;
			option->font.setBold(true);
			option->fontMetrics = QFontMetrics(option->font);
		}
	}
};

bool checkNick(QWidget* parent) {
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::NICK).empty()) {
		QMessageBox::critical(parent, QStringLiteral(APPNAME), QObject::tr("Please enter a nickname in the settings dialog!"));
		return false;
	}
	return true;
}

} // namespace

FavHubsFrame::FavHubsFrame(FavoriteEvents* events, QWidget* parent) : Frame(QString::fromLatin1(id), parent) {
	setTitle(tr("Favorite Hubs"));
	setIcon(resIcon("FavoriteHubs"));
	setHelpId("IDH_FAVORITE_HUBS");

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	layout->setSpacing(4);
	hubs = new QTreeWidget(this);
	hubs->setAccessibleName(tr("Favorite Hubs"));
	hubs->setColumnCount(ColumnCount);
	hubs->setHeaderLabels({ tr("Status"), tr("Name"), tr("Description"), tr("Nick"), tr("Password"), tr("Server"),
		tr("User Description"), tr("Group") });
	hubs->setSelectionMode(QAbstractItemView::ExtendedSelection);
	// The groups are headings in one list, as in the older Windows program, so the icon of the status has its place in every row.
	hubs->setRootIsDecorated(false);
	hubs->setIndentation(0);
	hubs->setItemDelegate(new HeadingDelegate(hubs));
	hubs->setUniformRowHeights(true);
	hubs->setContextMenuPolicy(Qt::CustomContextMenu);
	hubs->installEventFilter(this);
	hubs->viewport()->installEventFilter(this);
	const int widths[ColumnCount] = { 25, 200, 290, 125, 100, 100, 125, 100 };
	for(int i = 0; i < ColumnCount; ++i) {
		hubs->header()->resizeSection(i, widths[i]);
	}
	auto* settings = dcpp::SettingsManager::getInstance();
	restoreColumns(hubs->header(), qs(settings->get(dcpp::SettingsManager::FAVHUBSFRAME_ORDER)),
		qs(settings->get(dcpp::SettingsManager::FAVHUBSFRAME_WIDTHS)));
	layout->addWidget(hubs, 1);

	auto* row = new QHBoxLayout();
	auto makeButton = [this, row](const QString& text, const char* help, auto slot) {
		auto* button = new QPushButton(text, this);
		setHelp(button, help);
		connect(button, &QPushButton::clicked, this, slot);
		row->addWidget(button);
		return button;
	};
	connectButton = makeButton(tr("&Connect"), "IDH_FAVORITE_HUBS_CONNECT", [this] { openSelected(); });
	makeButton(tr("&New..."), "IDH_FAVORITE_HUBS_NEW", [this] { add(); });
	propertiesButton = makeButton(tr("&Properties"), "IDH_FAVORITE_HUBS_PROPERTIES", [this] { properties(); });
	upButton = makeButton(tr("Move &Up"), "IDH_FAVORITE_HUBS_MOVE_UP", [this] { move(true); });
	downButton = makeButton(tr("Move &Down"), "IDH_FAVORITE_HUBS_MOVE_DOWN", [this] { move(false); });
	removeButton = makeButton(tr("&Remove"), "IDH_FAVORITE_HUBS_REMOVE", [this] { removeSelected(); });
	groupButton = makeButton(tr("&Move to group"), "IDH_FAVORITE_HUBS_GROUP", [this] {
		QMenu menu(this);
		fillGroupMenu(&menu);
		menu.exec(groupButton->mapToGlobal(QPoint(0, groupButton->height())));
	});
	makeButton(tr("Manage &groups"), "IDH_FAVORITE_HUBS_MANAGE_GROUPS", [this] { manageGroups(); });
	row->addStretch(1);
	layout->addLayout(row);

	fill();
	updateButtons();
	connect(hubs, &QTreeWidget::itemSelectionChanged, this, &FavHubsFrame::updateButtons);
	connect(hubs, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item) {
		if(item->data(0, serverRole).isValid()) {
			openSelected();
		}
	});
	connect(hubs, &QTreeWidget::customContextMenuRequested, this, &FavHubsFrame::contextMenu);
	connect(events, &FavoriteEvents::favoritesChanged, this, &FavHubsFrame::refresh);
	connect(events, &FavoriteEvents::hubStatusChanged, this, [this] { updateStatus(); });
}

FavHubsFrame::~FavHubsFrame() {
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::FAVHUBSFRAME_ORDER, ss(columnOrder(hubs->header())));
	settings->set(dcpp::SettingsManager::FAVHUBSFRAME_WIDTHS, ss(columnWidths(hubs->header())));
}

bool FavHubsFrame::eventFilter(QObject* watched, QEvent* event) {
	if(watched == hubs && event->type() == QEvent::KeyPress) {
		switch(static_cast<QKeyEvent*>(event)->key()) {
		case Qt::Key_Insert:
			add();
			return true;
		case Qt::Key_Delete:
			removeSelected();
			return true;
		case Qt::Key_Return:
		case Qt::Key_Enter:
			openSelected();
			return true;
		}
	}
	if(watched == hubs->viewport() && event->type() == QEvent::MouseButtonRelease) {
		// A click on the name of a group selects its hubs (with Ctrl, those too).
		auto* click = static_cast<QMouseEvent*>(event);
		if(click->button() == Qt::LeftButton && isHeading(hubs->itemAt(click->position().toPoint()))) {
			if(!(click->modifiers() & Qt::ControlModifier)) {
				hubs->clearSelection();
			}
			for(int i = hubs->indexOfTopLevelItem(hubs->itemAt(click->position().toPoint())) + 1; i < hubs->topLevelItemCount(); ++i) {
				if(isHeading(hubs->topLevelItem(i))) {
					break;
				}
				hubs->topLevelItem(i)->setSelected(true);
			}
		}
	}
	return Frame::eventFilter(watched, event);
}

QStringList FavHubsFrame::groupNames() const {
	std::set<QString, bool (*)(const QString&, const QString&)> sorted(
		[](const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
	for(const auto& group : dcpp::FavoriteManager::getInstance()->getFavHubGroups()) {
		sorted.insert(qs(group.first));
	}
	QStringList groups(sorted.begin(), sorted.end());
	// The default group goes first (otherwise the hubs without a group would not show up).
	groups.prepend(QString());
	return groups;
}

void FavHubsFrame::fill() {
	hubs->clear();
	const auto rows = currentRows();
	const auto groups = groupNames();
	// The hubs without a group come first, the others under the name of their group. A group without hubs is not shown.
	for(const auto& group : groups) {
		bool headed = group.isEmpty();
		for(const auto& row : rows) {
			// The group of a hub may be gone.
			if((groups.contains(row.group) ? row.group : QString()) != group) {
				continue;
			}
			if(!headed) {
				auto* heading = new QTreeWidgetItem(hubs, { group });
				heading->setData(0, groupRole, group);
				heading->setFlags(Qt::NoItemFlags);
				heading->setFirstColumnSpanned(true);
				headed = true;
			}
			auto* item = new QTreeWidgetItem(hubs);
			item->setData(0, serverRole, row.server);
			item->setText(Name, row.name);
			item->setText(Description, row.description);
			item->setText(Nick, row.nick);
			item->setText(Password, row.password);
			item->setText(Server, row.server);
			item->setText(UserDescription, row.userDescription);
			item->setText(Group, row.group);
		}
	}
	updateStatus();
}

void FavHubsFrame::refresh() {
	// Only the changes are shown again; what was chosen stays chosen, and the list keeps its place.
	const auto selected = selectedServers(), before = servers();
	const int scroll = hubs->verticalScrollBar()->value();
	hubs->setUpdatesEnabled(false);
	fill();
	reselect(selected);
	hubs->verticalScrollBar()->setValue(scroll);
	// A hub that was added comes into view.
	QTreeWidgetItem* added = nullptr;
	for(QTreeWidgetItemIterator it(hubs); *it; ++it) {
		if(!isHeading(*it) && !before.contains((*it)->data(0, serverRole).toString())) {
			added = *it;
		}
	}
	if(added) {
		hubs->scrollToItem(added);
	}
	hubs->setUpdatesEnabled(true);
}

void FavHubsFrame::reselect(const QStringList& selected) {
	QTreeWidgetItemIterator it(hubs);
	while(*it) {
		if(selected.contains((*it)->data(0, serverRole).toString())) {
			(*it)->setSelected(true);
		}
		++it;
	}
}

void FavHubsFrame::updateStatus() {
	// Only the status column changes; rebuilding the list would lose the selection every time any hub connects,
	// disconnects or fails a reconnect attempt.
	QTreeWidgetItemIterator it(hubs);
	while(*it) {
		const auto server = (*it)->data(0, serverRole).toString();
		if(!server.isEmpty()) {
			const auto status = hubStatus(server);
			(*it)->setText(Status, QString());
			(*it)->setIcon(Status, status.icon);
			(*it)->setToolTip(Status, status.text);
		}
		++it;
	}
}

void FavHubsFrame::updateButtons() {
	const int selected = static_cast<int>(selectedServers().size());
	connectButton->setEnabled(selected > 0);
	propertiesButton->setEnabled(selected == 1);
	upButton->setEnabled(selected > 0);
	downButton->setEnabled(selected > 0);
	removeButton->setEnabled(selected > 0);
	groupButton->setEnabled(selected > 0);
}

QStringList FavHubsFrame::selectedServers() const {
	QStringList result;
	QTreeWidgetItemIterator it(hubs, QTreeWidgetItemIterator::Selected);
	while(*it) {
		const auto server = (*it)->data(0, serverRole).toString();
		if(!server.isEmpty()) {
			result << server;
		}
		++it;
	}
	return result;
}

QStringList FavHubsFrame::servers() const {
	QStringList result;
	QTreeWidgetItemIterator it(hubs);
	while(*it) {
		const auto server = (*it)->data(0, serverRole).toString();
		if(!server.isEmpty()) {
			result << server;
		}
		++it;
	}
	return result;
}

void FavHubsFrame::openSelected() {
	const auto selected = selectedServers();
	if(selected.isEmpty() || !checkNick(this)) {
		return;
	}
	Q_EMIT openRequested(selected);
}

void FavHubsFrame::add() {
	dcpp::FavoriteHubEntry entry;
	auto* favorites = dcpp::FavoriteManager::getInstance();
	while(true) {
		FavHubProperties dialog(this, &entry);
		if(dialog.exec() != QDialog::Accepted) {
			break;
		}
		if(favorites->isFavoriteHub(entry.getServer())) {
			QMessageBox::warning(this, QStringLiteral(APPNAME), tr("Hub already exists as a favorite"));
		} else {
			favorites->addFavorite(entry);
			break;
		}
	}
}

void FavHubsFrame::properties() {
	const auto selected = selectedServers();
	if(selected.size() != 1) {
		return;
	}
	auto* entry = dcpp::FavoriteManager::getInstance()->getFavoriteHubEntry(ss(selected.front()));
	if(!entry) {
		return;
	}
	FavHubProperties dialog(this, entry);
	if(dialog.exec() == QDialog::Accepted) {
		refresh();
	}
}

void FavHubsFrame::move(bool up) {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto& all = favorites->getFavoriteHubs();
	if(all.size() <= 1) {
		return;
	}
	const auto selected = selectedServers();
	if(selected.isEmpty()) {
		return;
	}
	auto isSelected = [&](const dcpp::FavoriteHubEntry* hub) { return selected.contains(qs(hub->getServer())); };

	// The same moves as the Windows list: a hub swaps places with the one before (or after) it in its own group;
	// at the end of its group it moves to the group next to it.
	auto copy = all;
	if(!up) {
		std::reverse(copy.begin(), copy.end());
	}
	std::vector<dcpp::FavoriteHubEntry*> moved;
	for(auto i = copy.begin(); i != copy.end(); ++i) {
		if(!isSelected(*i) || std::find(moved.begin(), moved.end(), *i) != moved.end()) {
			continue;
		}
		const auto group = (*i)->getGroup();
		for(auto j = i;;) {
			if(j == copy.begin()) {
				// Could not move within the same group: change the group.
				auto groups = groupNames();
				if(!up) {
					std::reverse(groups.begin(), groups.end());
				}
				const int at = static_cast<int>(groups.indexOf(qs(group)));
				if(at > 0) {
					auto* hub = *i;
					hub->setGroup(ss(groups[at - 1]));
					i = copy.erase(i);
					copy.push_back(hub);
					moved.push_back(hub);
				}
				break;
			}
			if((*--j)->getGroup() == group) {
				std::swap(*i, *j);
				break;
			}
		}
	}
	if(!up) {
		std::reverse(copy.begin(), copy.end());
	}
	// Under the favorites lock: share lookups iterate the list on network threads.
	favorites->reorderFavorites(copy);
	favorites->save();
	refresh();
}

void FavHubsFrame::removeSelected() {
	const auto selected = selectedServers();
	if(selected.isEmpty()) {
		return;
	}
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_HUB_REMOVAL) &&
		QMessageBox::question(this, QStringLiteral(APPNAME), tr("Really remove?")) != QMessageBox::Yes) {
		return;
	}
	auto* favorites = dcpp::FavoriteManager::getInstance();
	for(const auto& server : selected) {
		if(auto* entry = favorites->getFavoriteHubEntry(ss(server))) {
			favorites->removeFavorite(entry);
		}
	}
}

void FavHubsFrame::moveToGroup(const QString& group) {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	for(const auto& server : selectedServers()) {
		if(auto* entry = favorites->getFavoriteHubEntry(ss(server))) {
			favorites->editFavorite(entry, [&group](dcpp::FavoriteHubEntry& e) { e.setGroup(ss(group)); });
		}
	}
	favorites->save();
	refresh();
}

void FavHubsFrame::manageGroups() {
	FavHubGroupsDialog(this).exec();
	refresh();
}

void FavHubsFrame::fillGroupMenu(QMenu* menu) {
	for(const auto& group : groupNames()) {
		menu->addAction(group.isEmpty() ? tr("Default group") : group, this, [this, group] { moveToGroup(group); });
	}
}

void FavHubsFrame::contextMenu(const QPoint& position) {
	const int selected = static_cast<int>(selectedServers().size());
	QMenu menu(this);
	setMenuTitle(&menu, icon(), selected == 0 ? title() : selected == 1 ? hubs->currentItem()->text(Name) : tr("%1 hubs").arg(selected));
	auto* connectAction = menu.addAction(tr("&Connect"), this, [this] { openSelected(); });
	connectAction->setEnabled(selected > 0);
	auto font = connectAction->font();
	font.setBold(true);
	connectAction->setFont(font);
	menu.addSeparator();
	menu.addAction(tr("&New..."), this, [this] { add(); });
	menu.addAction(tr("&Properties"), this, [this] { properties(); })->setEnabled(selected == 1);
	menu.addAction(tr("Move &Up"), this, [this] { move(true); })->setEnabled(selected > 0);
	menu.addAction(tr("Move &Down"), this, [this] { move(false); })->setEnabled(selected > 0);
	menu.addSeparator();
	menu.addAction(tr("&Remove"), this, [this] { removeSelected(); })->setEnabled(selected > 0);
	menu.addSeparator();
	if(selected > 0) {
		fillGroupMenu(menu.addMenu(tr("&Move to group")));
	} else {
		menu.addAction(tr("&Move to group"))->setEnabled(false);
	}
	menu.addAction(tr("Manage &groups"), this, [this] { manageGroups(); });
	addCopyMenu(&menu, hubs);
	menu.exec(hubs->viewport()->mapToGlobal(position));
}

} // namespace nox
