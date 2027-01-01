/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "HubWidget.h"

#include "ChatCommands.h"
#include "ChatDrops.h"
#include "ChatInput.h"
#include "ChatKeys.h"
#include "ChatView.h"
#include "Convert.h"
#include "Core.h"
#include "HubBbs.h"
#include "LinkActions.h"
#include "LoginPanel.h"
#include "MenuTitle.h"
#include "PageHeader.h"
#include "RichTextEditorDialog.h"
#include "StatusRow.h"
#include "UserActions.h"
#include "UserCommands.h"
#include "UserMenu.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"
#include "UserModel.h"
#include "WorkQueue.h"
#include "frames/ListFilter.h"
#include "frames/TableState.h"
#include "plugins/PluginUiQt.h"

#include <algorithm>
#include <iterator>
#include <memory>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QSplitter>
#include <QTableView>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>

#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/settings/HubSettings.h>
#include <dcpp/settings/SettingsManager.h>

namespace nox {

HubWidget::HubWidget(const QString& url, QWidget* parent) : QWidget(parent) {
	header = new PageHeader(this);

	chat = new ChatView(this);
	chat->setAccessibleName(tr("Chat"));
	chat->setRoute([this] { return ChatView::Route { this->url(), QString() }; });
	// A double click on the name of a user in the chat does what one on the list of users does.
	chat->setNickHandler([this](const QString& nick) {
		const auto* row = model->findByNick(nick);
		if(!row) {
			return false;
		}
		activateUser(*row);
		return true;
	});
	chat->setMenuFiller([this](QMenu* menu) {
		setMenuTitle(menu, tabIcon(), windowTitle());
		addSearchMenu(menu, chat->searchText(), hub->url(), [this](const QString& what, int type, const QString& where) { Q_EMIT searchTextRequested(what, type, where); });
		addHubCommands(menu);
	});
	input = new ChatInput(this);
	input->setAccessibleName(tr("Message"));
	new ChatKeys(this, chat, input);
	connect(chat, &ChatView::textNotFound, this, [this](const QString& text) { note(ChatLine::Status, tr("String not found: %1").arg(text)); });
	drops = new ChatDrops(this, chat, input);
	connect(drops, &ChatDrops::status, this, [this](const QString& text) { note(ChatLine::Status, text); });

	setHelp(this, "IDH_HUB");
	setHelp(chat, "IDH_HUB_CHAT");
	setHelp(input, "IDH_HUB_MESSAGE");

	// The box, and the button of the editor of rich text (there while the hub takes RTF0), as in the older Windows program.
	rtfButton = new QPushButton(tr("RTF..."), this);
	rtfButton->setObjectName(QStringLiteral("rtfButton"));
	rtfButton->setToolTip(tr("Writes a message with formatting (ADC RTF0, CommonMark) in an editor with buttons for bold, lists, tables and attachments, and a preview."));
	rtfButton->setVisible(false);
	auto* inputRow = new QHBoxLayout;
	inputRow->setContentsMargins(0, 0, 0, 0);
	inputRow->addWidget(input, 1);
	inputRow->addWidget(rtfButton, 0, Qt::AlignBottom);

	model = new UserModel(this);
	auto* listed = new UserProxy(this);
	proxy = listed;
	proxy->setSourceModel(model);
	proxy->setSortRole(UserModel::SortRole);
	proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
	proxy->setSortLocaleAware(true);

	filter = new ListFilter(UserProxy::filterColumns(), UserProxy::filterNumbers(), this);
	filter->setObjectName(QStringLiteral("userFilter"));
	filter->setPlaceholder(tr("Filter users"));
	filter->setFolded();
	setHelp(filter, "IDH_HUB_FILTER");
	listed->setFilter(filter);
	table = new QTableView(this);
	table->setAccessibleName(tr("Users"));
	table->setModel(proxy);
	table->setSortingEnabled(true);
	table->sortByColumn(UserModel::Nick, Qt::AscendingOrder);
	table->setSelectionBehavior(QAbstractItemView::SelectRows);
	table->setSelectionMode(QAbstractItemView::ExtendedSelection);
	table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	table->setContextMenuPolicy(Qt::CustomContextMenu);
	table->setAlternatingRowColors(true);
	table->setShowGrid(false);
	table->verticalHeader()->hide();
	table->verticalHeader()->setDefaultSectionSize(table->fontMetrics().height() + 6);
	table->setColumnWidth(UserModel::Nick, 160);
	table->setColumnWidth(UserModel::Shared, 90);
	table->setColumnWidth(UserModel::Description, 160);
	table->setColumnWidth(UserModel::Tag, 200);
	table->setColumnWidth(UserModel::Connection, 80);
	table->setColumnWidth(UserModel::Ip, 110);
	table->setColumnWidth(UserModel::Country, 70);
	table->setColumnWidth(UserModel::Email, 120);
	table->setColumnWidth(UserModel::Cid, 300);
	// What the last hub window left (the same setting for all hubs, as in the older Windows program): the order and widths of the
	// columns, and what the list is sorted by. Kept as it changes, so that it is not lost with the program.
	{
		auto* settings = dcpp::SettingsManager::getInstance();
		restoreColumns(table->horizontalHeader(), qs(settings->get(dcpp::SettingsManager::HUBFRAME_ORDER)), qs(settings->get(dcpp::SettingsManager::HUBFRAME_WIDTHS)));
		restoreSort(table, settings->get(dcpp::SettingsManager::HUBFRAME_SORT));
		auto* header = table->horizontalHeader();
		connect(header, &QHeaderView::sectionResized, this, &HubWidget::saveColumns);
		connect(header, &QHeaderView::sectionMoved, this, &HubWidget::saveColumns);
		connect(header, &QHeaderView::sortIndicatorChanged, this, &HubWidget::saveColumns);
	}

	auto* right = new QWidget(this);
	usersPane = right;
	auto* rightLayout = new QVBoxLayout(right);
	rightLayout->setContentsMargins(0, 0, 0, 0);
	rightLayout->addWidget(table, 1);
	// Under the list: the filter, the size of the icons of the list (the hub's own, or the one the settings say), and the
	// button of the bulletin boards while the hub has some.
	auto* iconsLabel = new QLabel(tr("Icons"), this);
	iconSizeBox = new QComboBox(this);
	iconSizeBox->setObjectName(QStringLiteral("userIconSize"));
	iconSizeBox->setAccessibleName(tr("Hub user icon size"));
	iconSizeBox->setToolTip(tr("The size of the icons of the users in this hub"));
	iconSizeBox->addItem(tr("Default"));
	for(const int size : dcpp::HubSettings::userIconSizes) {
		iconSizeBox->addItem(tr("%1 px").arg(size));
	}
	iconsLabel->setBuddy(iconSizeBox);
	bbsBox = new QPushButton(resIcon("Chat"), QStringLiteral("BBS"), this);
	bbsBox->setObjectName(QStringLiteral("bbsButton"));
	bbsBox->setVisible(false);
	filter->textRow()->addWidget(iconsLabel);
	filter->textRow()->addWidget(iconSizeBox);
	rightLayout->addWidget(filter);

	splitter = new QSplitter(Qt::Horizontal, this);
	splitter->addWidget(chat);
	splitter->addWidget(right);
	splitter->setChildrenCollapsible(false);
	{
		// The place of the splitter is a share of the width, the same setting for all hubs, as in the older Windows program. Without
		// stretch factors both sides keep their share when the window changes.
		const auto position = std::clamp(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::HUB_PANED_POS), 0.05f, 0.95f);
		splitter->setSizes({ static_cast<int>(position * 1000), static_cast<int>((1 - position) * 1000) });
		connect(splitter, &QSplitter::splitterMoved, this, [this] {
			const auto sizes = splitter->sizes();
			const int whole = sizes.value(0) + sizes.value(1);
			if(whole > 0 && sizes.value(1) > 0) {
				dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::HUB_PANED_POS, static_cast<float>(sizes.value(0)) / static_cast<float>(whole));
			}
		});
	}

	// The panel that asks for the password lies over the middle of the chat and the users.
	login = new LoginPanel(this);
	connect(login, &LoginPanel::answered, this, [this](const QString& nick, const QString& password) {
		hub->login(nick, password);
		passwordGiven();
	});
	auto* middle = new QGridLayout;
	middle->addWidget(splitter, 0, 0);
	middle->addWidget(login, 0, 0, Qt::AlignCenter);

	statusRow = new StatusRow(this);
	setHelp(statusRow->message(), "IDH_HUB_STATUS");
	connect(statusRow->message(), &StatusMessage::doubleClicked, this, [this] { openLog(false); });
	secureCell = statusRow->addCell("secureCell");
	setHelp(secureCell, "IDH_HUB_SECURE_STATUS");
	usersCell = statusRow->addCell("usersCell", resIcon("Users"));
	setHelp(usersCell, "IDH_HUB_USERS_COUNT");
	sharedCell = statusRow->addCell("sharedCell");
	setHelp(sharedCell, "IDH_HUB_SHARED");
	averageCell = statusRow->addCell("averageCell");
	setHelp(averageCell, "IDH_HUB_AVERAGE_SHARED");
	showUsersBox = new QCheckBox(tr("Show users"), this);
	showUsersBox->setChecked(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::GET_USER_INFO));
	setHelp(showUsersBox, "IDH_HUB_SHOW_USERS");
	statusRow->addWidget(showUsersBox);
	usersPane->setVisible(showUsersBox->isChecked());
	placeBbsButton();
	// The numbers follow what happens to the list a little later, so that a hub that lists its users does not count them for each one.
	comings = new WorkQueue(this);
	connect(comings, &WorkQueue::linesLeftOut, this, [this](const QString&, quint64 count) { note(ChatLine::Status, tr("... and %1 more").arg(count)); });
	statusTimer = new QTimer(this);
	statusTimer->setSingleShot(true);
	statusTimer->setInterval(200);
	connect(statusTimer, &QTimer::timeout, this, &HubWidget::refreshStatus);
	const auto recount = [this] {
		if(!statusTimer->isActive()) {
			statusTimer->start();
		}
	};
	connect(filter, &ListFilter::changed, this, recount);
	connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, this, recount);

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 2);
	layout->setSpacing(4);
	layout->addWidget(header);
	layout->addLayout(middle, 1);
	layout->addLayout(inputRow);
	layout->addWidget(statusRow);

	connect(iconSizeBox, &QComboBox::currentIndexChanged, this, &HubWidget::userIconSizeChosen);
	connect(input, &ChatInput::returnPressed, this, &HubWidget::onReturn);
	connect(chat, &QTextBrowser::anchorClicked, this, &HubWidget::onAnchor);
	connect(input, &ChatInput::completionRequested, this, &HubWidget::completeNick);
	connect(input, &ChatInput::textEdited, this, [this] { inCompletion = false; completePrefix.clear(); });
	connect(showUsersBox, &QCheckBox::clicked, this, &HubWidget::setUsersShown);
	connect(table, &QTableView::doubleClicked, this, &HubWidget::onUserDoubleClicked);
	connect(table, &QWidget::customContextMenuRequested, this, &HubWidget::onUserMenu);

	// The keys of the Windows window: the file list of the chosen users (Enter in the list too), a private chat with them, the
	// list, and the filter.
	const auto getLists = [this] {
		for(const auto& user: selectedUsers()) {
			useractions::getList(user.cid, hub->url(), false);
		}
	};
	const auto key = [this](const QKeySequence& keys, QWidget* where, Qt::ShortcutContext context, auto action) {
		auto* shortcut = new QShortcut(keys, where);
		shortcut->setContext(context);
		connect(shortcut, &QShortcut::activated, this, action);
	};
	key(QKeySequence(Qt::ALT | Qt::Key_G), this, Qt::WidgetWithChildrenShortcut, getLists);
	key(QKeySequence(Qt::Key_Return), table, Qt::WidgetShortcut, getLists);
	key(QKeySequence(Qt::Key_Enter), table, Qt::WidgetShortcut, getLists);
	key(QKeySequence(Qt::ALT | Qt::Key_P), this, Qt::WidgetWithChildrenShortcut, [this] {
		for(const auto& user: selectedUsers()) {
			Q_EMIT privateChatRequested(user);
		}
	});
	key(QKeySequence(Qt::ALT | Qt::Key_U), this, Qt::WidgetWithChildrenShortcut, [this] { table->setFocus(); });
	key(QKeySequence(Qt::ALT | Qt::Key_I), this, Qt::WidgetWithChildrenShortcut, [this] { filter->textBox()->setFocus(); });

	hub = new HubSession(url, this);
	chat->addLogTail(hub->logPath(false), dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::HUB_LAST_LOG_LINES));
	connect(hub, &HubSession::stateChanged, this, &HubWidget::onState);
	connect(hub, &HubSession::infoChanged, this, &HubWidget::onInfo);
	connect(hub, &HubSession::chat, this, &HubWidget::onChat);
	connect(hub, &HubSession::usersChanged, this, &HubWidget::onUsers);
	connect(hub, &HubSession::passwordNeeded, this, &HubWidget::onPassword);
	connect(hub, &HubSession::privateMessage, this, &HubWidget::privateMessage);
	connect(hub, &HubSession::redirectRequested, this, &HubWidget::onRedirect);

	connect(bbsBox, &QPushButton::clicked, this, &HubWidget::openBbs);
	connect(rtfButton, &QPushButton::clicked, this, &HubWidget::openRichEditor);
	// Whether the hub takes rich text is learned while it logs in, and the setting can change: look now and then too.
	auto* richTimer = new QTimer(this);
	connect(richTimer, &QTimer::timeout, this, &HubWidget::updateRichText);
	richTimer->start(2000);

	stateText = tr("Connecting...");
	refreshHeader();
	refreshStatus();
	bbs = std::make_unique<HubBbs>(this);
	readUserIconSize();
	updateRichText();
}

int HubWidget::userIconSizeOverride() const {
	const int selected = iconSizeBox->currentIndex();
	return selected > 0 && static_cast<size_t>(selected - 1) < std::size(dcpp::HubSettings::userIconSizes) ?
		dcpp::HubSettings::userIconSizes[selected - 1] : dcpp::HubSettings::getMinInt();
}

void HubWidget::readUserIconSize() {
	if(const auto* favorite = dcpp::FavoriteManager::getInstance()->getFavoriteHubEntry(ss(hub->url()))) {
		int selected = 0;
		for(size_t i = 0; i < std::size(dcpp::HubSettings::userIconSizes); ++i) {
			if(favorite->get(dcpp::HubSettings::UserIconSize) == dcpp::HubSettings::userIconSizes[i]) {
				selected = static_cast<int>(i + 1);
			}
		}
		const QSignalBlocker blocker(iconSizeBox);
		iconSizeBox->setCurrentIndex(selected);
	}
	updateUserIconSize();
}

void HubWidget::updateUserIconSize() {
	auto settings = dcpp::SettingsManager::getInstance()->getHubSettings();
	if(const auto* favorite = dcpp::FavoriteManager::getInstance()->getFavoriteHubEntry(ss(hub->url()))) {
		dcpp::FavoriteManager::getInstance()->mergeHubSettings(*favorite, settings);
	}
	const int chosen = userIconSizeOverride();
	iconPixels = dcpp::HubSettings::isUserIconSize(chosen) ? chosen : settings.get(dcpp::HubSettings::UserIconSize);
	table->setIconSize(QSize(iconPixels, iconPixels));
	table->verticalHeader()->setDefaultSectionSize(std::max(table->fontMetrics().height() + 6, iconPixels + 4));
	table->viewport()->update();
}

void HubWidget::userIconSizeChosen() {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	if(auto* favorite = favorites->getFavoriteHubEntry(ss(hub->url()))) {
		// Kept with the favorite; every window of the hub reads it again when the favorites say they changed.
		const int size = userIconSizeOverride();
		favorites->editFavorite(favorite, [size](dcpp::FavoriteHubEntry& entry) { entry.get(dcpp::HubSettings::UserIconSize) = size; });
	} else {
		// A hub that is not a favorite keeps the choice for this window only.
		updateUserIconSize();
	}
}

void HubWidget::openBbs() {
	if(bbs && bbs->canOpen()) {
		Q_EMIT bbsRequested(hub->url());
	}
}

void HubWidget::addDocument(const QString& plain, const QString& markup, qint64 time) {
	ChatLine line;
	line.kind = ChatLine::Status;
	line.text = plain;
	line.markup = markup;
	line.time = time;
	chat->add(line);
	if(hub->logsMainChat()) {
		hub->log(false, plain);
	}
	Q_EMIT activity();
}

HubWidget::~HubWidget() = default;

void HubWidget::saveColumns() {
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto* header = table->horizontalHeader();
	settings->set(dcpp::SettingsManager::HUBFRAME_ORDER, ss(columnOrder(header)));
	settings->set(dcpp::SettingsManager::HUBFRAME_WIDTHS, ss(columnWidths(header)));
	settings->set(dcpp::SettingsManager::HUBFRAME_SORT, sortSetting(table));
}

QString HubWidget::title() const {
	const auto name = hub->hubName();
	return name.isEmpty() ? hub->url() : name;
}

QString HubWidget::tabTitle() const {
	if(const auto* favorite = dcpp::FavoriteManager::getInstance()->getFavoriteHubEntry(ss(hub->url()))) {
		const auto text = qs(favorite->getTabText());
		if(!text.isEmpty()) {
			return text;
		}
	} else if(!temporaryTabText.isEmpty()) {
		return temporaryTabText;
	}
	return title();
}

QString HubWidget::windowTitle() const {
	QString text = title();
	if(!hub->hubDescription().isEmpty()) {
		text += QStringLiteral(" - ") + hub->hubDescription();
	}
	if(!hub->hubName().isEmpty()) {
		text += QStringLiteral(" (") + hub->url() + QLatin1Char(')');
	}
	return text;
}

QIcon HubWidget::tabIcon() const {
	return hubIcon(hub->state() == HubSession::Connected, hub->rank());
}

QString HubWidget::summary() const {
	QStringList parts{ stateText };
	if(hub->state() == HubSession::Connected) {
		const int count = model->userCount();
		parts << (count == 1 ? tr("%1 user") : tr("%1 users")).arg(count);
		parts << tr("%1 shared").arg(UserModel::sizeText(model->totalShared()));
	}
	return parts.join(QStringLiteral(" - "));
}

QString HubWidget::chatText() const {
	return chat->toPlainText();
}

void HubWidget::clearChat(int linesToKeep) {
	if(linesToKeep <= 0) {
		chat->clearChat();
		return;
	}
	// Only the last lines stay.
	auto* document = chat->document();
	const int blocks = document->blockCount();
	if(linesToKeep >= blocks) {
		return;
	}
	QTextCursor cursor(document);
	cursor.movePosition(QTextCursor::Start);
	cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor, blocks - linesToKeep);
	cursor.removeSelectedText();
}

void HubWidget::note(ChatLine::Kind kind, const QString& text) {
	ChatLine line;
	line.kind = kind;
	line.text = text;
	line.time = QDateTime::currentSecsSinceEpoch();
	addLine(line);
	Q_EMIT activity();
}

void HubWidget::addLine(const ChatLine& line) {
	auto* settings = dcpp::SettingsManager::getInstance();
	const bool status = line.kind == ChatLine::Status || line.kind == ChatLine::Error;
	QString logged;
	switch(line.kind) {
	case ChatLine::Message: logged = QStringLiteral("<%1> %2").arg(line.nick, line.text); break;
	case ChatLine::ThirdPerson: logged = QStringLiteral("* %1 %2").arg(line.nick, line.text); break;
	case ChatLine::Status:
	case ChatLine::Error: logged = QStringLiteral("*** ") + line.text; break;
	case ChatLine::Private: break;
	}
	if(status) {
		// As in the Windows hub window: the status row shows every status message, and it is logged if the settings ask for
		// it; whether it is also in the chat (and the main chat log) is the setting "View status messages in chat". A line
		// that is there to be clicked is always in the chat.
		statusRow->message()->say(line.text, line.time);
		if(settings->get(dcpp::SettingsManager::LOG_STATUS_MESSAGES)) {
			hub->log(true, line.text);
		}
		if(!settings->get(dcpp::SettingsManager::STATUS_IN_CHAT) && line.link.isEmpty()) {
			return;
		}
		// Kicks, debug messages and the like: logged above, but kept out of the chat when the settings say so.
		if(line.spam && settings->get(dcpp::SettingsManager::FILTER_MESSAGES)) {
			return;
		}
	}
	chat->add(line);
	if(!logged.isEmpty() && hub->logsMainChat()) {
		hub->log(false, logged);
	}
}

void HubWidget::statusOnly(const QString& text) {
	statusRow->message()->say(text);
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::LOG_STATUS_MESSAGES)) {
		hub->log(true, text);
	}
}

void HubWidget::tell(const QString& text) {
	ChatLine line;
	line.kind = ChatLine::Status;
	line.text = text;
	line.time = QDateTime::currentSecsSinceEpoch();
	chat->add(line);
	if(hub->logsMainChat()) {
		hub->log(false, QStringLiteral("*** ") + text);
	}
	Q_EMIT activity();
}

void HubWidget::showPrivate(const PmEvent& event) {
	ChatLine line = event.line;
	line.kind = ChatLine::Private;
	line.nick = event.nick;
	chat->add(line);
	Q_EMIT activity();
}

void HubWidget::refreshCountries() {
	hub->refreshUsers();
}

void HubWidget::refreshHeader() {
	QString text = title();
	if(!hub->hubDescription().isEmpty()) {
		text += QStringLiteral(" - ") + hub->hubDescription();
	}
	header->setTexts(text, summary());
}

void HubWidget::refreshSecure() {
	QIcon icon;
	QString text;
	if(hub->state() == HubSession::Connected) {
		const auto cipher = hub->encryption();
		if(hub->isTrusted()) {
			icon = resIcon("Trusted");
			text = tr("Encrypted and trusted: %1").arg(cipher);
		} else if(!cipher.isEmpty()) {
			icon = resIcon("Secure");
			text = tr("Encrypted, but the certificate of the hub is not trusted: %1").arg(cipher);
		}
	}
	secureCell->setIcon(icon);
	secureCell->setToolTip(text);
}

void HubWidget::refreshStatus() {
	statusTimer->stop();
	const int total = model->userCount();
	const int listed = proxy->rowCount();
	const auto chosen = table->selectionModel()->selectedRows();
	const bool some = chosen.size() > 1;
	QString before;
	if(some) {
		before += QString::number(chosen.size()) + QLatin1Char('/');
	}
	if(usersShown() && listed < total) {
		before += QString::number(listed) + QLatin1Char('/');
	}
	usersCell->setText(before + QString::number(total));
	usersCell->setToolTip(before + (total == 1 ? tr("%1 user") : tr("%1 users")).arg(total));

	// The share of the users that are chosen, when there are several, else of the ones that are listed.
	quint64 shared = 0;
	qsizetype count = 0;
	if(!some && listed == total) {
		shared = static_cast<quint64>(model->totalShared());
		count = total;
	} else {
		const auto add = [&](const QModelIndex& index) {
			if(const auto* row = model->at(proxy->mapToSource(index).row())) {
				shared += static_cast<quint64>(row->shared);
				++count;
			}
		};
		if(some) {
			for(const auto& index: chosen) {
				add(index);
			}
		} else {
			for(int i = 0; i < listed; ++i) {
				add(proxy->index(i, 0));
			}
		}
	}
	sharedCell->setText(UserModel::sizeText(shared));
	sharedCell->setToolTip(tr("Shared: %1").arg(UserModel::sizeText(shared)));
	averageCell->setText(tr("Average: %1").arg(UserModel::sizeText(count > 0 ? shared / count : 0)));
}

void HubWidget::placeBbsButton() {
	auto* under = filter->textRow();
	auto* row = static_cast<QHBoxLayout*>(statusRow->layout());
	under->removeWidget(bbsBox);
	row->removeWidget(bbsBox);
	const bool available = !bbsBox->isHidden();
	if(showUsersBox->isChecked()) {
		under->addWidget(bbsBox);
	} else {
		row->insertWidget(row->indexOf(secureCell), bbsBox);
	}
	bbsBox->setVisible(available);
}

void HubWidget::onState(HubSession::State state, const QString& text) {
	stateText = text;
	if(state != HubSession::Connected) {
		// The question for the password was the old connection's.
		passwordGiven();
	}
	refreshHeader();
	refreshSecure();
	updateRichText();
	Q_EMIT stateChanged(state);
}

void HubWidget::onInfo(const QString&, const QString&) {
	refreshHeader();
	updateRichText();
	Q_EMIT titleChanged(title());
}

void HubWidget::onChat(const ChatLine& line) {
	addLine(line);
	Q_EMIT activity();
	if((line.kind == ChatLine::Status || line.kind == ChatLine::Error) && (!dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::STATUS_IN_CHAT)
		|| (line.spam && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::FILTER_MESSAGES)))) {
		return;
	}
	QString text;
	switch(line.kind) {
	case ChatLine::Message: text = QStringLiteral("<%1> %2").arg(line.nick, line.text); break;
	case ChatLine::ThirdPerson: text = QStringLiteral("* %1 %2").arg(line.nick, line.text); break;
	case ChatLine::Status:
	case ChatLine::Error: text = QStringLiteral("*** ") + line.text; break;
	case ChatLine::Private: break;
	}
	if(!text.isEmpty()) {
		Q_EMIT chatReceived(text);
	}
}

void HubWidget::onUsers(const QVector<UserOp>& operations) {
	// A user the hub reports on its own, not in a list, joined or left: the chat says so when the settings of the hub
	// ask for it (for all users, or for the favorite ones).
	QStringList joins;
	const bool all = hub->showJoins();
	const bool favorites = hub->favShowJoins();
	if(all || favorites) {
		auto wanted = [&](const UserRow& row) { return all || (favorites && useractions::state(row.cid, hub->url()).favorite); };
		// What the batch has done to the list so far: a hub's report of a user can come twice in a row (NMDC says
		// $Hello and then $MyINFO), and the user has joined once.
		QHash<QString, UserRow> added;
		QSet<QString> removed;
		auto known = [&](const QString& cid) -> const UserRow* {
			if(removed.contains(cid)) {
				return nullptr;
			}
			const auto it = added.constFind(cid);
			return it != added.constEnd() ? &it.value() : model->find(cid);
		};
		for(const auto& op : operations) {
			if(!op.announce) {
				continue;
			}
			if(op.kind == UserOp::Upsert) {
				if(!known(op.row.cid)) {
					if(!op.row.hidden && wanted(op.row)) {
						joins << tr("Joins: %1").arg(op.row.nick);
					}
					added.insert(op.row.cid, op.row);
					removed.remove(op.row.cid);
				}
			} else if(op.kind == UserOp::Remove) {
				if(const auto* row = known(op.row.cid)) {
					if(wanted(*row)) {
						joins << tr("Parts: %1").arg(row->nick);
					}
					added.remove(op.row.cid);
					removed.insert(op.row.cid);
				}
			}
		}
	}
	model->apply(operations);
	// (Thousands can come at once, when hubs lose each other or by malice, and each is a line in the log on the disk too: those that there
	// is no time for follow little by little.)
	QElapsedTimer spent;
	spent.start();
	ChatLine line;
	line.kind = ChatLine::Status;
	line.time = QDateTime::currentSecsSinceEpoch();
	for(const auto& text : std::as_const(joins)) {
		line.text = text;
		if(spent.hasExpired(WorkQueue::Slice) || comings->busy()) {
			comings->addLine(std::string(), static_cast<size_t>(text.size()), [this, line] {
				addLine(line);
				Q_EMIT activity();
			});
		} else {
			addLine(line);
			Q_EMIT activity();
		}
	}
	refreshHeader();
	if(!statusTimer->isActive()) {
		statusTimer->start();
	}
	Q_EMIT userCountChanged(model->userCount());
}

void HubWidget::onPassword() {
	// A password that is already known (the favorite hub's, or one typed earlier this session) is sent without asking,
	// as the Windows window does; the core forgets it when the hub says it is wrong, and then the question comes.
	const auto stored = hub->password();
	if(!stored.isEmpty()) {
		passwordGiven();
		hub->sendPassword(stored);
		note(ChatLine::Status, tr("Stored password sent..."));
		return;
	}
	if(waitingForPassword) {
		return;
	}
	waitingForPassword = true;
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::PROMPT_PASSWORD)) {
		login->ask(hub->myNick(), isVisible() && window()->isActiveWindow());
	} else {
		// No box (the setting): the message box holds the command for the user to finish, as in the Windows window.
		input->setText(QStringLiteral("/password "));
		input->setFocus();
	}
	Q_EMIT activity();
}

void HubWidget::passwordGiven() {
	waitingForPassword = false;
	login->done();
}

void HubWidget::submit(const QString& text) {
	input->setText(text);
	onReturn();
}

void HubWidget::onReturn() {
	const QString line = input->take();
	if(line.isEmpty()) {
		return;
	}
	if(line.startsWith(QLatin1Char('/'))) {
		command(line);
		return;
	}
	if(waitingForPassword && !dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::PROMPT_PASSWORD)) {
		// The command was taken away from in front of the password, which would have gone to the chat for all to read.
		note(ChatLine::Status, tr("Don't remove /password before your password"));
		input->setText(QStringLiteral("/password "));
		input->setFocus();
		return;
	}
	if(!sendLine(line, false)) {
		// What was typed stays, to be sent when the hub is back.
		input->setText(line);
	}
}

bool HubWidget::sendLine(const QString& text, bool thirdPerson) {
	if(hub->say(text, thirdPerson)) {
		return true;
	}
	if(hub->state() == HubSession::Connected) {
		refuse(tr("Message not sent"), tr("The message could not be delivered because the hub connection changed."));
	} else {
		refuse(tr("Hub offline"), tr("The message cannot be delivered because the hub is offline."));
	}
	return false;
}

void HubWidget::refuse(const QString& title, const QString& text) {
	statusOnly(text);
	if(isVisible()) {
		QToolTip::showText(input->mapToGlobal(QPoint(8, 0)), QStringLiteral("<b>") + title.toHtmlEscaped() + QStringLiteral("</b><br>") + text.toHtmlEscaped(), input, QRect(), 6000);
	}
}

QString HubWidget::richFailure(HubSession::RichResult result, bool report) {
	switch(result) {
	case HubSession::RichResult::Sent:
		break;
	case HubSession::RichResult::Unsupported:
		return report ? tr("RTF0 is disabled or unsupported by this hub. The message was not sent; use the command without rtf for plain text.")
			: tr("RTF0 is disabled or unsupported by this hub. The message was not sent.");
	case HubSession::RichResult::Invalid:
		return report ? tr("The RTF0 message is too large or has no formatting, so it was not sent. Check the -rich layouts in StatsTemplates.txt.")
			: tr("The RTF0 message has no formatting, exceeds the size limit, contains non-magnet inline media, or references an attachment that is not available in this hub's share. It was not sent.");
	case HubSession::RichResult::Failed:
		return report ? tr("The message could not be sent because the hub connection changed.")
			: tr("The RTF0 message or one of its attachments became unavailable before it could be sent.");
	}
	return QString();
}

void HubWidget::sendRichLine(const QString& text, bool report) {
	const auto failure = richFailure(hub->sayRich(text), report);
	if(!failure.isEmpty()) {
		note(ChatLine::Status, failure);
	}
}

void HubWidget::updateRichText() {
	const bool connected = hub->state() == HubSession::Connected;
	const bool rich = hub->supportsRichText() && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ENABLE_RICH_TEXT);
	rtfButton->setVisible(rich);
	drops->setRoute(hub->clientUrl(), QString(), connected, connected && rich);
}

void HubWidget::openRichEditor() {
	// Hidden is what the button was made: it is not shown while its tab is behind another one.
	if(rtfButton->isHidden()) {
		return;
	}
	RichTextEditorDialog::editAndSend(this, input, hub->clientUrl(), QString(), [this](const QString& text, QString& reason) {
		const auto result = hub->sayRich(text);
		reason = richFailure(result, false);
		return result == HubSession::RichResult::Sent;
	});
}

void HubWidget::command(const QString& line) {
	QString cmd, param;
	ChatCommands::split(line, cmd, param);
	auto is = [&cmd](const char* name) { return cmd.compare(QLatin1String(name), Qt::CaseInsensitive) == 0; };
	auto* settings = dcpp::SettingsManager::getInstance();

	if(hub->pluginCommand(line)) {
		// A plugin took it.
		return;
	}

	const auto result = ChatCommands::check(line, hub->url());
	if(result.handled) {
		if(!result.search.isEmpty()) {
			Q_EMIT searchRequested(result.search, hub->url());
		}
		if(result.lock) {
			Q_EMIT lockRequested();
		}
		if(!result.frame.isEmpty()) {
			Q_EMIT frameRequested(result.frame);
		}
		if(!result.message.isEmpty()) {
			if(result.richText) {
				// A report written in Markdown (/stats rtf): the same checks as /rtf.
				sendRichLine(result.message, true);
			} else {
				sendLine(result.message, result.thirdPerson);
			}
		}
		if(!result.status.isEmpty()) {
			note(ChatLine::Status, result.status);
		}
	} else if(is("clear")) {
		const int keep = param.toInt();
		clearChat(keep);
	} else if(is("f")) {
		if(param.isEmpty()) {
			chat->askFind();
		} else {
			chat->findText(param);
		}
	} else if(is("info")) {
		tell(QStringLiteral("\n") + hub->info(model->userCount()).join(QLatin1Char('\n')));
	} else if(is("join")) {
		if(param.isEmpty()) {
			note(ChatLine::Status, tr("Specify a server to connect to"));
		} else if(settings->get(dcpp::SettingsManager::JOIN_OPEN_NEW_WINDOW)) {
			Q_EMIT joinRequested(param);
		} else {
			redirect(param);
		}
	} else if(is("password")) {
		if(waitingForPassword) {
			hub->sendPassword(param);
			passwordGiven();
		} else {
			note(ChatLine::Status, tr("The hub is not asking for a password"));
		}
	} else if(is("showjoins")) {
		hub->setShowJoins(!hub->showJoins());
		note(ChatLine::Status, hub->showJoins() ? tr("Join/part showing on") : tr("Join/part showing off"));
	} else if(is("favshowjoins")) {
		hub->setFavShowJoins(!hub->favShowJoins());
		note(ChatLine::Status, hub->favShowJoins() ? tr("Join/part of favorite users showing on") : tr("Join/part of favorite users showing off"));
	} else if(is("close")) {
		Q_EMIT closeRequested();
	} else if(is("userlist")) {
		setUsersShown(!usersShown());
	} else if(is("conn") || is("connection")) {
		tell(qs(dcpp::ConnectivityManager::getInstance()->getInformation()));
	} else if(is("favorite") || is("fav")) {
		addAsFavorite();
	} else if(is("removefavorite") || is("removefav")) {
		removeFavoriteHub();
	} else if(is("getlist")) {
		if(const auto* user = model->findByNick(param.trimmed())) {
			Q_EMIT fileListRequested(*user, hub->url());
		}
	} else if(is("ignore") || is("unignore")) {
		if(const auto* user = model->findByNick(param.trimmed())) {
			useractions::setIgnored(user->cid, hub->url(), is("ignore"));
		}
	} else if(is("log")) {
		if(param.isEmpty()) {
			openLog(false);
		} else if(param.compare(QLatin1String("status"), Qt::CaseInsensitive) == 0) {
			openLog(true);
		}
	} else if(is("topic")) {
		note(ChatLine::Status, tr("Current hub topic: %1").arg(hub->hubDescription()));
	} else if(is("help")) {
		const bool brief = param.compare(QLatin1String("brief"), Qt::CaseInsensitive) == 0;
		if(brief) {
			tell(tr("Keyboard commands:") + QLatin1Char('\n') + ChatCommands::briefCommands()
				+ QStringLiteral(", /join <hub-ip>, /showjoins, /favshowjoins, /close, /userlist, /conn[ection], /fav[orite], /removefav[orite], /info, "
					"/pm <user> [message], /getlist <user>, /ignore <user>, /unignore <user>, /log <status, system, downloads, uploads>, /topic, "
					"/rtf <message>, /bbs, /reconnect, /disconnect")
				+ ChatCommands::pluginCommands(true));
		} else {
			tell(tr("Keyboard commands:") + QLatin1Char('\n') + ChatCommands::descriptiveCommands()
				+ QStringLiteral("\n/join <hub-ip>\n\t") + tr("Joins <hub-ip>. See also Open new window when using /join.")
				+ QStringLiteral("\n/showjoins\n\t") + tr("Toggles the displaying of users joining the hub. This only takes effect for freshly-arriving users.")
				+ QStringLiteral("\n/favshowjoins\n\t") + tr("Toggles the displaying of favorite users joining the hub. Does not require /showjoins to be enabled.")
				+ QStringLiteral("\n/userlist\n\t") + tr("Toggles visibility of the list of users for the current hub.")
				+ QStringLiteral("\n/connection\n/conn\n\t") + tr("Displays the connectivity status information, auto detected or manually chosen connection mode, IP and ports that NoxDC++ is currently using for connections with all users.")
				+ QStringLiteral("\n/favorite\n/fav\n\t") + tr("Adds the current hub (along with your nickname and password, if used) to the list of Favorite Hubs.")
				+ QStringLiteral("\n/removefavorite\n/removefav\n\t") + tr("Removes the current hub from the list of Favorite Hubs.")
				+ QStringLiteral("\n/pm <user> [message]\n\t") + tr("Opens a private message window to the user, and optionally sends the message, if one was specified.")
				+ QStringLiteral("\n/getlist <user>\n\t") + tr("Adds the user's list to the Download Queue.")
				+ QStringLiteral("\n/ignore <user>\n\t") + tr("Adds a user matching definition (or modifies an existing one, if possible) to ignore chat messages from the specified user.")
				+ QStringLiteral("\n/unignore <user>\n\t") + tr("Adds a user matching definition (or modifies an existing one, if possible) to stop ignoring chat messages from the specified user.")
				+ QStringLiteral("\n/topic\n\t") + tr("Prints the current hub's topic. Useful if you want to copy the topic or it contains a link you'd like to easily open.")
				+ QStringLiteral("\n/rtf <message>\n\t") + tr("Sends CommonMark rich text when this hub has negotiated ADC RTF0. Attachments and inline media must use ADC magnet URIs.")
				+ QStringLiteral("\n/bbs [help|<board>|read|post|reply|withdraw|subscribe|leave]\n\t") + tr("Lists and interacts with durable ADC BBS0 bulletin boards. Use /bbs help for syntax.")
				+ QStringLiteral("\n/reconnect, /rc\n\t") + tr("Connects to the hub again.")
				+ QStringLiteral("\n/disconnect\n\t") + tr("Leaves the hub.")
				+ ChatCommands::pluginCommands(false));
		}
	} else if(is("bbs")) {
		bbs->command(param);
	} else if(is("rtf")) {
		if(param.trimmed().isEmpty()) {
			note(ChatLine::Status, tr("Usage: /rtf <message>"));
		} else {
			sendRichLine(param, false);
		}
	} else if(is("pm")) {
		const auto space = param.indexOf(QLatin1Char(' '));
		const QString nick = space < 0 ? param.trimmed() : param.left(space);
		const QString message = space < 0 ? QString() : param.mid(space + 1);
		if(const auto* user = model->findByNick(nick)) {
			Q_EMIT privateChatRequested(*user);
			if(!message.isEmpty()) {
				Q_EMIT privateMessageToSend(*user, message);
			}
		} else if(!nick.isEmpty()) {
			note(ChatLine::Error, tr("There is no user named %1 in this hub.").arg(nick));
		}
	} else if(is("reconnect") || is("rc")) {
		hub->reconnect();
	} else if(is("disconnect")) {
		hub->setAutoReconnect(false);
		hub->disconnectNow();
	} else if(settings->get(dcpp::SettingsManager::SEND_UNKNOWN_COMMANDS)) {
		sendLine(line, false);
	} else {
		note(ChatLine::Status, tr("Unknown command: %1").arg(cmd));
	}
}

bool HubWidget::isFavorite() const {
	return dcpp::FavoriteManager::getInstance()->isFavoriteHub(ss(hub->url()));
}

void HubWidget::addAsFavorite() {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	if(favorites->getFavoriteHubEntry(ss(hub->url()))) {
		note(ChatLine::Status, tr("Hub already exists as a favorite"));
		return;
	}
	dcpp::FavoriteHubEntry entry;
	entry.setServer(ss(hub->url()));
	entry.setName(ss(hub->hubName()));
	entry.setTabText(ss(temporaryTabText));
	entry.setHubDescription(ss(hub->hubDescription()));
	entry.get(dcpp::HubSettings::UserIconSize) = userIconSizeOverride();
	if(!hub->password().isEmpty()) {
		entry.setPassword(ss(hub->password()));
	}
	favorites->addFavorite(entry);
	note(ChatLine::Status, tr("Favorite hub added"));
}

void HubWidget::removeFavoriteHub() {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	if(auto* entry = favorites->getFavoriteHubEntry(ss(hub->url()))) {
		favorites->removeFavorite(entry);
		note(ChatLine::Status, tr("Favorite hub removed"));
	} else {
		note(ChatLine::Status, tr("This hub is not a favorite hub"));
	}
}

void HubWidget::askTabText() {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto address = hub->url();
	auto* favorite = favorites->getFavoriteHubEntry(ss(address));
	bool ok = false;
	QString text = QInputDialog::getText(this, tr("Set tab text"), tr("Tab text (leave blank to use the hub name)"), QLineEdit::Normal,
		favorite ? qs(favorite->getTabText()) : temporaryTabText, &ok).trimmed();
	if(!ok || hub->url() != address) {
		return;
	}
	// Recheck after the dialog: favorites can change while it is open.
	favorite = favorites->getFavoriteHubEntry(ss(address));
	if(favorite) {
		favorites->editFavorite(favorite, [&text](dcpp::FavoriteHubEntry& e) { e.setTabText(ss(text)); });
	} else {
		temporaryTabText = text;
	}
	Q_EMIT titleChanged(title());
}

void HubWidget::copyAddress(bool keyprint) {
	QApplication::clipboard()->setText(keyprint ? hub->addressWithKeyprint() : hub->url());
}

void HubWidget::openLog(bool status) {
	QDesktopServices::openUrl(QUrl::fromLocalFile(hub->logPath(status)));
}

bool HubWidget::usersShown() const {
	return showUsersBox->isChecked();
}

void HubWidget::setUsersShown(bool shown) {
	showUsersBox->setChecked(shown);
	usersPane->setVisible(shown);
	placeBbsButton();
	refreshStatus();
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::GET_USER_INFO, shown);
}

void HubWidget::redirect(const QString& target) {
	QString reason;
	if(!hub->redirect(target, reason)) {
		note(ChatLine::Status, reason);
		return;
	}
	temporaryTabText.clear();
	Q_EMIT titleChanged(title());
}

void HubWidget::onRedirect(const QString& target, bool downgrade) {
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::AUTO_FOLLOW) && !downgrade) {
		redirect(target);
		return;
	}
	ChatLine line;
	line.kind = ChatLine::Status;
	line.time = QDateTime::currentSecsSinceEpoch();
	line.text = downgrade
		? tr("Received a redirect request to %1, which is not encrypted, click here to follow it").arg(QLatin1Char('<') + target + QLatin1Char('>'))
		: tr("Received a redirect request to %1, click here to follow it").arg(QLatin1Char('<') + target + QLatin1Char('>'));
	line.link = QStringLiteral("redirect:") + target;
	addLine(line);
}

void HubWidget::onAnchor(const QUrl& url) {
	if(url.scheme() == QLatin1String("redirect")) {
		redirect(url.toString().mid(static_cast<qsizetype>(QStringLiteral("redirect:").size())));
		return;
	}
	Q_EMIT linkActivated(url);
}

void HubWidget::fillTabMenu(QMenu* menu) {
	if(!isFavorite()) {
		menu->addAction(resIcon("FavoriteHubs"), tr("Add To &Favorites"), this, [this] { addAsFavorite(); });
	}
	menu->addAction(tr("Set tab &text..."), this, [this] { askTabText(); });
	menu->addAction(resIcon("Reconnect"), tr("&Reconnect"), this, [this] { hub->reconnect(); });
	menu->addAction(tr("Copy &address to clipboard"), this, [this] { copyAddress(false); });
	if(!hub->addressWithKeyprint().isEmpty()) {
		menu->addAction(tr("Copy address with &keyprint to clipboard"), this, [this] { copyAddress(true); });
	}
	menu->addAction(resIcon("Search"), tr("&Search hub"), this, [this] { Q_EMIT searchRequested(QString(), hub->url()); });
	menu->addAction(resIcon("HubOff"), tr("&Disconnect"), this, [this] {
		hub->setAutoReconnect(false);
		hub->disconnectNow();
	});
	addHubCommands(menu);
}

void HubWidget::addHubCommands(QMenu* menu) {
	addUserCommands(menu, dcpp::UserCommand::CONTEXT_HUB, QStringList(hub->url()), this,
		[this](const dcpp::UserCommand& command, const LineParams& params) { hub->sendCommand(command, params); });
	// What plugins add to the menu of a hub.
	if(const auto* client = hub->coreClient()) {
		PluginUiQt::addMenuItems(menu, DCAPI2_MENU_HUB, dcpp::PluginManager::hubId(*client));
	}
}

QStringList HubWidget::nicks() const {
	QStringList result;
	for(int i = 0; i < model->rowCount(); ++i) {
		result << model->at(i)->nick;
	}
	return result;
}

namespace {

/** [TAG]nick without the tag; the nick as it is when that would leave nothing. */
QString stripNick(const QString& nick) {
	if(!nick.startsWith(QLatin1Char('['))) {
		return nick;
	}
	const auto end = nick.indexOf(QLatin1Char(']'));
	if(end >= 0 && end + 1 < nick.size()) {
		return nick.mid(end + 1);
	}
	return nick;
}

} // namespace

void HubWidget::completeNick(bool backwards) {
	const QString text = input->text();
	int start = static_cast<int>(text.lastIndexOf(QRegularExpression(QStringLiteral("[ \n\t]")))) + 1;
	if(completePrefix.isEmpty()) {
		completePrefix = text.mid(start);
		if(completePrefix.isEmpty()) {
			return;
		}
		table->clearSelection();
	}

	if(inCompletion) {
		// Pressed Tab a second time: the nicks that match are listed.
		QStringList whole;
		for(int i = 0; i < completeNicks.size(); i += 2) {
			whole << completeNicks[i];
		}
		note(ChatLine::Status, whole.join(QLatin1Char(' ')));
		inCompletion = false;
		return;
	}

	// First Tab: the nick is extended as far as all the nicks that start so are the same.
	QString maxPrefix;
	completeNicks.clear();
	for(const auto& whole : nicks()) {
		QString nick = whole, previous;
		do {
			if(nick.size() >= completePrefix.size() && nick.startsWith(completePrefix, Qt::CaseInsensitive)) {
				if(maxPrefix.isEmpty()) {
					maxPrefix = nick;
				}
				completeNicks << nick << whole;
				int common = 0;
				const int limit = static_cast<int>(qMin(maxPrefix.size(), nick.size()));
				while(common < limit && maxPrefix[common].toLower() == nick[common].toLower()) {
					++common;
				}
				maxPrefix.truncate(common);
			}
			previous = nick;
			nick = stripNick(nick);
		} while(previous != nick);
	}
	if(completeNicks.isEmpty()) {
		return;
	}

	// A single match is chosen in the list of users.
	if(usersShown() && completeNicks.size() == 2) {
		const auto matches = proxy->match(proxy->index(0, UserModel::Nick), Qt::DisplayRole, completeNicks[1], 1, Qt::MatchFixedString);
		if(!matches.isEmpty()) {
			table->selectRow(matches.front().row());
			table->scrollTo(matches.front());
		}
	}
	// Shift keeps the whole nick; Tab drops the tag in front of it.
	input->setText(text.left(start) + (backwards ? maxPrefix : stripNick(maxPrefix)));
	inCompletion = true;
}

void HubWidget::mention(const QStringList& nicks) {
	if(nicks.isEmpty()) {
		return;
	}
	input->setText(input->text() + nicks.join(QStringLiteral(", ")) + QStringLiteral(": "));
	input->setFocus();
}

void HubWidget::onUserDoubleClicked(const QModelIndex& modelIndex) {
	if(const auto* row = model->at(proxy->mapToSource(modelIndex).row())) {
		activateUser(*row);
	}
}

void HubWidget::activateUser(const UserRow& user) {
	switch(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::USER_DOUBLE_CLICK)) {
	case dcpp::SettingsManager::USER_DOUBLE_CLICK_BROWSE_LIST:
		useractions::getList(user.cid, hub->url(), true);
		break;
	case dcpp::SettingsManager::USER_DOUBLE_CLICK_PRIVATE_MESSAGE:
		Q_EMIT privateChatRequested(user);
		break;
	case dcpp::SettingsManager::USER_DOUBLE_CLICK_MENTION:
		mention({ user.nick });
		break;
	default:
		useractions::getList(user.cid, hub->url(), false);
		break;
	}
}

QVector<UserRow> HubWidget::selectedUsers() const {
	QVector<UserRow> users;
	const auto rows = table->selectionModel()->selectedRows();
	for(const auto& proxyIndex: rows) {
		if(const auto* row = model->at(proxy->mapToSource(proxyIndex).row())) {
			users.push_back(*row);
		}
	}
	return users;
}

QMenu* HubWidget::makeMenu(const QVector<UserRow>& users) {
	UserMenuActions actions;
	actions.privateMessage = [this](const UserRow& user) { Q_EMIT privateChatRequested(user); };
	actions.mention = [this](const QStringList& nicks) { mention(nicks); };
	auto* menu = makeUserMenu(this, hub->url(), users, actions);
	if(!users.isEmpty()) {
		setMenuTitle(menu, users.size() == 1 ? UserModel::iconOf(users.front()) : resIcon("Users"), users.size() == 1 ? users.front().nick : tr("%1 users").arg(users.size()));
	}
	// What the hub's commands for users do to each of the chosen users.
	addUserCommands(menu, dcpp::UserCommand::CONTEXT_USER, QStringList(hub->url()), this,
		[this, users](const dcpp::UserCommand& command, const LineParams& params) {
			for(const auto& user: users) {
				sendUserCommand(user.cid, hub->url(), command, params);
			}
		});
	// What plugins add to the menu of a user (for one user at a time, as the items name the user they were chosen for).
	if(users.size() == 1 && hub->coreClient() && PluginUiQt::hasMenuItems(DCAPI2_MENU_USER)) {
		PluginUiQt::addMenuItems(menu, DCAPI2_MENU_USER, dcpp::PluginManager::hubId(*hub->coreClient()),
			dcpp::PluginManager::getInstance()->userIdOf(dcpp::CID(ss(users.front().cid)), ss(hub->url())));
	}
	return menu;
}

QMenu* HubWidget::userMenuFor(const QStringList& nicks) {
	QVector<UserRow> users;
	for(const auto& nick: nicks) {
		if(const auto* row = model->findByNick(nick)) {
			users.push_back(*row);
		}
	}
	return makeMenu(users);
}

void HubWidget::onUserMenu(const QPoint& position) {
	// The right button on a row that is not chosen chooses it (alone), as in any list.
	const auto under = table->indexAt(position);
	if(under.isValid() && !table->selectionModel()->isRowSelected(under.row(), QModelIndex())) {
		table->selectRow(under.row());
	}
	const auto users = selectedUsers();
	if(users.isEmpty()) {
		return;
	}
	std::unique_ptr<QMenu> menu(makeMenu(users));
	menu->exec(table->viewport()->mapToGlobal(position));
}

} // namespace nox
