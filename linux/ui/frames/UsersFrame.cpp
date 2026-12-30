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

#include "UsersFrame.h"

#include "Core.h"
#include "Convert.h"
#include "EmptyTextTree.h"
#include "ListFilter.h"
#include "MenuTitle.h"
#include "TableState.h"
#include "UserActions.h"
#include "UserMenu.h"
#include "UserStyle.h"
#include "WorkQueue.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <algorithm>
#include <functional>
#include <vector>

#include <QAbstractTableModel>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMetaObject>
#include <QPainter>
#include <QScrollBar>
#include <QSet>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QTreeView>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <dcpp/core/version.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/favorites/FavoriteManagerListener.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/hub/ClientManagerListener.h>
#include <dcpp/queue/QueueItem.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/queue/QueueManagerListener.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/transfer/upload/UploadManagerListener.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

const char* const UsersFrame::id = "Users";

namespace {

// The context of the texts below.
class Words {
	Q_DECLARE_TR_FUNCTIONS(UsersFrame)
};

enum Column { Favorite, Slot, Nick, Client, Version, Protocol, Hubs, Seen, Description, Cid, ColumnCount };

const int SortRole = Qt::UserRole + 10;
const int KindRole = Qt::UserRole + 20;
const int LineRole = Qt::UserRole + 21;

/** A color of the core (0x00BBGGRR) as 0xRRGGBB; -1 stays -1. */
int rgbOf(int colorRef) {
	return colorRef < 0 ? -1 : ((colorRef & 0xff) << 16) | (colorRef & 0xff00) | ((colorRef >> 16) & 0xff);
}

/** The color `foreground` has over `background` at a share of it (win32/util/ColorUtil::blend). */
QColor blend(const QColor& foreground, const QColor& background, int foregroundPercent) {
	const auto mix = [foregroundPercent](int a, int b) { return (a * foregroundPercent + b * (100 - foregroundPercent)) / 100; };
	return QColor(mix(foreground.red(), background.red()), mix(foreground.green(), background.green()),
		mix(foreground.blue(), background.blue()));
}

} // namespace

/** A user of the list: the texts of the columns and what the icons and the style of the row go by. */
struct UsersEntry {
	explicit UsersEntry(const dcpp::UserPtr& user) : user(user), cid(qs(user->getCID().toBase32())), isNMDC(user->isNMDC()), isOnline(user->isOnline()) {
		ver = app = ss(Words::tr("Unknown"));
		update(false);
	}

	/** Reads what the core knows. `visible` is false while the row is not in the list: then only what the icons, the
	 * style and the filters need is read. */
	void update(bool visible);

	dcpp::UserPtr user;
	QString cid;
	QString columns[ColumnCount];
	bool isFavorite = false, grantSlot = false;
	bool isUnknown = false, isBot = false, isNMDC, isOnline;
	std::string app, ver;
	/** The hub the user is in (the first of them), and the favorite user's hub. */
	QString hub;
	QString favoriteHub;
	int textColor = -1, bgColor = -1;
	QString font;
};

void UsersEntry::update(bool visible) {
	auto* clients = dcpp::ClientManager::getInstance();
	const auto identities = clients->getIdentities(user);

	if(!identities.empty()) {
		const auto& identity = identities.front();
		if(identity.isBot() || identity.isHub() || identity.isHidden()) {
			isBot = true;
		}

		const auto application = identity.getApplication();
		if(application.empty() && !isBot) {
			isUnknown = true;
		} else {
			isUnknown = false;
			const auto space = application.find(' ');
			app = application.substr(0, space);
			if(app == "++") {
				// ++ is DC++, which reads better in the list
				app = "DC++";
			}
			ver = application.substr(space + 1);
		}

		columns[Client] = app.empty() ? Words::tr("Bot") : qs(app);
		columns[Version] = ver.empty() ? Words::tr("Bot") : qs(ver);
		columns[Protocol] = isNMDC ? Words::tr("NMDC") : Words::tr("ADC");

		const auto style = dcpp::UserMatchManager::getInstance()->resolveStyle(identity.getStyle());
		textColor = rgbOf(style.textColor);
		bgColor = rgbOf(style.bgColor);
		font = qs(style.font);
	}

	isOnline = user->isOnline();
	const auto urls = clients->getHubUrls(user->getCID());
	hub = urls.empty() ? QString() : qs(urls.front());
	const auto hubNames = [&] {
		const auto names = clients->getHubNames(user->getCID());
		return names.empty() ? QString() : qs(dcpp::Text::toDisplayName(dcpp::Util::toString(names)));
	};
	const auto favorite = dcpp::FavoriteManager::getInstance()->getFavoriteUser(user);
	if(favorite) {
		isFavorite = true;
		grantSlot = favorite->isSet(dcpp::FavoriteUser::FLAG_GRANTSLOT);
		favoriteHub = qs(favorite->getUrl());
		columns[Nick] = qs(dcpp::Text::toDisplayName(favorite->getNick()));
		if(!visible) {
			return;
		}
		columns[Description] = qs(favorite->getDescription());
		columns[Seen] = isOnline ? Words::tr("Online") : favorite->getLastSeen() > 0 ?
			qs(dcpp::Util::formatTime("%Y-%m-%d %H:%M", favorite->getLastSeen())) : Words::tr("Offline");
		columns[Hubs] = isOnline ? hubNames() : qs(favorite->getUrl());
	} else {
		isFavorite = false;
		grantSlot = false;
		favoriteHub.clear();
		const auto nicks = clients->getNicks(user->getCID());
		columns[Nick] = qs(dcpp::Text::toDisplayName(dcpp::Util::toString(nicks)));
		if(!visible) {
			return;
		}
		columns[Description].clear();
		if(isOnline) {
			columns[Seen] = Words::tr("Online");
			columns[Hubs] = hubNames();
		} else {
			columns[Seen] = Words::tr("Offline");
			columns[Hubs].clear();
		}
	}
	columns[Cid] = cid;
}

/** The users that are in the list. */
class UsersModel : public QAbstractTableModel {
public:
	explicit UsersModel(QObject* parent) : QAbstractTableModel(parent) { }

	int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : static_cast<int>(rows.size()); }
	int columnCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : ColumnCount; }

	QVariant headerData(int section, Qt::Orientation orientation, int role) const override {
		if(orientation != Qt::Horizontal || role != Qt::DisplayRole) {
			return QVariant();
		}
		switch(section) {
		case Favorite: return Words::tr("Favorite");
		case Slot: return Words::tr("Auto grant slot");
		case Nick: return Words::tr("Nick");
		case Client: return Words::tr("Client");
		case Version: return Words::tr("Version");
		case Protocol: return Words::tr("Protocol");
		case Hubs: return Words::tr("Hub(s)");
		case Seen: return Words::tr("Status / Time last seen");
		case Description: return Words::tr("Description");
		case Cid: return Words::tr("CID");
		}
		return QVariant();
	}

	QVariant data(const QModelIndex& index, int role) const override {
		if(!index.isValid() || index.row() >= rows.size()) {
			return QVariant();
		}
		const auto& entry = *rows[index.row()];
		const int column = index.column();
		switch(role) {
		case Qt::DisplayRole:
			return column == Favorite || column == Slot ? QString() : entry.columns[column];
		case SortRole:
			if(column == Favorite) {
				return entry.isFavorite ? 1 : 0;
			}
			if(column == Slot) {
				return entry.grantSlot ? 1 : 0;
			}
			return entry.columns[column];
		case Qt::DecorationRole:
			switch(column) {
			case Favorite: return resIcon(entry.isFavorite ? "FavoriteUserOn" : "FavoriteUserOff");
			case Slot: return resIcon(entry.grantSlot ? "BallGreen" : "BallRed");
			case Client:
				if(entry.isOnline || !entry.isFavorite) {
					return resIcon(entry.isUnknown ? "WhatsThis" : entry.isBot ? "UserBot" : "DCPlusPlus");
				}
				break;
			case Protocol:
				if(entry.isOnline || !entry.isFavorite) {
					return resIcon(entry.isNMDC ? "Warning" : "Trusted");
				}
				break;
			}
			break;
		case Qt::AccessibleTextRole:
			if(column == Favorite) {
				return entry.isFavorite ? Words::tr("Favorite") : Words::tr("Not a favorite");
			}
			if(column == Slot) {
				return entry.grantSlot ? Words::tr("Slot granted") : Words::tr("No slot granted");
			}
			return entry.columns[column];
		case Qt::FontRole:
			if(!entry.font.isEmpty()) {
				return fontOfSetting(entry.font);
			}
			break;
		case Qt::ForegroundRole:
			if(entry.textColor >= 0) {
				return QColor::fromRgb(static_cast<QRgb>(entry.textColor));
			}
			break;
		case Qt::BackgroundRole:
			if(entry.bgColor >= 0) {
				return QColor::fromRgb(static_cast<QRgb>(entry.bgColor));
			}
			break;
		}
		return QVariant();
	}

	UsersEntry* entryAt(int row) const { return row >= 0 && row < rows.size() ? rows[row] : nullptr; }
	int rowOf(const UsersEntry* entry) const { return static_cast<int>(rows.indexOf(const_cast<UsersEntry*>(entry))); }

	/** Replaces all the rows. */
	void setRows(const QVector<UsersEntry*>& entries) {
		beginResetModel();
		rows = entries;
		endResetModel();
	}
	void insert(UsersEntry* entry) {
		beginInsertRows(QModelIndex(), static_cast<int>(rows.size()), static_cast<int>(rows.size()));
		rows.push_back(entry);
		endInsertRows();
	}
	void remove(const UsersEntry* entry) {
		const int row = rowOf(entry);
		if(row >= 0) {
			beginRemoveRows(QModelIndex(), row, row);
			rows.removeAt(row);
			endRemoveRows();
		}
	}
	void changed(const UsersEntry* entry) {
		const int row = rowOf(entry);
		if(row >= 0) {
			Q_EMIT dataChanged(index(row, 0), index(row, ColumnCount - 1));
		}
	}

private:
	QVector<UsersEntry*> rows;
};

namespace {

/** What the list of details paints itself: the headings in a style of their own, the labels quieter than what they label. */
class InfoDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
		// The kind of the line is kept with the first column.
		const auto kind = static_cast<userdetails::Line::Kind>(index.siblingAtColumn(0).data(KindRole).toInt());
		const bool selected = option.state & QStyle::State_Selected;
		const auto text = option.palette.color(QPalette::Text);
		const auto base = option.palette.color(QPalette::Base);

		if(kind == userdetails::Line::Section || kind == userdetails::Line::Subheading) {
			const bool section = kind == userdetails::Line::Section;
			painter->save();
			// From the edge of the list, which is where the text begins.
			QRect row = option.rect;
			if(option.direction == Qt::RightToLeft) {
				row.setRight(painter->device()->width() - 1);
			} else {
				row.setLeft(0);
			}
			const auto background = selected ? option.palette.color(QPalette::Highlight) : section ? blend(text, base, 9) : base;
			painter->fillRect(row, background);
			if(section) {
				painter->setPen(blend(text, base, 24));
				painter->drawLine(row.left(), row.bottom(), row.right(), row.bottom());
			}
			QFont heading = option.font;
			heading.setBold(true);
			painter->setFont(heading);
			painter->setPen(selected ? option.palette.color(QPalette::HighlightedText) : text);
			const QRect textRect = row.adjusted(6, 0, -6, 0);
			painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
				QFontMetrics(heading).elidedText(index.data().toString(), Qt::ElideRight, textRect.width()));
			painter->restore();
			return;
		}

		QStyleOptionViewItem opt = option;
		initStyleOption(&opt, index);
		if(!selected) {
			// Labels are quieter than what they label; of a feature it is what the code means that is.
			const bool quiet = (index.column() == 0) == (kind != userdetails::Line::Feature);
			opt.palette.setColor(QPalette::Text, quiet ? blend(text, base, 62) : text);
		}
		const QWidget* widget = option.widget;
		(widget ? widget->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);
	}
};

} // namespace

/** The list of details: what it says when it is empty, and what a window needs to know of its keys and its size. */
class InfoTree : public EmptyTextTree {
public:
	using EmptyTextTree::EmptyTextTree;

	std::function<void ()> resized;
	std::function<void (bool all)> copyRequested;
	std::function<void (const QPoint&)> menuRequested;

protected:
	void resizeEvent(QResizeEvent* event) override {
		QTreeWidget::resizeEvent(event);
		if(resized) {
			resized();
		}
	}
	void keyPressEvent(QKeyEvent* event) override {
		if(event->matches(QKeySequence::Copy)) {
			if(copyRequested) {
				copyRequested(selectedItems().isEmpty());
			}
			event->accept();
			return;
		}
		QTreeWidget::keyPressEvent(event);
	}
	void contextMenuEvent(QContextMenuEvent* event) override {
		if(menuRequested && topLevelItemCount() > 0) {
			menuRequested(event->globalPos());
			event->accept();
		}
	}
};

struct UsersFrame::Data {
	/** Every user that is worth knowing: online, a favorite, or with something queued or waiting; the list shows those of them
	 * that pass the filters. */
	QHash<QString, std::shared_ptr<UsersEntry>> entries;
};

/** The core's side. Its calls come from the core's threads and only hand the user over. */
class UsersFrame::Listener : public dcpp::FavoriteManagerListener, public dcpp::ClientManagerListener,
	public dcpp::UploadManagerListener, public dcpp::QueueManagerListener
{
public:
	explicit Listener(UsersFrame* owner) : owner(owner) {
		dcpp::FavoriteManager::getInstance()->addListener(this);
		dcpp::ClientManager::getInstance()->addListener(this);
		dcpp::UploadManager::getInstance()->addListener(this);
		dcpp::QueueManager::getInstance()->addListener(this);
	}
	~Listener() override {
		dcpp::FavoriteManager::getInstance()->removeListener(this);
		dcpp::ClientManager::getInstance()->removeListener(this);
		dcpp::UploadManager::getInstance()->removeListener(this);
		dcpp::QueueManager::getInstance()->removeListener(this);
	}

private:
	void add(const dcpp::UserPtr& user) {
		owner->queue->addLast('+' + user->getCID().toBase32(), [owner = owner, user] { owner->addUser(user); });
	}
	void update(const dcpp::UserPtr& user) {
		owner->queue->addLast(user->getCID().toBase32(), [owner = owner, user] { owner->updateUser(user); });
	}

	void on(dcpp::FavoriteManagerListener::UserAdded, const dcpp::FavoriteUser& user) noexcept override { add(const_cast<dcpp::FavoriteUser&>(user).getUser()); }
	void on(dcpp::FavoriteManagerListener::UserUpdated, const dcpp::FavoriteUser& user) noexcept override { update(const_cast<dcpp::FavoriteUser&>(user).getUser()); }
	void on(dcpp::FavoriteManagerListener::UserRemoved, const dcpp::FavoriteUser& user) noexcept override { update(const_cast<dcpp::FavoriteUser&>(user).getUser()); }
	void on(dcpp::FavoriteManagerListener::StatusChanged, const dcpp::UserPtr& user) noexcept override { update(user); }

	void on(dcpp::ClientManagerListener::UserConnected, const dcpp::UserPtr& user) noexcept override { add(user); }
	void on(dcpp::ClientManagerListener::UserUpdated, const dcpp::OnlineUser& user) noexcept override {
		// The user, not the OnlineUser: the hub may delete that before the window gets to it.
		update(user.getUser());
	}
	void on(dcpp::ClientManagerListener::UserDisconnected, const dcpp::UserPtr& user) noexcept override { update(user); }

	void on(dcpp::UploadManagerListener::WaitingAddFile, const dcpp::HintedUser& user, const std::string&) noexcept override { add(user); }
	void on(dcpp::UploadManagerListener::WaitingRemoveUser, const dcpp::HintedUser& user) noexcept override { update(user); }

	void on(dcpp::QueueManagerListener::Added, dcpp::QueueItem* item) noexcept override {
		for(auto& source: item->getSources()) {
			add(source.getUser().user);
		}
	}
	void on(dcpp::QueueManagerListener::SourcesUpdated, dcpp::QueueItem* item) noexcept override {
		for(auto& source: item->getSources()) {
			update(source.getUser().user);
		}
	}
	void on(dcpp::QueueManagerListener::Removed, dcpp::QueueItem* item) noexcept override {
		for(auto& source: item->getSources()) {
			update(source.getUser().user);
		}
	}

	UsersFrame* owner;
};

UsersFrame::UsersFrame(QWidget* parent) : Frame(QString::fromLatin1(id), parent), data(new Data) {
	setTitle(tr("Users"));
	setIcon(resIcon("Users"));
	setHelpId("IDH_USERS");
	auto* settings = dcpp::SettingsManager::getInstance();

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	layout->setSpacing(4);
	splitter = new QSplitter(Qt::Horizontal, this);
	layout->addWidget(splitter, 1);

	model = new UsersModel(this);
	proxy = new QSortFilterProxyModel(this);
	proxy->setSourceModel(model);
	proxy->setSortRole(SortRole);
	proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
	table = new QTreeView(splitter);
	table->setAccessibleName(tr("Users"));
	table->setObjectName(QStringLiteral("users"));
	table->setModel(proxy);
	table->setRootIsDecorated(false);
	table->setUniformRowHeights(true);
	table->setSortingEnabled(true);
	table->setSelectionMode(QAbstractItemView::ExtendedSelection);
	table->setSelectionBehavior(QAbstractItemView::SelectRows);
	table->setContextMenuPolicy(Qt::CustomContextMenu);
	table->setItemsExpandable(false);
	table->setAllColumnsShowFocus(true);
	const int widths[ColumnCount] = { 25, 25, 125, 60, 60, 60, 300, 150, 200, 300 };
	for(int i = 0; i < ColumnCount; ++i) {
		table->header()->resizeSection(i, widths[i]);
	}
	restoreColumns(table->header(), qs(settings->get(dcpp::SettingsManager::USERSFRAME_ORDER)), qs(settings->get(dcpp::SettingsManager::USERSFRAME_WIDTHS)));
	settings->setDefault(dcpp::SettingsManager::USERSFRAME_SORT, tableSortSetting(Nick, true));
	restoreSort(table, settings->get(dcpp::SettingsManager::USERSFRAME_SORT));
	table->installEventFilter(this);

	// The user information beside the list: a list rather than a text, so that its rows can be selected and copied, and
	// the headings are drawn in a style of their own.
	auto* group = new GroupBox(tr("User information"), splitter);
	setHelp(group, "IDH_USERS_DETAILS");
	auto* groupLayout = new QVBoxLayout(group);
	info = new InfoTree(group);
	info->setObjectName(QStringLiteral("userInfo"));
	info->setAccessibleName(tr("User information"));
	info->setColumnCount(2);
	info->setHeaderHidden(true);
	info->setRootIsDecorated(false);
	info->setItemsExpandable(false);
	info->setUniformRowHeights(true);
	info->setAllColumnsShowFocus(true);
	info->setSelectionMode(QAbstractItemView::ExtendedSelection);
	info->setSelectionBehavior(QAbstractItemView::SelectRows);
	info->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	info->header()->setSectionResizeMode(QHeaderView::Fixed);
	info->header()->setStretchLastSection(false);
	// (The least width of a column follows the widest character of the font otherwise, and the values end under the scroll bar.)
	info->header()->setMinimumSectionSize(20);
	info->setItemDelegate(new InfoDelegate(info));
	setHelp(info, "IDH_USERS_DETAILS");
	// Not from the resize itself: that can come from inside the list (new rows show or hide its scroll bar), and filling
	// the list then deletes the rows that it, or fillInfo, is still working with.
	layoutTimer = new QTimer(this);
	layoutTimer->setSingleShot(true);
	layoutTimer->setInterval(0);
	connect(layoutTimer, &QTimer::timeout, this, &UsersFrame::layoutInfo);
	info->resized = [this] { layoutTimer->start(); };
	info->copyRequested = [this](bool all) { copyInfo(all); };
	info->menuRequested = [this](const QPoint& at) { infoMenu(at); };
	infoEmpty = tr("Select a user to see their details");
	info->setEmptyText(infoEmpty);
	groupLayout->addWidget(info);

	splitter->addWidget(table);
	splitter->addWidget(group);
	splitter->setStretchFactor(0, 1);
	splitter->setStretchFactor(1, 0);
	splitter->setChildrenCollapsible(false);
	const double fraction = std::clamp(static_cast<double>(settings->get(dcpp::SettingsManager::USERS_PANED_POS)), 0.1, 0.9);
	splitter->setSizes({ static_cast<int>(fraction * 1000), static_cast<int>((1 - fraction) * 1000) });

	// The filter: the text, the column and the way it is matched, and what kind of users to show.
	{
		auto* row = new QHBoxLayout();
		QStringList columns;
		QVector<bool> numerical;
		for(int i = 0; i < ColumnCount; ++i) {
			columns << model->headerData(i, Qt::Horizontal, Qt::DisplayRole).toString();
			numerical << false;
		}
		row->addWidget(new QLabel(tr("Filter:"), this));
		filter = new ListFilter(columns, numerical, this);
		filter->setPlaceholder(tr("Filter users"));
		setHelp(filter->textBox(), "IDH_USERS_FILTER");
		row->addWidget(filter, 1);
		const auto addBox = [this, row, settings](const char* name, const QString& text, dcpp::SettingsManager::BoolSetting setting, const char* help) {
			auto* box = new QCheckBox(text, this);
			box->setObjectName(QString::fromLatin1(name));
			setHelp(box, help);
			box->setChecked(settings->get(setting, true));
			connect(box, &QCheckBox::clicked, this, [this, setting, box] {
				dcpp::SettingsManager::getInstance()->set(setting, box->isChecked());
				updateList();
			});
			row->addWidget(box);
			return box;
		};
		onlineBox = addBox("online", tr("Online"), dcpp::SettingsManager::USERS_FILTER_ONLINE, "IDH_USERS_FILTER_ONLINE");
		favoriteBox = addBox("favorite", tr("Favorite"), dcpp::SettingsManager::USERS_FILTER_FAVORITE, "IDH_USERS_FILTER_FAVORITE");
		queueBox = addBox("queue", tr("Pending download"), dcpp::SettingsManager::USERS_FILTER_QUEUE, "IDH_USERS_FILTER_QUEUE");
		waitingBox = addBox("waiting", tr("Pending upload"), dcpp::SettingsManager::USERS_FILTER_WAITING, "IDH_USERS_FILTER_WAITING");
		layout->addLayout(row);
		connect(filter, &ListFilter::changed, this, &UsersFrame::updateList);
		new QShortcut(QKeySequence(Qt::ALT | Qt::Key_I), this, [this] { filter->textBox()->setFocus(); });
	}

	connect(table, &QTreeView::customContextMenuRequested, this, &UsersFrame::contextMenu);
	connect(table, &QTreeView::clicked, this, &UsersFrame::clicked);
	connect(table, &QTreeView::doubleClicked, this, [this](const QModelIndex& index) {
		const int column = proxy->mapToSource(index).column();
		if(column == Favorite || column == Slot) {
			return;
		}
		for(auto* entry: selectedEntries()) {
			useractions::getList(entry->cid, QString(), false);
		}
	});

	{
		auto* clients = dcpp::ClientManager::getInstance();
		std::vector<dcpp::UserPtr> everyone;
		{
			auto lock = clients->lock();
			for(const auto& i: clients->getUsers()) {
				everyone.push_back(i.second);
			}
		}
		for(const auto& user: everyone) {
			if(show(user, true)) {
				const auto entry = std::make_shared<UsersEntry>(user);
				data->entries.insert(entry->cid, entry);
			}
		}
	}
	queue = new WorkQueue(this);
	listener = std::make_unique<Listener>(this);
	updateList();

	timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &UsersFrame::refreshDetails);
	timer->start(500);
}

UsersFrame::~UsersFrame() {
	// Nothing more is told to the window once it goes.
	listener.reset();
	saveState();
}

void UsersFrame::saveState() {
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto sizes = splitter->sizes();
	if(sizes.size() == 2 && sizes[0] + sizes[1] > 0 && info->width() > 0) {
		settings->set(dcpp::SettingsManager::USERS_PANED_POS, static_cast<float>(sizes[0]) / static_cast<float>(sizes[0] + sizes[1]));
	}
	settings->set(dcpp::SettingsManager::USERSFRAME_ORDER, ss(columnOrder(table->header())));
	settings->set(dcpp::SettingsManager::USERSFRAME_WIDTHS, ss(columnWidths(table->header())));
	settings->set(dcpp::SettingsManager::USERSFRAME_SORT, sortSetting(table));
}

QTreeWidget* UsersFrame::details() const {
	return info;
}

QCheckBox* UsersFrame::filterBox(const QString& name) const {
	return name == QLatin1String("online") ? onlineBox : name == QLatin1String("favorite") ? favoriteBox :
		name == QLatin1String("queue") ? queueBox : name == QLatin1String("waiting") ? waitingBox : nullptr;
}

int UsersFrame::userCount() const {
	return proxy->rowCount();
}

QString UsersFrame::cidAt(int row) const {
	const auto* entry = model->entryAt(proxy->mapToSource(proxy->index(row, 0)).row());
	return entry ? entry->cid : QString();
}

QString UsersFrame::cellText(int row, int column) const {
	const auto* entry = model->entryAt(proxy->mapToSource(proxy->index(row, 0)).row());
	return entry && column >= 0 && column < ColumnCount ? entry->columns[column] : QString();
}

bool UsersFrame::selectUser(const QString& cid) {
	for(int row = 0; row < proxy->rowCount(); ++row) {
		const auto* entry = model->entryAt(proxy->mapToSource(proxy->index(row, 0)).row());
		if(entry && entry->cid == cid) {
			table->selectionModel()->setCurrentIndex(proxy->index(row, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
			return true;
		}
	}
	return false;
}

QVector<UsersEntry*> UsersFrame::selectedEntries() const {
	QVector<UsersEntry*> result;
	for(const auto& index: table->selectionModel()->selectedRows()) {
		if(auto* entry = model->entryAt(proxy->mapToSource(index).row())) {
			result.push_back(entry);
		}
	}
	return result;
}

bool UsersFrame::show(const UserPtr& user, bool any) const {
	auto* settings = dcpp::SettingsManager::getInstance();
	const bool favorite = dcpp::FavoriteManager::getInstance()->isFavoriteUser(user);
	const bool waiting = dcpp::UploadManager::getInstance()->isWaiting(user);
	const bool queued = dcpp::QueueManager::getInstance()->getQueued(user).first > 0;
	if(any && (user->isOnline() || favorite || waiting || queued)) {
		return true;
	}
	if(settings->get(dcpp::SettingsManager::USERS_FILTER_ONLINE) && !user->isOnline()) {
		return false;
	}
	if(settings->get(dcpp::SettingsManager::USERS_FILTER_FAVORITE) && !favorite) {
		return false;
	}
	if(settings->get(dcpp::SettingsManager::USERS_FILTER_WAITING) && !waiting) {
		return false;
	}
	if(settings->get(dcpp::SettingsManager::USERS_FILTER_QUEUE) && !queued) {
		return false;
	}
	return true;
}

bool UsersFrame::matches(UsersEntry& entry) {
	if(!show(entry.user, false)) {
		return false;
	}
	if(filter->isEmpty()) {
		return true;
	}
	// The texts of the columns are those of what the list shows, so they are read first.
	entry.update(true);
	return filter->match(filter->prepare(), [&entry](int column) { return column >= 0 && column < ColumnCount ? entry.columns[column] : QString(); });
}

void UsersFrame::addUser(const UserPtr& user) {
	if(!show(user, true)) {
		return;
	}
	const auto cid = qs(user->getCID().toBase32());
	const auto found = data->entries.constFind(cid);
	if(found == data->entries.constEnd()) {
		const auto entry = std::make_shared<UsersEntry>(user);
		data->entries.insert(cid, entry);
		if(matches(*entry)) {
			entry->update(true);
			model->insert(entry.get());
		}
	} else {
		updateUser(user);
	}
}

void UsersFrame::updateUser(const UserPtr& user) {
	const auto cid = qs(user->getCID().toBase32());
	const auto found = data->entries.constFind(cid);
	if(found == data->entries.constEnd()) {
		return;
	}
	const auto entry = found.value();
	entry->update(false);

	if(!show(user, false)) {
		model->remove(entry.get());
		if(!show(user, true)) {
			data->entries.remove(cid);
		}
		return;
	}
	if(matches(*entry)) {
		entry->update(true);
		if(model->rowOf(entry.get()) >= 0) {
			model->changed(entry.get());
		} else {
			model->insert(entry.get());
		}
	} else {
		model->remove(entry.get());
	}
}

void UsersFrame::updateList() {
	// What was selected stays selected.
	QStringList selected;
	for(const auto* entry: selectedEntries()) {
		selected << entry->cid;
	}
	QVector<UsersEntry*> rows;
	const auto preparation = filter->prepare();
	for(auto i = data->entries.begin(); i != data->entries.end(); ++i) {
		auto& entry = *i.value();
		if(!show(entry.user, false)) {
			continue;
		}
		entry.update(true);
		if(filter->isEmpty() || filter->match(preparation, [&entry](int column) { return column >= 0 && column < ColumnCount ? entry.columns[column] : QString(); })) {
			rows.push_back(&entry);
		}
	}
	model->setRows(rows);
	if(!selected.isEmpty()) {
		auto* selection = table->selectionModel();
		for(int row = 0; row < proxy->rowCount(); ++row) {
			const auto* entry = model->entryAt(proxy->mapToSource(proxy->index(row, 0)).row());
			if(entry && selected.contains(entry->cid)) {
				selection->select(proxy->index(row, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
			}
		}
	}
}

void UsersFrame::clicked(const QModelIndex& index) {
	const auto source = proxy->mapToSource(index);
	auto* entry = model->entryAt(source.row());
	if(!entry) {
		return;
	}
	switch(source.column()) {
	case Favorite:
		useractions::setFavorite(entry->cid, !entry->isFavorite);
		break;
	case Slot:
		dcpp::FavoriteManager::getInstance()->setAutoGrant(entry->user, !entry->grantSlot);
		break;
	}
}

bool UsersFrame::eventFilter(QObject* watched, QEvent* event) {
	if(watched == table && event->type() == QEvent::KeyPress) {
		const auto key = static_cast<QKeyEvent*>(event)->key();
		if(key == Qt::Key_Delete) {
			removeSelected();
			return true;
		}
		if(key == Qt::Key_Return || key == Qt::Key_Enter) {
			editDescription();
			return true;
		}
	}
	return Frame::eventFilter(watched, event);
}

void UsersFrame::editDescription() {
	const auto entries = selectedEntries();
	if(entries.size() != 1) {
		return;
	}
	auto* entry = entries.front();
	bool ok = false;
	const auto text = QInputDialog::getText(this, entry->columns[Nick], tr("Description"), QLineEdit::Normal, entry->columns[Description], &ok);
	if(ok) {
		dcpp::FavoriteManager::getInstance()->setUserDescription(entry->user, ss(text));
		entry->columns[Description] = text;
		model->changed(entry);
	}
}

void UsersFrame::removeSelected() {
	const auto entries = selectedEntries();
	if(entries.isEmpty()) {
		return;
	}
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_USER_REMOVAL) &&
		QMessageBox::question(this, QStringLiteral(APPNAME), tr("Really remove?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
	{
		return;
	}
	// The users go from the favorites; the core says so and the rows follow.
	QVector<dcpp::UserPtr> users;
	for(const auto* entry: entries) {
		users.push_back(entry->user);
	}
	for(const auto& user: users) {
		dcpp::FavoriteManager::getInstance()->removeFavoriteUser(user);
	}
}

QMenu* UsersFrame::createMenu() {
	const auto entries = selectedEntries();
	if(entries.isEmpty()) {
		return nullptr;
	}
	QVector<UserRow> users;
	const auto me = dcpp::ClientManager::getInstance()->getMe();
	bool anyFavorite = false;
	QHash<QString, QString> hubOf;
	for(const auto* entry: entries) {
		UserRow row;
		row.cid = entry->cid;
		row.nick = entry->columns[Nick];
		row.self = entry->user == me;
		row.favorite = entry->isFavorite;
		users.push_back(row);
		anyFavorite = anyFavorite || entry->isFavorite;
		hubOf.insert(entry->cid, entry->hub.isEmpty() ? entry->favoriteHub : entry->hub);
	}

	UserMenuActions actions;
	actions.privateMessage = [this, hubOf](const UserRow& user) { Q_EMIT privateChatRequested(user.cid, hubOf.value(user.cid), user.nick); };
	auto* menu = makeUserMenu(this, QString(), users, actions);
	// The menu of the Windows list names the user, or how many there are.
	setMenuTitle(menu, resIcon(entries.size() == 1 ? "User" : "Users"), entries.size() == 1 ? entries.front()->columns[Nick] : tr("%1 users").arg(entries.size()));

	// What the menu of the users calls "Copy" are the facts about the users; the columns of the list come after.
	for(auto* action: menu->actions()) {
		if(action->menu() && action->text().remove(QLatin1Char('&')) == tr("Copy")) {
			action->setText(tr("Copy user &information"));
		}
	}
	if(anyFavorite) {
		auto* connectAction = new QAction(resIcon("HubOn"), tr("Connect to &hub"), menu);
		QStringList urls;
		for(const auto* entry: entries) {
			if(entry->isFavorite && !entry->favoriteHub.isEmpty() && !urls.contains(entry->favoriteHub)) {
				urls << entry->favoriteHub;
			}
		}
		connectAction->setEnabled(!urls.isEmpty());
		connect(connectAction, &QAction::triggered, this, [this, urls] { Q_EMIT hubsRequested(urls); });
		menu->addAction(connectAction);
	}
	menu->addSeparator();
	auto* description = menu->addAction(tr("&Description"), this, &UsersFrame::editDescription);
	description->setEnabled(entries.size() == 1);
	menu->addAction(tr("&Remove"), this, &UsersFrame::removeSelected);
	addCopyMenu(menu, table);
	return menu;
}

void UsersFrame::contextMenu(const QPoint& at) {
	std::unique_ptr<QMenu> menu(createMenu());
	if(menu) {
		menu->exec(table->viewport()->mapToGlobal(at));
	}
}

// ---- The user information ----

void UsersFrame::refreshDetails() {
	QString cid;
	const auto entries = selectedEntries();
	if(entries.size() == 1) {
		cid = entries.front()->cid;
	}
	if(cid.isEmpty() && infoCid.isEmpty()) {
		return;
	}
	// The rows do not change while they are being selected with the mouse.
	if((QApplication::mouseButtons() & Qt::LeftButton) && info->viewport()->underMouse()) {
		return;
	}

	const auto lines = cid.isEmpty() ? userdetails::Lines() : userdetails::collect(cid);
	const bool sameUser = cid == infoCid;
	if(sameUser && lines == infoLines) {
		return;
	}
	// An update of the user already shown keeps the reader's place, as long as the rows are the same ones.
	const bool keepSelection = sameUser && lines.size() == infoLines.size();
	infoCid = cid;
	infoLines = lines;
	infoEmpty = !cid.isEmpty() ? tr("No information available") : tr("Select a user to see their details");
	info->setEmptyText(infoEmpty);
	fillInfo(sameUser, keepSelection);
}

QString UsersFrame::detailsText() const {
	QList<int> all;
	for(int i = 0; i < infoLines.size(); ++i) {
		all << i;
	}
	return userdetails::toText(infoLines, all);
}

int UsersFrame::infoWidth() const {
	// The same with and without the scroll bar, or wrapping the values could show the bar, which wraps them anew, and so on.
	return info->maximumViewportSize().width() - info->verticalScrollBar()->sizeHint().width();
}

int UsersFrame::infoLabelWidth(int width) const {
	return std::max(80, std::min(width * 38 / 100, 220));
}

/** The text of a value in parts that each fit in a row, breaking after a space or a separator if there is one. */
QStringList UsersFrame::wrapValue(const QString& value, int width) const {
	QStringList parts;
	if(value.isEmpty() || width < 60) {
		parts << value;
		return parts;
	}
	const QFontMetrics metrics(info->font());
	int pos = 0;
	while(pos < value.size()) {
		// The most characters from here that fit.
		int low = 0, high = static_cast<int>(value.size() - pos);
		while(low < high) {
			const int middle = (low + high + 1) / 2;
			if(metrics.horizontalAdvance(value.mid(pos, middle)) <= width) {
				low = middle;
			} else {
				high = middle - 1;
			}
		}
		const int fit = low;
		if(pos + fit >= value.size()) {
			parts << value.mid(pos);
			break;
		}

		int cut = pos + std::max(fit, 1);
		int separator = -1;
		for(int i = cut - 1; i >= pos; --i) {
			if(QStringLiteral(" ,;/").contains(value[i])) {
				separator = i;
				break;
			}
		}
		if(separator >= pos && separator - pos >= fit / 3) {
			cut = separator + 1;
		} else if(cut > pos + 1 && value[cut - 1].isHighSurrogate()) {
			// Not between the two halves of a character.
			--cut;
		}
		auto part = value.mid(pos, cut - pos);
		while(!part.isEmpty() && part.endsWith(QLatin1Char(' '))) {
			part.chop(1);
		}
		parts << part;
		pos = cut;
		while(pos < value.size() && value[pos] == QLatin1Char(' ')) {
			++pos;
		}
	}
	return parts;
}

void UsersFrame::fillInfo(bool sameUser, bool keepSelection) {
	const int width = info->viewport()->width();
	if(width <= 0) {
		// Not laid out yet; the layout fills it in.
		return;
	}

	// What was selected and shown at the top, in terms of the lines, which outlast the rows.
	QSet<int> selectedLines;
	int topLine = 0;
	if(sameUser) {
		if(keepSelection) {
			for(auto* item: info->selectedItems()) {
				selectedLines.insert(item->data(0, LineRole).toInt());
			}
		}
		if(auto* top = info->itemAt(0, 0)) {
			topLine = top->data(0, LineRole).toInt();
		}
	}

	const int labelWidth = infoLabelWidth(infoWidth());
	infoWrapWidth = infoWidth() - labelWidth - 14;

	infoRows.clear();
	for(int i = 0; i < infoLines.size(); ++i) {
		const auto& line = infoLines[i];
		if(line.kind == userdetails::Line::Section || line.kind == userdetails::Line::Subheading) {
			infoRows.push_back({ i, line.label, QString() });
			continue;
		}
		bool first = true;
		for(const auto& part: wrapValue(line.value, infoWrapWidth)) {
			infoRows.push_back({ i, first ? line.label : QString(), part });
			first = false;
		}
	}

	info->setUpdatesEnabled(false);
	info->clear();
	info->setColumnWidth(0, labelWidth);
	info->setColumnWidth(1, std::max(20, width - labelWidth));
	QTreeWidgetItem* topItem = nullptr;
	for(const auto& row: infoRows) {
		const auto kind = infoLines[row.line].kind;
		auto* item = new QTreeWidgetItem(info, QStringList{ row.label, row.value });
		item->setData(0, KindRole, static_cast<int>(kind));
		item->setData(0, LineRole, row.line);
		if(kind == userdetails::Line::Section || kind == userdetails::Line::Subheading) {
			item->setFirstColumnSpanned(true);
		}
		if(selectedLines.contains(row.line)) {
			item->setSelected(true);
		}
		if(!topItem && row.line >= topLine) {
			topItem = item;
		}
	}
	if(sameUser && topItem && info->indexOfTopLevelItem(topItem) > 0) {
		info->scrollToItem(topItem, QAbstractItemView::PositionAtTop);
	}
	info->setUpdatesEnabled(true);
}

void UsersFrame::layoutInfo() {
	const int width = info->viewport()->width();
	if(width <= 0) {
		return;
	}
	const int labelWidth = infoLabelWidth(infoWidth());
	if(infoWidth() - labelWidth - 14 == infoWrapWidth && !infoRows.isEmpty()) {
		info->setColumnWidth(0, labelWidth);
		info->setColumnWidth(1, std::max(20, width - labelWidth));
		return;
	}
	fillInfo(true, true);
}

/** The selected lines, or all of them, as text on the clipboard. A value that spans rows is one line. */
void UsersFrame::copyInfo(bool all) {
	QList<int> wanted;
	if(all) {
		for(int i = 0; i < infoLines.size(); ++i) {
			wanted << i;
		}
	} else {
		QSet<int> lines;
		for(auto* item: info->selectedItems()) {
			lines.insert(item->data(0, LineRole).toInt());
		}
		wanted = lines.values();
		std::sort(wanted.begin(), wanted.end());
	}
	if(!wanted.isEmpty()) {
		QApplication::clipboard()->setText(userdetails::toText(infoLines, wanted));
	}
}

void UsersFrame::infoMenu(const QPoint& at) {
	if(infoRows.isEmpty()) {
		return;
	}
	QMenu menu(this);
	auto* copy = menu.addAction(tr("&Copy"), this, [this] { copyInfo(false); });
	copy->setEnabled(!info->selectedItems().isEmpty());
	menu.addAction(tr("Copy &all"), this, [this] { copyInfo(true); });
	menu.addSeparator();
	menu.addAction(tr("Select &all"), info, &QTreeWidget::selectAll);
	menu.exec(at);
}

} // namespace nox
