/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "MainWindow.h"

#include "ClickLabel.h"
#include "Core.h"
#include "Convert.h"
#include "CoreHost.h"
#include "Limiter.h"
#include "MainToolBar.h"
#include "Notifications.h"
#include "Tray.h"
#include "frames/ADLSearchFrame.h"
#include "frames/FavHubsFrame.h"
#include "frames/FavoriteEvents.h"
#include "frames/FileListFrame.h"
#include "frames/FinishedFrame.h"
#include "frames/NotepadFrame.h"
#include "frames/StatsFrame.h"
#include "frames/SystemLogFrame.h"
#include "frames/UsersFrame.h"
#include "settings/HashProgressDialog.h"
#include "frames/Frame.h"
#include "frames/MagnetDialog.h"
#include "frames/MessageOutboxDialog.h"
#include "frames/PublicHubsFrame.h"
#include "frames/QueueFrame.h"
#include "frames/SearchFrame.h"
#include "frames/TextFrame.h"
#include "TabStyle.h"
#include "TransferView.h"
#include "HubWidget.h"
#include "PmWidget.h"
#include "PrivateChats.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "settings/SettingsApply.h"
#include "settings/SettingsDialog.h"
#include "UserActions.h"
#include "UserModel.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFileInfo>
#include <QKeyEvent>
#include <QGuiApplication>
#include <QPointer>
#include <QWindowStateChangeEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QDockWidget>
#include <QInputDialog>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QSettings>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>

#include <dcpp/core/version.h>
#include <dcpp/events/LogMessage.h>
#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/filelist/DirectoryListing.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/recents/WindowManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/download/Download.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace {

QIcon dot(const QColor& color) {
	QPixmap pixmap(14, 14);
	pixmap.fill(Qt::transparent);
	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	painter.setBrush(color);
	painter.drawEllipse(2, 2, 10, 10);
	return QIcon(pixmap);
}

QString speedText(qint64 bytesPerSecond) {
	return QLocale().formattedDataSize(bytesPerSecond, 1, QLocale::DataSizeIecFormat) + QStringLiteral("/s");
}

} // namespace

/** What the queue tells that the window acts on: a file fetched only to be read is shown in a text window. */
class MainWindow::QueueListener : public dcpp::QueueManagerListener {
public:
	explicit QueueListener(MainWindow* window) : window(window) { dcpp::QueueManager::getInstance()->addListener(this); }
	~QueueListener() override { dcpp::QueueManager::getInstance()->removeListener(this); }

private:
	void on(dcpp::QueueManagerListener::Finished, dcpp::QueueItem* qi, const std::string& dir, int64_t speed) noexcept override {
		// A file that is not a file list is a download that is done, whoever asked for it.
		if(!qi->isSet(dcpp::QueueItem::FLAG_USER_LIST)) {
			const auto target = qs(qi->getTarget());
			QMetaObject::invokeMethod(window, [w = window, target] { w->downloadFinished(target); }, Qt::QueuedConnection);
		}
		if(!qi->isSet(dcpp::QueueItem::FLAG_CLIENT_VIEW)) {
			return;
		}
		if(qi->isSet(dcpp::QueueItem::FLAG_USER_LIST)) {
			// A file list we asked to see: its window opens.
			const auto downloads = qi->getDownloads();
			if(downloads.empty()) {
				return;
			}
			const auto file = qs(qi->getListName());
			const auto folder = qs(dir);
			const auto user = downloads.front()->getHintedUser();
			const auto cid = qs(user.user->getCID().toBase32());
			const auto hub = qs(user.hint);
			const auto nick = qs(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(user.user->getCID())));
			QMetaObject::invokeMethod(window, [w = window, file, folder, cid, hub, nick, speed] {
				QPointer<FileListFrame> frame = w->openFileList(file, folder, cid, hub, nick, speed, false);
				notifications::notify(notifications::FinishedList, QFileInfo(file).fileName(), [w, frame] {
					if(frame) {
						w->showPage(frame);
					}
				});
			}, Qt::QueuedConnection);
		} else if(qi->isSet(dcpp::QueueItem::FLAG_TEXT)) {
			const auto file = qs(qi->getTarget());
			QMetaObject::invokeMethod(window, [w = window, file] { w->openText(file, true); }, Qt::QueuedConnection);
		}
	}

	void on(dcpp::QueueManagerListener::PartialList, const dcpp::HintedUser& user, const std::string& text) noexcept override {
		const auto cid = qs(user.user->getCID().toBase32());
		const auto hub = qs(user.hint);
		const auto xml = qs(text);
		QMetaObject::invokeMethod(window, [w = window, cid, hub, xml] { w->openPartialList(cid, hub, xml); }, Qt::QueuedConnection);
	}

	MainWindow* window;
};

MainWindow::MainWindow(CoreHost* core, QWidget* parent) : QMainWindow(parent), core(core) {
	setWindowTitle(QStringLiteral("NoxDC++"));
	resize(1100, 720);

	tabs = new QTabWidget(this);
	tabs->setTabsClosable(true);
	tabs->setMovable(true);
	tabs->setDocumentMode(true);
	MarkedTabStyle::install(tabs->tabBar());
	setCentralWidget(tabs);

	chats = std::make_unique<PrivateChats>();
	connect(chats.get(), &PrivateChats::direct, this, &MainWindow::onDirectMessage);
	connect(chats.get(), &PrivateChats::peerEvent, this, [this](const QString& cid, PrivateChats::PeerEvent event) {
		if(auto* chat = privateTab(cid)) {
			chat->peerEvent(event);
		}
	});

	// The transfers, under the tabs and above the log.
	transferView = new TransferView(this);
	transfersDock = new QDockWidget(tr("Transfers"), this);
	transfersDock->setObjectName(QStringLiteral("transfersDock"));
	transfersDock->setWidget(transferView);
	addDockWidget(Qt::BottomDockWidgetArea, transfersDock);
	connect(transferView, &TransferView::privateChatRequested, this, [this](const QString& cid, const QString& hub, const QString& nick) { openPrivate(cid, hub, nick); });
	connect(transferView, &TransferView::searchRequested, this, [this](const QString& what, int kind, const QString& where) { openSearchFor(what, where, kind); });

	queueListener = std::make_unique<QueueListener>(this);
	useractions::setOwnListOpener([this] { openOwnList(); });
	favoriteEvents = std::make_unique<FavoriteEvents>();
	connect(favoriteEvents.get(), &FavoriteEvents::favoritesChanged, this, &MainWindow::refreshHubTabs);

	auto* file = menuBar()->addMenu(tr("&File"));
	auto* connectAction = file->addAction(resIcon("HubOn"), tr("&Quick connect..."), this, &MainWindow::connectToHub);
	connectAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
	auto* groupAction = file->addAction(resIcon("FavoriteHubs"), tr("Connect to a favorite hub &group..."), this, &MainWindow::connectToGroup);
	groupAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
	file->addSeparator();
	auto* openList = file->addAction(resIcon("OpenFileList"), tr("Open file list..."), this, &MainWindow::chooseFileList);
	openList->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));
	file->addAction(resIcon("OpenOwnFileList"), tr("Open own list"), this, [this] { openOwnList(); });
	file->addAction(tr("Match downloaded lists"), this, &MainWindow::matchDownloadedLists);
	auto* refreshAction = file->addAction(resIcon("Refresh"), tr("Refresh file list"), this, &MainWindow::refreshShare);
	refreshAction->setShortcuts({ QKeySequence(Qt::Key_F5), QKeySequence(Qt::CTRL | Qt::Key_E) });
	file->addSeparator();
	file->addAction(resIcon("OpenDLDir"), tr("Open downloads directory"), this, &MainWindow::openDownloads);
	file->addSeparator();
	auto* reconnect = file->addAction(resIcon("Reconnect"), tr("&Reconnect"), this, &MainWindow::reconnectCurrentHub);
	reconnect->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
	file->addSeparator();
	auto* privateChat = file->addAction(resIcon("TrayPM"), tr("Send a &private message..."), this, &MainWindow::privateChatWith);
	privateChat->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
	file->addSeparator();
	auto* settingsAction = file->addAction(resIcon("Settings"), tr("Settings"), this, &MainWindow::openSettings);
	settingsAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F3));
	file->addSeparator();
	auto* close = file->addAction(tr("&Close tab"), this, &MainWindow::closeCurrentTab);
	close->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_W));
	file->addSeparator();
	auto* quit = file->addAction(resIcon("Exit"), tr("E&xit"), this, &QWidget::close);
	quit->setShortcut(QKeySequence(Qt::ALT | Qt::Key_F4));

	auto* view = menuBar()->addMenu(tr("&View"));
	auto addFrameAction = [this, view](const QString& text, const char* icon, const QString& id, const QKeySequence& keys) {
		auto* action = view->addAction(resIcon(icon), text, this, [this, id] { openFrame(id); });
		action->setShortcut(keys);
		action->setCheckable(true);
		viewActions.insert(id, action);
	};
	view->addAction(resIcon("TrayPM"), tr("Message outbox..."), this, &MainWindow::showOutbox);
	addFrameAction(tr("&Public Hubs"), "PublicHubs", QString::fromLatin1(PublicHubsFrame::id), QKeySequence(Qt::CTRL | Qt::Key_P));
	addFrameAction(tr("&Favorite Hubs"), "FavoriteHubs", QString::fromLatin1(FavHubsFrame::id), QKeySequence(Qt::CTRL | Qt::Key_H));
	addFrameAction(tr("&Users"), "Users", QString::fromLatin1(UsersFrame::id), QKeySequence(Qt::CTRL | Qt::Key_U));
	view->addSeparator();
	addFrameAction(tr("&Download Queue"), "Queue", QString::fromLatin1(QueueFrame::id), QKeySequence(Qt::CTRL | Qt::Key_D));
	addFrameAction(tr("Finished Downloads"), "FinishedDL", QString::fromLatin1(FinishedFrame::idOf(false)), QKeySequence());
	addFrameAction(tr("Finished Uploads"), "FinishedUL", QString::fromLatin1(FinishedFrame::idOf(true)), QKeySequence());
	view->addSeparator();
	auto* searchAction = view->addAction(resIcon("Search"), tr("&Search"), this, [this] { openSearch(QString(), QString()); });
	searchAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
	addFrameAction(tr("ADL Search"), "ADLSearch", QString::fromLatin1(ADLSearchFrame::id), QKeySequence());
	view->addSeparator();
	addFrameAction(tr("&Notepad"), "Notepad", QString::fromLatin1(NotepadFrame::id), QKeySequence(Qt::CTRL | Qt::Key_N));
	addFrameAction(tr("System Log"), "Logs", QString::fromLatin1(SystemLogFrame::id), QKeySequence(Qt::CTRL | Qt::Key_O));
	addFrameAction(tr("Network Statistics"), "NetStats", QString::fromLatin1(StatsFrame::id), QKeySequence());
	view->addSeparator();
	view->addAction(resIcon("Indexing"), tr("Indexing progress"), this, &MainWindow::showIndexing);
	view->addSeparator();
	menuBarAction = view->addAction(tr("Menu bar"), this, &MainWindow::switchMenuBar);
	menuBarAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
	toolbarAction = view->addAction(tr("Toolbar"), this, &MainWindow::switchToolbar);
	toolbarAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_1));
	auto* transfersAction = transfersDock->toggleViewAction();
	transfersAction->setText(tr("Transfer view"));
	transfersAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_2));
	view->addAction(transfersAction);
	statusAction = view->addAction(tr("Status bar"), this, &MainWindow::switchStatus);
	statusAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_3));
	for(auto* action: { menuBarAction, toolbarAction, statusAction }) {
		action->setCheckable(true);
	}

	auto* windows = menuBar()->addMenu(tr("&Window"));
	windows->addAction(resIcon("Reconnect"), tr("Reconnect disconnected hubs"), this, &MainWindow::reconnectDisconnected);
	windows->addSeparator();
	windows->addAction(resIcon("HubOn"), tr("Close all hubs"), this, [this] { closeHubs(false); });
	windows->addAction(resIcon("HubOff"), tr("Close disconnected hubs"), this, [this] { closeHubs(true); });
	windows->addAction(resIcon("FavoriteHubs"), tr("Close all hubs of a favorite group"), this, [this] {
		const auto group = chooseFavoriteGroup(tr("Close all hubs of a favorite group"));
		if(!group.isEmpty()) {
			closeHubGroup(group, false);
		}
	});
	windows->addAction(resIcon("FavoriteHubs"), tr("Close hubs not in a favorite group"), this, [this] {
		const auto group = chooseFavoriteGroup(tr("Close hubs not in a favorite group"));
		if(!group.isEmpty()) {
			closeHubGroup(group, true);
		}
	});
	windows->addSeparator();
	windows->addAction(resIcon("TrayPM"), tr("Close all PM windows"), this, [this] { closePrivateChats(false); });
	windows->addAction(resIcon("UserOff"), tr("Close all offline PM windows"), this, [this] { closePrivateChats(true); });
	windows->addSeparator();
	windows->addAction(resIcon("Directory"), tr("Close all file list windows"), this, &MainWindow::closeFileLists);
	windows->addSeparator();
	windows->addAction(resIcon("Search"), tr("Close all search windows"), this, &MainWindow::closeSearches);

	auto* help = menuBar()->addMenu(tr("&Help"));
	help->addAction(tr("&About NoxDC++"), this, &MainWindow::about);

	awayLabel = new ClickLabel(this);
	awayLabel->setCursor(Qt::ArrowCursor);
	awayLabel->setObjectName(QStringLiteral("awayLabel"));
	connect(awayLabel, &ClickLabel::doubleClicked, this, [this] {
		dcpp::Util::switchAway();
		refreshTotals();
	});
	// A double click on the message of the status bar opens the system log file, as in the Windows program.
	statusBar()->installEventFilter(this);
	hubsLabel = new QLabel(this);
	shareLabel = new QLabel(this);
	downLabel = new ClickLabel(this);
	upLabel = new ClickLabel(this);
	downLabel->setToolTip(tr("Click to set the download limit"));
	upLabel->setToolTip(tr("Click to set the upload limit"));
	for(auto* label: { downLabel, upLabel }) {
		const bool upload = label == upLabel;
		connect(label, &ClickLabel::clicked, this, [this, upload](const QPoint& at) {
			QMenu menu(this);
			fillLimiterMenu(&menu, upload, this);
			menu.exec(at);
		});
	}
	statusBar()->addPermanentWidget(awayLabel);
	statusBar()->addPermanentWidget(hubsLabel);
	statusBar()->addPermanentWidget(shareLabel);
	statusBar()->addPermanentWidget(downLabel);
	statusBar()->addPermanentWidget(upLabel);

	connect(tabs, &QTabWidget::tabCloseRequested, this, [this](int tab) { closeTab(tab); });
	tabs->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(tabs->tabBar(), &QWidget::customContextMenuRequested, this, &MainWindow::tabMenu);
	connect(tabs, &QTabWidget::currentChanged, this, &MainWindow::onCurrentChanged);
	connect(core, &CoreHost::logMessage, this, &MainWindow::onLog);

	timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &MainWindow::refreshTotals);
	timer->start(1000);
	refreshTotals();

	saveTimer = new QTimer(this);
	connect(saveTimer, &QTimer::timeout, this, [] { dcpp::SettingsManager::getInstance()->save(); });
	setSaveTimer();

	initTray();
	initToolbar();

	// The shortcuts of the menus work while the menu bar is hidden (it is a setting): the window has the actions, too.
	for(auto* menu: menuBar()->findChildren<QMenu*>()) {
		for(auto* action: menu->actions()) {
			if(!action->shortcut().isEmpty()) {
				addAction(action);
			}
		}
	}
	menuBar()->installEventFilter(this);
	for(auto* menu: menuBar()->findChildren<QMenu*>()) {
		connect(menu, &QMenu::aboutToHide, this, [this] { QTimer::singleShot(0, this, &MainWindow::hideTemporaryMenu); });
	}

	QSettings settings(settingsPath(), QSettings::IniFormat);
	restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
	restoreState(settings.value(QStringLiteral("windowState")).toByteArray());

	// What the View menu chose is a setting (as in the Windows program), not part of the saved state of the window.
	auto* manager = dcpp::SettingsManager::getInstance();
	menuBar()->setVisible(manager->get(dcpp::SettingsManager::SHOW_MENU_BAR));
	menuBarAction->setChecked(manager->get(dcpp::SettingsManager::SHOW_MENU_BAR));
	toolbar->setVisible(manager->get(dcpp::SettingsManager::SHOW_TOOLBAR));
	toolbarAction->setChecked(manager->get(dcpp::SettingsManager::SHOW_TOOLBAR));
	statusBar()->setVisible(manager->get(dcpp::SettingsManager::SHOW_STATUSBAR));
	statusAction->setChecked(manager->get(dcpp::SettingsManager::SHOW_STATUSBAR));
	transfersDock->setVisible(manager->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW));
	connect(transfersAction, &QAction::toggled, this, [](bool shown) {
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::SHOW_TRANSFERVIEW, shown);
	});
}

MainWindow::~MainWindow() {
	notifications::setBalloon(nullptr, nullptr);
	useractions::setOwnListOpener(nullptr);
	for(auto& matcher : matchers) {
		if(matcher.joinable()) {
			matcher.join();
		}
	}
}

QString MainWindow::settingsPath() const {
	return core->configDir() + QStringLiteral("qt-ui.ini");
}

HubWidget* MainWindow::hubAt(int tab) const {
	return qobject_cast<HubWidget*>(tabs->widget(tab));
}

QVector<HubWidget*> MainWindow::hubs() const {
	QVector<HubWidget*> result;
	for(int i = 0; i < tabs->count(); ++i) {
		if(auto* hub = hubAt(i)) {
			result.push_back(hub);
		}
	}
	return result;
}

PmWidget* MainWindow::privateAt(int tab) const {
	return qobject_cast<PmWidget*>(tabs->widget(tab));
}

QVector<PmWidget*> MainWindow::privateChats() const {
	QVector<PmWidget*> result;
	for(int i = 0; i < tabs->count(); ++i) {
		if(auto* chat = privateAt(i)) {
			result.push_back(chat);
		}
	}
	return result;
}

PmWidget* MainWindow::privateTab(const QString& cid) const {
	for(auto* chat: privateChats()) {
		if(chat->cid() == cid) {
			return chat;
		}
	}
	return nullptr;
}

HubWidget* MainWindow::openHub(const QString& address) {
	const QString url = address.trimmed();
	if(url.isEmpty()) {
		return nullptr;
	}
	for(auto* existing: hubs()) {
		if(existing->url().compare(url, Qt::CaseInsensitive) == 0) {
			tabs->setCurrentWidget(existing);
			return existing;
		}
	}

	HubWidget* hub = nullptr;
	try {
		hub = new HubWidget(url, tabs);
	} catch(const std::exception& e) {
		QMessageBox::warning(this, tr("Connect to hub"), tr("The hub %1 cannot be opened: %2").arg(url, qs(e.what())));
		return nullptr;
	}
	connect(hub, &HubWidget::titleChanged, this, [this, hub] { updateTab(hub); });
	connect(hub, &HubWidget::activity, this, [this, hub] { markTab(hub, dcpp::SettingsManager::BOLD_HUB); });
	connect(hub, &HubWidget::chatReceived, this, [this, hub](const QString& text) {
		const QPointer<HubWidget> window(hub);
		notifications::notify(notifications::MainChat, text, [this, window] {
			if(window) {
				showPage(window);
			}
		});
	});
	connect(hub, &HubWidget::stateChanged, this, [this, hub] { updateTab(hub); });
	connect(hub, &HubWidget::userCountChanged, this, [this, hub] { updateTab(hub); });
	connect(hub, &HubWidget::linkActivated, this, [this, hub](const QUrl& url) { openLink(url, hub->url()); });
	connect(hub, &HubWidget::privateMessage, this, [this, hub](const PmEvent& event) { showPrivate(hub, event); });
	connect(hub, &HubWidget::searchRequested, this, &MainWindow::openSearch);
	connect(hub, &HubWidget::searchTextRequested, this, [this](const QString& text, int type, const QString& where) { openSearchFor(text, where, type); });
	connect(hub, &HubWidget::fileListRequested, this, [](const UserRow& user, const QString& url) { useractions::getList(user.cid, url, false); });
	// The /close command is an explicit order: no question.
	connect(hub, &HubWidget::closeRequested, this, [this, hub] { closeTab(tabs->indexOf(hub), false); });
	connect(hub, &HubWidget::joinRequested, this, &MainWindow::openHub);
	connect(hub, &HubWidget::privateMessageToSend, this, [this, hub](const UserRow& user, const QString& text) {
		if(auto* chat = openPrivate(user.cid, hub->url(), user.nick)) {
			chat->submit(text);
		}
	});
	connect(hub, &HubWidget::privateChatRequested, this, [this, hub](const UserRow& user) {
		if(auto* chat = openPrivate(user.cid, hub->url(), user.nick)) {
			tabs->setCurrentWidget(chat);
		}
	});
	const int tab = tabs->addTab(hub, dot(Qt::darkYellow), hub->title());
	tabs->setCurrentIndex(tab);
	updateTab(hub);
	addRecent(hub);
	return hub;
}

PmWidget* MainWindow::openPrivate(const QString& cid, const QString& hub, const QString& nick) {
	if(cid.isEmpty()) {
		return nullptr;
	}
	if(auto* existing = privateTab(cid)) {
		return existing;
	}
	auto* chat = new PmWidget(cid, hub, nick, tabs);
	connect(chat, &PmWidget::changed, this, [this, chat] { updateTab(chat); });
	connect(chat, &PmWidget::activity, this, [this, chat] { markTab(chat, dcpp::SettingsManager::BOLD_PM); });
	connect(chat, &PmWidget::linkActivated, this, &MainWindow::onLink);
	connect(chat, &PmWidget::searchRequested, this, &MainWindow::openSearch);
	connect(chat, &PmWidget::searchTextRequested, this, [this](const QString& text, int type, const QString& where) { openSearchFor(text, where, type); });
	connect(chat, &PmWidget::closeRequested, this, [this, chat] { closeTab(tabs->indexOf(chat)); });
	connect(chat, &PmWidget::outboxRequested, this, &MainWindow::showOutbox);
	connect(chat, &PmWidget::logRequested, this, [this, chat] {
		QDesktopServices::openUrl(QUrl::fromLocalFile(PrivateChats::logPath(chat->cid(), chat->nick(), chat->hub())));
	});
	chats->setOpen(cid, true);
	tabs->addTab(chat, dot(QColor(0xb3, 0x6b, 0xd6)), chat->title());
	updateTab(chat);
	addRecent(chat);
	return chat;
}

void MainWindow::updateTab(QWidget* page) {
	const int tab = tabs->indexOf(page);
	if(tab < 0) {
		return;
	}
	if(auto* hub = qobject_cast<HubWidget*>(page)) {
		QColor color = Qt::gray;
		switch(hub->session()->state()) {
		case HubSession::Connecting: color = QColor(0xe0, 0xa0, 0x20); break;
		case HubSession::Connected: color = QColor(0x3c, 0xb0, 0x50); break;
		case HubSession::Disconnected: color = QColor(0xd0, 0x50, 0x50); break;
		}
		tabs->setTabIcon(tab, dot(color));
		tabs->setTabText(tab, hub->tabTitle());
		tabs->setTabToolTip(tab, hub->url() + QLatin1Char('\n') + hub->summary());
	} else if(auto* frame = qobject_cast<Frame*>(page)) {
		tabs->setTabIcon(tab, frame->icon());
		tabs->setTabText(tab, frame->title());
	} else if(auto* chat = qobject_cast<PmWidget*>(page)) {
		const int unread = chat->unread();
		tabs->setTabIcon(tab, dot(chat->peer().online ? QColor(0xb3, 0x6b, 0xd6) : QColor(Qt::gray)));
		tabs->setTabText(tab, unread > 0 ? tr("%1 (%2)").arg(chat->title()).arg(unread) : chat->title());
		tabs->tabBar()->setTabTextColor(tab, unread > 0 ? QColor(0xb3, 0x6b, 0xd6) : QColor());
		tabs->setTabToolTip(tab, chat->title() + QLatin1Char('\n') + chat->summary());
	}
	updateRecent(page);
	if(tabs->currentWidget() == page) {
		onCurrentChanged();
	}
}

void MainWindow::markTab(QWidget* page, int boldSetting) {
	if(!dcpp::SettingsManager::getInstance()->get(static_cast<dcpp::SettingsManager::BoolSetting>(boldSetting))) {
		return;
	}
	const int tab = tabs->indexOf(page);
	if(tab >= 0 && tab != tabs->currentIndex()) {
		MarkedTabStyle::setMarked(tabs->tabBar(), tab, true);
	}
}

bool MainWindow::isTabMarked(QWidget* page) const {
	return MarkedTabStyle::isMarked(tabs->tabBar(), tabs->indexOf(page));
}

void MainWindow::onCurrentChanged() {
	// What is in front has been seen.
	MarkedTabStyle::setMarked(tabs->tabBar(), tabs->currentIndex(), false);
	QString title;
	if(auto* hub = qobject_cast<HubWidget*>(tabs->currentWidget())) {
		title = hub->title();
	} else if(auto* chat = qobject_cast<PmWidget*>(tabs->currentWidget())) {
		// Looking at a chat is reading it.
		if(chat->unread() > 0) {
			chat->markRead();
		}
		title = chat->title();
	}
	setWindowTitle(title.isEmpty() ? QStringLiteral("NoxDC++") : title + QStringLiteral(" - NoxDC++"));
	refreshTotals();
}

void MainWindow::closeTab(int tab, bool confirm) {
	auto* page = tabs->widget(tab);
	if(!page) {
		return;
	}
	if(confirm && qobject_cast<HubWidget*>(page) && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_HUB_CLOSING) &&
		QMessageBox::question(this, QStringLiteral(APPNAME), static_cast<HubWidget*>(page)->title() + QStringLiteral("\n\n") + tr("Really close?"),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
	{
		return;
	}
	if(auto* chat = qobject_cast<PmWidget*>(page)) {
		chats->setOpen(chat->cid(), false);
	}
	tabs->removeTab(tab);
	// A hub's session leaves the hub as the page is deleted (a little later: the page may be what asked to be closed).
	page->hide();
	page->deleteLater();
	updateToolbar();
}

void MainWindow::closePages(const QVector<QWidget*>& pages) {
	int hubCount = 0;
	for(auto* page: pages) {
		if(qobject_cast<HubWidget*>(page)) {
			++hubCount;
		}
	}
	if(hubCount > 0 && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_HUB_CLOSING) &&
		QMessageBox::question(this, QStringLiteral(APPNAME), hubCount == 1 ? tr("Really close this hub window?") : tr("Really close %1 hub windows?").arg(hubCount),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
	{
		return;
	}
	for(auto* page: pages) {
		closeTab(tabs->indexOf(page), false);
	}
}

void MainWindow::reconnectDisconnected() {
	for(auto* hub: hubs()) {
		if(hub->session()->state() != HubSession::Connected) {
			hub->session()->reconnect();
		}
	}
}

void MainWindow::closeHubs(bool disconnectedOnly) {
	QVector<QWidget*> pages;
	for(auto* hub: hubs()) {
		if(!disconnectedOnly || hub->session()->state() != HubSession::Connected) {
			pages.push_back(hub);
		}
	}
	closePages(pages);
}

void MainWindow::closeHubGroup(const QString& group, bool reversed) {
	QVector<QWidget*> pages;
	for(auto* hub: hubs()) {
		const auto* favorite = dcpp::FavoriteManager::getInstance()->getFavoriteHubEntry(ss(hub->url()));
		const bool inGroup = favorite && favorite->getGroup() == ss(group);
		if(inGroup != reversed) {
			pages.push_back(hub);
		}
	}
	closePages(pages);
}

void MainWindow::closePrivateChats(bool offlineOnly) {
	QVector<QWidget*> pages;
	for(auto* chat: privateChats()) {
		if(!offlineOnly || !chat->peer().online) {
			pages.push_back(chat);
		}
	}
	closePages(pages);
}

void MainWindow::closeFileLists() {
	QVector<QWidget*> pages;
	for(auto* frame: frames()) {
		if(qobject_cast<FileListFrame*>(frame)) {
			pages.push_back(frame);
		}
	}
	closePages(pages);
}

void MainWindow::closeSearches() {
	QVector<QWidget*> pages;
	for(auto* frame: frames()) {
		if(qobject_cast<SearchFrame*>(frame)) {
			pages.push_back(frame);
		}
	}
	closePages(pages);
}

void MainWindow::closeCurrentTab() {
	closeTab(tabs->currentIndex());
}

void MainWindow::privateChatWith() {
	auto* hub = qobject_cast<HubWidget*>(tabs->currentWidget());
	if(!hub) {
		statusBar()->showMessage(tr("Open the tab of a hub first: private chats start with a user of a hub."), 5000);
		return;
	}
	bool ok = false;
	const auto nick = QInputDialog::getText(this, tr("Send a private message"),
		tr("Nick of the user in %1:").arg(hub->title()), QLineEdit::Normal, QString(), &ok).trimmed();
	if(!ok || nick.isEmpty()) {
		return;
	}
	if(const auto* user = hub->users()->findByNick(nick)) {
		if(auto* chat = openPrivate(user->cid, hub->url(), user->nick)) {
			tabs->setCurrentWidget(chat);
		}
	} else {
		QMessageBox::information(this, tr("Send a private message"), tr("There is no user named %1 in %2.").arg(nick, hub->title()));
	}
}

void MainWindow::showPrivate(HubWidget* source, const PmEvent& event) {
	auto* chat = privateTab(event.cid);
	// What the user wrote, which the hub sends back, is not worth a window of its own after the window was closed.
	if(!chat && event.line.mine) {
		return;
	}
	// A direct channel was let in because the settings or an open window asked for it; it always has its window.
	const auto where = event.direct ? PrivateChats::Where::Window : PrivateChats::whereTo(event, chat != nullptr);
	if(where == PrivateChats::Where::Ignore) {
		if(source) {
			source->note(ChatLine::Status, tr("Ignored message from %1: %2").arg(event.nick, event.line.text));
		}
		return;
	}
	if(where == PrivateChats::Where::HubChat) {
		if(source) {
			source->showPrivate(event);
		}
		return;
	}
	bool opened = false;
	if(!chat) {
		if(privateChats().size() >= PrivateChats::maxWindows()) {
			if(source) {
				source->note(ChatLine::Error, tr("The private chat with %1 cannot be opened: the number of private chat windows is at its limit (a setting).").arg(event.nick));
				source->showPrivate(event);
			}
			return;
		}
		chat = openPrivate(event.cid, event.hub, event.nick);
		if(!chat) {
			return;
		}
		opened = true;
	}
	chat->add(event);
	// A window opened by a message that came through a hub answers once with the away message.
	if(opened && !event.line.mine && !event.direct && dcpp::Util::getAway() && !(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::NO_AWAYMSG_TO_BOTS) && event.fromBot)) {
		const auto message = qs(dcpp::Util::getAwayMessage());
		if(!message.isEmpty()) {
			chat->sendText(message);
		}
	}
	if(!event.line.mine) {
		const QPointer<PmWidget> window(chat);
		const auto show = [this, window] {
			if(window) {
				showPage(window);
			}
		};
		if(opened) {
			notifications::notify(notifications::PrivateWindow, event.line.text, show);
		}
		notifications::notify(notifications::PrivateMessage, event.line.text, show);
		if(opened && !isActiveWindow()) {
			tray->markPrivate();
		}
	}
	if(!event.line.mine && (tabs->currentWidget() != chat || !isActiveWindow())) {
		QApplication::alert(this);
	}
	// The window that is being looked at has nothing unread.
	if(tabs->currentWidget() == chat && isActiveWindow()) {
		chat->markRead();
	}
}

void MainWindow::onDirectMessage(const PmEvent& event) {
	// A direct channel comes from a user the hubs may have forgotten, and belongs to no hub's chat.
	showPrivate(nullptr, event);
}

void MainWindow::reconnectCurrentHub() {
	if(auto* hub = qobject_cast<HubWidget*>(tabs->currentWidget())) {
		hub->session()->reconnect();
	}
}

bool MainWindow::checkNick() {
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::NICK).empty()) {
		QMessageBox::critical(this, QStringLiteral(APPNAME), tr("Please enter a nickname in the settings dialog!"));
		openSettings();
		return false;
	}
	return true;
}

void MainWindow::connectToHub() {
	if(!checkNick()) {
		return;
	}
	ParamDialog dialog(this, tr("Quick Connect"), tr("Hub address or Magnet link"), QString());
	if(dialog.exec() != QDialog::Accepted) {
		return;
	}
	const auto text = dialog.value().trimmed();
	if(text.startsWith(QLatin1String("magnet:"), Qt::CaseInsensitive)) {
		onLink(QUrl(text));
	} else {
		openHub(text);
	}
}

void MainWindow::connectToGroup() {
	if(!checkNick()) {
		return;
	}
	const auto group = chooseFavoriteGroup(tr("Connect to a favorite hub group"));
	if(group.isEmpty()) {
		return;
	}
	connectGroup(group);
}

void MainWindow::connectGroup(const QString& group) {
	QStringList urls;
	for(const auto* hub : dcpp::FavoriteManager::getInstance()->getFavoriteHubs(ss(group))) {
		urls << qs(hub->getServer());
	}
	openHubs(urls);
}

QString MainWindow::chooseFavoriteGroup(const QString& title) {
	const auto& groups = dcpp::FavoriteManager::getInstance()->getFavHubGroups();
	if(groups.empty()) {
		QMessageBox::warning(this, QStringLiteral(APPNAME), tr("No favorite hub group found"));
		return QString();
	}
	QStringList names;
	for(const auto& group : groups) {
		names << qs(group.first);
	}
	names.sort(Qt::CaseInsensitive);
	ParamDialog dialog(this, title);
	dialog.addComboBox(tr("Select a favorite hub group"), names, 0);
	return dialog.exec() == QDialog::Accepted ? dialog.value() : QString();
}

void MainWindow::tabMenu(const QPoint& position) {
	const int tab = tabs->tabBar()->tabAt(position);
	if(tab < 0) {
		return;
	}
	QMenu menu(this);
	if(auto* hub = hubAt(tab)) {
		hub->fillTabMenu(&menu);
		menu.addSeparator();
	} else if(auto* chat = privateAt(tab)) {
		chat->fillTabMenu(&menu);
		menu.addSeparator();
	}
	menu.addAction(tr("&Close"), this, [this, tab] { closeTab(tab); });
	menu.exec(tabs->tabBar()->mapToGlobal(position));
}

void MainWindow::openSearch(const QString& text, const QString& hub) {
	openSearchFor(text, hub, dcpp::SearchManager::TYPE_ANY);
}

SearchFrame* MainWindow::openSearchFor(const QString& text, const QString& hub, int type) {
	auto* search = new SearchFrame(text, type, hub, tabs);
	connect(search, &SearchFrame::searchRequested, this, [this](const QString& what, int kind, const QString& where) { openSearchFor(what, where, kind); });
	connect(search, &SearchFrame::privateChatRequested, this, [this](const QString& cid, const QString& hub, const QString& nick) { openPrivate(cid, hub, nick); });
	connect(search, &SearchFrame::fileListRequested, this, &MainWindow::requestFileList);
	addFrame(search);
	return search;
}

TextFrame* MainWindow::openText(const QString& file, bool temporary) {
	auto* text = new TextFrame(file, temporary, tabs);
	addFrame(text);
	return text;
}

void MainWindow::requestFileList(const QString& cid, const QString& hub, const QString& nick, const QString& directory) {
	Q_UNUSED(nick);
	const auto user = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(cid)));
	if(!user) {
		return;
	}
	try {
		dcpp::QueueManager::getInstance()->addList(dcpp::HintedUser(user, ss(hub)), dcpp::QueueItem::FLAG_CLIENT_VIEW, ss(directory));
	} catch(const dcpp::QueueSelfException&) {
		openOwnList(directory);
	} catch(const dcpp::Exception& e) {
		statusBar()->showMessage(qs(e.getError()), 5000);
	}
}

FileListFrame* MainWindow::fileListOf(const QString& cid) const {
	for(auto* frame : frames()) {
		if(auto* list = qobject_cast<FileListFrame*>(frame); list && list->cid() == cid) {
			return list;
		}
	}
	return nullptr;
}

void MainWindow::connectFileList(FileListFrame* frame) {
	connect(frame, &FileListFrame::searchRequested, this, [this](const QString& what, int kind, const QString& where) { openSearchFor(what, where, kind); });
	connect(frame, &FileListFrame::privateChatRequested, this, [this](const QString& cid, const QString& hub, const QString& nick) { openPrivate(cid, hub, nick); });
	connect(frame, &FileListFrame::textRequested, this, [this](const QString& file) { openText(file, false); });
	connect(frame, &FileListFrame::finishedLoading, this, [this, frame] {
		if(frame->isLoaded()) {
			addRecent(frame);
		}
	});
}

FileListFrame* MainWindow::openFileList(const QString& file, const QString& directory, const QString& cid, const QString& hub, const QString& nick, qint64 speed, bool activate) {
	// A user has one window: the one there is makes room for the new (and the new is shown if the old was).
	if(auto* previous = fileListOf(cid)) {
		activate = activate || tabs->currentWidget() == previous;
		tabs->removeTab(tabs->indexOf(previous));
		delete previous;
	}
	auto* frame = new FileListFrame(cid, hub, nick, speed, tabs);
	connectFileList(frame);
	const bool background = !activate && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::POPUNDER_FILELIST);
	addFrame(frame, !background);
	// In the background it is read when it is first looked at.
	frame->loadFile(file, directory, background);
	return frame;
}

FileListFrame* MainWindow::openOwnList(const QString& directory) {
	const auto me = dcpp::ClientManager::getInstance()->getMe();
	QString file;
	try {
		file = qs(dcpp::ShareManager::getInstance()->getOwnListFile());
	} catch(const dcpp::Exception& e) {
		dcpp::LogManager::getInstance()->message(e.getError(), dcpp::LogMessage::SEV_ERROR, ss(tr("File lists")));
		return nullptr;
	}
	return openFileList(file, directory, qs(me->getCID().toBase32()), QString(), QString(), 0, true);
}

void MainWindow::openLocalFile(const QString& path) {
	const auto file = ss(path);
	if(dcpp::ShareManager::getInstance()->isOwnListFile(file)) {
		openOwnList();
		return;
	}
	if(const auto user = dcpp::DirectoryListing::getUserFromFilename(file)) {
		openFileList(path, QString(), qs(user->getCID().toBase32()), QString(), QString(), 0, true);
		return;
	}
	urlOpener(QUrl::fromLocalFile(path));
}

FileListFrame* MainWindow::openPartialList(const QString& cid, const QString& hub, const QString& xml) {
	auto* frame = fileListOf(cid);
	if(frame) {
		frame->loadPartial(xml);
		return frame;
	}
	frame = new FileListFrame(cid, hub, QString(), 0, tabs);
	connectFileList(frame);
	addFrame(frame, !dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::POPUNDER_FILELIST));
	frame->loadPartial(xml);
	return frame;
}

void MainWindow::chooseFileList() {
	const auto file = QFileDialog::getOpenFileName(this, tr("Open file list..."), qs(dcpp::Util::getListPath()),
		tr("File Lists (*.xml.bz2 *.xml.zst *.xml);;All files (*)"));
	if(file.isEmpty()) {
		return;
	}
	const auto user = dcpp::DirectoryListing::getUserFromFilename(ss(file));
	if(user) {
		openFileList(file, QString(), qs(user->getCID().toBase32()), QString(), QString(), 0, true);
	} else {
		QMessageBox::warning(this, QString::fromLatin1(APPNAME), tr("Invalid file list name"));
	}
}

void MainWindow::matchDownloadedLists() {
	// Every list that was saved is read and matched with the queue, one after the other, away from the window.
	matchers.emplace_back([] {
		const auto lists = dcpp::File::findFiles(dcpp::Util::getListPath(), "*.xml*");
		for(const auto& list : lists) {
			const auto user = dcpp::DirectoryListing::getUserFromFilename(list);
			if(!user) {
				continue;
			}
			dcpp::HintedUser owner(user, std::string());
			dcpp::DirectoryListing listing(owner);
			try {
				listing.loadFile(list);
				const int matched = dcpp::QueueManager::getInstance()->matchListing(listing);
				const auto nicks = dcpp::Text::toDisplayName(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(user->getCID())));
				const auto message = matched == 1 ? QCoreApplication::translate("nox::MainWindow", "%1: matched %2 file") : QCoreApplication::translate("nox::MainWindow", "%1: matched %2 files");
				dcpp::LogManager::getInstance()->message(ss(message.arg(qs(nicks)).arg(matched)), dcpp::LogMessage::SEV_INFO, ss(QCoreApplication::translate("nox::MainWindow", "Queue")));
			} catch(const dcpp::Exception&) { }
		}
	});
}

void MainWindow::refreshShare() {
	dcpp::ShareManager::getInstance()->setDirty();
	dcpp::ShareManager::getInstance()->refresh(true);
}

void MainWindow::openDownloads() {
	auto directory = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::DOWNLOAD_DIRECTORY);
	if(directory.empty()) {
		directory = dcpp::Util::getPath(dcpp::Util::PATH_DOWNLOADS);
	}
	if(directory.empty()) {
		return;
	}
	// The core wants the separator at the end to make the last folder.
	if(directory.back() != '/' && directory.back() != '\\') {
		directory += PATH_SEPARATOR;
	}
	dcpp::File::ensureDirectory(directory);
	QDesktopServices::openUrl(QUrl::fromLocalFile(qs(directory)));
}

MessageOutboxDialog* MainWindow::showOutbox() {
	// One window: asking again brings it forward.
	auto* dialog = findChild<MessageOutboxDialog*>(QStringLiteral("messageOutboxDialog"));
	if(!dialog) {
		dialog = new MessageOutboxDialog(this);
		dialog->setAttribute(Qt::WA_DeleteOnClose);
		dialog->setWindowModality(Qt::WindowModal);
	}
	dialog->show();
	dialog->raise();
	dialog->activateWindow();
	return dialog;
}

void MainWindow::showIndexing() {
	HashProgressDialog dialog(this, false);
	dialog.exec();
}

void MainWindow::openHubs(const QStringList& urls) {
	for(const auto& url : urls) {
		openHub(url);
	}
}

void MainWindow::refreshHubTabs() {
	for(auto* hub : hubs()) {
		updateTab(hub);
	}
}

QVector<Frame*> MainWindow::frames() const {
	QVector<Frame*> result;
	for(int i = 0; i < tabs->count(); ++i) {
		if(auto* frame = qobject_cast<Frame*>(tabs->widget(i))) {
			result.push_back(frame);
		}
	}
	return result;
}

void MainWindow::addFrame(Frame* frame, bool activate) {
	connect(frame, &Frame::titleChanged, this, [this, frame] { updateTab(frame); });
	connect(frame, &Frame::statusMessage, this, [this](const QString& text) { statusBar()->showMessage(text, 5000); });
	connect(frame, &Frame::dirty, this, [this, frame](int boldSetting) { markTab(frame, boldSetting); });
	tabs->addTab(frame, frame->icon(), frame->title());
	if(activate) {
		tabs->setCurrentWidget(frame);
	}
	updateToolbar();
}

Frame* MainWindow::openFrame(const QString& id) {
	for(auto* frame : frames()) {
		if(frame->frameId() == id) {
			tabs->setCurrentWidget(frame);
			updateToolbar();
			return frame;
		}
	}
	Frame* frame = nullptr;
	if(id == QLatin1String(FavHubsFrame::id)) {
		auto* favorites = new FavHubsFrame(favoriteEvents.get(), tabs);
		connect(favorites, &FavHubsFrame::openRequested, this, &MainWindow::openHubs);
		frame = favorites;
	} else if(id == QLatin1String(PublicHubsFrame::id)) {
		auto* publicHubs = new PublicHubsFrame(favoriteEvents.get(), tabs);
		connect(publicHubs, &PublicHubsFrame::openRequested, this, &MainWindow::openHubs);
		frame = publicHubs;
	} else if(id == QLatin1String(QueueFrame::id)) {
		auto* queue = new QueueFrame(tabs);
		connect(queue, &QueueFrame::searchRequested, this, [this](const QString& what, int kind, const QString& where) { openSearchFor(what, where, kind); });
		connect(queue, &QueueFrame::privateChatRequested, this, [this](const QString& cid, const QString& hub, const QString& nick) { openPrivate(cid, hub, nick); });
		connect(queue, &QueueFrame::fileListRequested, this, &MainWindow::requestFileList);
		frame = queue;
	} else if(id == QLatin1String(FinishedFrame::idOf(false)) || id == QLatin1String(FinishedFrame::idOf(true))) {
		auto* finished = new FinishedFrame(id == QLatin1String(FinishedFrame::idOf(true)), tabs);
		connect(finished, &FinishedFrame::textRequested, this, [this](const QString& file) { openText(file, false); });
		connect(finished, &FinishedFrame::privateChatRequested, this, [this](const QString& cid, const QString& hub, const QString& nick) { openPrivate(cid, hub, nick); });
		connect(finished, &FinishedFrame::listFileRequested, this, [this](const QString& file, const QString& cid, const QString& hub, const QString& nick) { openFileList(file, QString(), cid, hub, nick, 0, true); });
		connect(finished, &FinishedFrame::ownListRequested, this, [this] { openOwnList(); });
		frame = finished;
	} else if(id == QLatin1String(ADLSearchFrame::id)) {
		frame = new ADLSearchFrame(tabs);
	} else if(id == QLatin1String(UsersFrame::id)) {
		auto* users = new UsersFrame(tabs);
		connect(users, &UsersFrame::privateChatRequested, this, [this](const QString& cid, const QString& hub, const QString& nick) { openPrivate(cid, hub, nick); });
		connect(users, &UsersFrame::hubsRequested, this, &MainWindow::openHubs);
		frame = users;
	} else if(id == QLatin1String(StatsFrame::id)) {
		frame = new StatsFrame(tabs);
	} else if(id == QLatin1String(NotepadFrame::id)) {
		auto* notepad = new NotepadFrame(tabs);
		connect(notepad, &NotepadFrame::searchRequested, this, [this](const QString& text, int type, const QString& hub) { openSearchFor(text, hub, type); });
		connect(notepad, &NotepadFrame::linkRequested, this, [this](const QUrl& url) { openLink(url, QString()); });
		frame = notepad;
	} else if(id == QLatin1String(SystemLogFrame::id)) {
		auto* systemLog = new SystemLogFrame(tabs);
		connect(systemLog, &SystemLogFrame::searchRequested, this, [this](const QString& text, int type, const QString& hub) { openSearchFor(text, hub, type); });
		connect(systemLog, &SystemLogFrame::linkRequested, this, [this](const QUrl& url) { openLink(url, QString()); });
		connect(systemLog, &SystemLogFrame::fileRequested, this, &MainWindow::openLocalFile);
		frame = systemLog;
	}
	if(frame) {
		addFrame(frame);
	}
	return frame;
}

void MainWindow::openMagnet(const QString& link, const QString& hub) {
	auto* settings = dcpp::SettingsManager::getInstance();
	dcpp::Magnet::Metadata metadata;
	if(!dcpp::Magnet::parseUri(ss(link), metadata)) {
		QMessageBox::warning(this, tr("MAGNET Link detected"),
			tr("This magnet link has invalid file information or contains neither a supported file hash nor search keywords."));
		return;
	}
	QString directory = qs(settings->get(dcpp::SettingsManager::DOWNLOAD_DIRECTORY));
	if(directory.isEmpty()) {
		directory = qs(dcpp::Util::getPath(dcpp::Util::PATH_DOWNLOADS));
	}
	if(!directory.isEmpty() && !directory.endsWith(QLatin1Char('/'))) {
		directory += QLatin1Char('/');
	}
	QString target = directory + qs(metadata.suggestedName());
	const int stored = settings->get(dcpp::SettingsManager::MAGNET_ACTION);
	bool ask = settings->get(dcpp::SettingsManager::MAGNET_ASK)
		|| (stored != dcpp::SettingsManager::MAGNET_AUTO_SEARCH && stored != dcpp::SettingsManager::MAGNET_AUTO_DOWNLOAD)
		|| (stored == dcpp::SettingsManager::MAGNET_AUTO_DOWNLOAD && !metadata.canDownload());
	auto action = stored == dcpp::SettingsManager::MAGNET_AUTO_DOWNLOAD ? MagnetDialog::Action::Download : MagnetDialog::Action::Search;
	bool remember = false;
	for(;;) {
		if(ask) {
			MagnetDialog dialog(this, metadata, target, !hub.isEmpty());
			if(dialog.exec() != QDialog::Accepted) {
				return;
			}
			action = dialog.action();
			target = dialog.target();
			remember = dialog.remembered();
		}
		try {
			if(action == MagnetDialog::Action::Download) {
				dcpp::QueueManager::getInstance()->addMagnet(ss(target), metadata.size, dcpp::TTHValue(metadata.hash), ss(hub));
			} else if(action == MagnetDialog::Action::Search) {
				if(!metadata.hash.empty()) {
					openSearchFor(qs(metadata.hash), hub, dcpp::SearchManager::TYPE_TTH);
				} else {
					openSearchFor(qs(metadata.key), hub, dcpp::SearchManager::TYPE_ANY);
				}
			} else {
				return;
			}
			if(remember) {
				settings->set(dcpp::SettingsManager::MAGNET_ASK, false);
				settings->set(dcpp::SettingsManager::MAGNET_ACTION,
					action == MagnetDialog::Action::Download ? dcpp::SettingsManager::MAGNET_AUTO_DOWNLOAD : dcpp::SettingsManager::MAGNET_AUTO_SEARCH);
			}
			return;
		} catch(const dcpp::Exception& e) {
			QMessageBox::warning(this, tr("Unable to open magnet link"), qs(e.getError()));
			ask = true;
		}
	}
}

void MainWindow::onLink(const QUrl& url) {
	openLink(url, QString());
}

void MainWindow::openLink(const QUrl& url, const QString& hub) {
	const auto scheme = url.scheme().toLower();
	if(scheme == QLatin1String("adc") || scheme == QLatin1String("adcs") || scheme == QLatin1String("dchub")
		|| scheme == QLatin1String("nmdcs") || scheme == QLatin1String("dchubs")) {
		openHub(url.toString());
	} else if(scheme == QLatin1String("magnet")) {
		openMagnet(url.toString(QUrl::FullyEncoded), hub);
	} else {
		QDesktopServices::openUrl(url);
	}
}

bool MainWindow::isLink(const QString& argument) {
	const auto scheme = QUrl(argument).scheme().toLower();
	return scheme == QLatin1String("adc") || scheme == QLatin1String("adcs") || scheme == QLatin1String("dchub") || scheme == QLatin1String("dchubs")
		|| scheme == QLatin1String("nmdcs") || scheme == QLatin1String("magnet");
}

void MainWindow::openLinks(const QStringList& arguments) {
	restoreFromTray();
	for(const auto& argument: arguments) {
		if(isLink(argument)) {
			openLink(QUrl(argument), QString());
		}
	}
}

void MainWindow::onLog(qint64 time, int severity, const QString& area, const QString& text) {
	if(severity == dcpp::LogMessage::SEV_VERBOSE) {
		return;
	}
	QString line = QDateTime::fromSecsSinceEpoch(time).toString(QStringLiteral("HH:mm:ss "));
	if(severity == dcpp::LogMessage::SEV_ERROR) {
		line += QStringLiteral("ERROR ");
	} else if(severity == dcpp::LogMessage::SEV_WARNING) {
		line += QStringLiteral("warning ");
	}
	if(!area.isEmpty()) {
		line += QLatin1Char('[') + area + QStringLiteral("] ");
	}
	logLines.push_back(line + text);
	// The log of this run for the self-test (the window of the system log keeps what the settings say).
	while(logLines.size() > 3000) {
		logLines.removeFirst();
	}
}

QString MainWindow::logText() const {
	return logLines.join(QLatin1Char('\n'));
}

QString MainWindow::hubsText() {
	refreshTotals();
	return hubsLabel->text();
}

void MainWindow::showPage(QWidget* page) {
	tabs->setCurrentWidget(page);
}

void MainWindow::updateAwayStatus() {
	awayLabel->setPixmap(resIcon(away ? "UserAway" : "User").pixmap(16, 16));
	awayLabel->setToolTip(away ? tr("Status: Away - Double-click to switch to Available") : tr("Status: Available - Double-click to switch to Away"));
}

void MainWindow::refreshTotals() {
	if(dcpp::Util::getAway() != away || awayLabel->toolTip().isEmpty()) {
		away = dcpp::Util::getAway();
		updateAwayStatus();
	}
	int connected = 0;
	for(auto* hub: hubs()) {
		if(hub->session()->state() == HubSession::Connected) {
			++connected;
		}
	}
	hubsLabel->setText(tr("Hubs: %1 of %2 connected").arg(connected).arg(hubs().size()));
	shareLabel->setText(tr("Share: %1").arg(UserModel::sizeText(dcpp::ShareManager::getInstance()->getShareSize())));
	downLabel->setText(tr("Down: %1").arg(speedText(dcpp::DownloadManager::getInstance()->getRunningAverage())));
	upLabel->setText(tr("Up: %1").arg(speedText(dcpp::UploadManager::getInstance()->getRunningAverage())));
	if(tray) {
		tray->setToolTip(tr("D: %1 (%2)\nU: %3 (%4)")
			.arg(speedText(dcpp::DownloadManager::getInstance()->getRunningAverage())).arg(dcpp::DownloadManager::getInstance()->getDownloadCount())
			.arg(speedText(dcpp::UploadManager::getInstance()->getRunningAverage())).arg(dcpp::UploadManager::getInstance()->getUploadCount()));
	}
	if(auto* hub = qobject_cast<HubWidget*>(tabs->currentWidget())) {
		statusBar()->setToolTip(hub->summary());
	}
}

void MainWindow::setSaveTimer() {
	const int minutes = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SETTINGS_SAVE_INTERVAL);
	if(minutes > 0) {
		saveTimer->start(minutes * 60 * 1000);
	} else {
		saveTimer->stop();
	}
}

void MainWindow::openSettings() {
	SettingsApply apply;
	SettingsDialog dialog(this);
	if(dialog.exec() == QDialog::Accepted) {
		const auto error = apply.apply();
		if(apply.saveIntervalChanged()) {
			setSaveTimer();
		}
		updateTrayVisibility();
		if(!error.isEmpty()) {
			QMessageBox::critical(this, tr("NoxDC++"),
				tr("Unable to open %1 port. Searching or file transfers will not work correctly until you change settings or turn off any application that might be using that port.").arg(error));
		}
	}
}

void MainWindow::about() {
	QMessageBox::about(this, tr("About NoxDC++"),
		tr("<b>NoxDC++</b> %1<br>The Qt 6 interface for Linux.<br><br>Qt %2<br>Licensed under the GNU General Public License, version 3 or later.")
			.arg(qs(dcpp::fullVersionString), QString::fromLatin1(qVersion())));
}

namespace {

/** What the core remembers of a window that comes back after a restart, and that is listed in the recent windows when it
is a hub, a private chat or a file list: its id and the parameters that name it (the ones the Windows program saves). False
for the windows that are not remembered. */
bool windowParamsOf(QWidget* page, std::string& id, dcpp::WindowParams& params) {
	params.clear();
	if(auto* hub = qobject_cast<HubWidget*>(page)) {
		id = dcpp::WindowManager::hub();
		params["Title"] = dcpp::WindowParam(ss(hub->tabTitle()));
		params["Address"] = dcpp::WindowParam(ss(hub->url()), dcpp::WindowParam::FLAG_IDENTIFIES);
	} else if(auto* chat = qobject_cast<PmWidget*>(page)) {
		id = "PM";
		params["Title"] = dcpp::WindowParam(ss(chat->title()));
		params["CID"] = dcpp::WindowParam(ss(chat->cid()), dcpp::WindowParam::FLAG_IDENTIFIES | dcpp::WindowParam::FLAG_CID);
		params["Hub"] = dcpp::WindowParam(ss(chat->hub()));
		params["LogPath"] = dcpp::WindowParam(ss(PrivateChats::logPath(chat->cid(), chat->nick(), chat->hub())));
	} else if(auto* list = qobject_cast<FileListFrame*>(page)) {
		if(!list->isOwn() && list->listPath().isEmpty()) {
			return false;
		}
		id = FileListFrame::id;
		params["Title"] = dcpp::WindowParam(ss(list->title()));
		params["CID"] = dcpp::WindowParam(ss(list->cid()), dcpp::WindowParam::FLAG_CID);
		params["FileList"] = dcpp::WindowParam(list->isOwn() ? std::string() : ss(list->listPath()),
			dcpp::WindowParam::FLAG_IDENTIFIES | dcpp::WindowParam::FLAG_FILELIST);
		if(!list->currentDir().isEmpty()) {
			params["Directory"] = dcpp::WindowParam(ss(list->currentDir()));
		}
		params["Hub"] = dcpp::WindowParam(ss(list->hub()));
		params["Speed"] = dcpp::WindowParam(std::to_string(list->listSpeed()));
	} else {
		return false;
	}
	return true;
}

/** Opens the window that a saved id and its parameters name (null when it cannot be opened: the file of a list is gone). */
QWidget* openFromParams(MainWindow* window, const std::string& id, const dcpp::WindowParams& params) {
	const auto param = [&params](const char* name) {
		const auto found = params.find(name);
		return found == params.end() ? QString() : qs(found->second.content);
	};
	if(id == dcpp::WindowManager::hub()) {
		if(!param("Address").isEmpty()) {
			return window->openHub(param("Address"));
		}
	} else if(id == "PM") {
		const auto cid = param("CID");
		const auto hub = param("Hub");
		if(!cid.isEmpty() && params.find("Hub") != params.end()) {
			return window->openPrivate(cid, hub, PrivateChats::peer(cid, hub).nick);
		}
	} else if(id == FileListFrame::id) {
		// An own list has no file; the list of a user is read from the file the core saved, when that is still there.
		if(params.find("FileList") != params.end() && params.find("Speed") != params.end()) {
			const auto file = param("FileList");
			const auto speed = param("Speed").toLongLong();
			if(file.isEmpty()) {
				return window->openOwnList(param("Directory"));
			} else if(QFileInfo::exists(file)) {
				auto cid = param("CID");
				if(cid.isEmpty()) {
					if(const auto user = dcpp::DirectoryListing::getUserFromFilename(ss(file))) {
						cid = qs(user->getCID().toBase32());
					}
				}
				if(!cid.isEmpty()) {
					const auto hub = param("Hub");
					return window->openFileList(file, param("Directory"), cid, hub, PrivateChats::peer(cid, hub).nick, speed, false);
				}
			}
		}
	} else if(id == TextFrame::id) {
		if(QFileInfo::exists(param("Path"))) {
			return window->openText(param("Path"), false);
		}
	} else if(id == FavHubsFrame::id || id == PublicHubsFrame::id || id == QueueFrame::id ||
		id == FinishedFrame::idOf(false) || id == FinishedFrame::idOf(true) || id == ADLSearchFrame::id ||
		id == NotepadFrame::id || id == SystemLogFrame::id || id == StatsFrame::id || id == UsersFrame::id)
	{
		return window->openFrame(QString::fromStdString(id));
	}
	return nullptr;
}

/** Whether the hub, or the user of a chat or a list, is a favorite (the recent window then has the icon of one). */
bool isFavoriteWindow(const std::string& id, const dcpp::WindowParams& params) {
	const auto find = [&params](const char* name) {
		const auto found = params.find(name);
		return found == params.end() ? std::string() : found->second.content;
	};
	auto* favorites = dcpp::FavoriteManager::getInstance();
	if(id == dcpp::WindowManager::hub()) {
		return favorites->isFavoriteHub(find("Address"));
	}
	dcpp::UserPtr user;
	if(id == "PM") {
		user = dcpp::ClientManager::getInstance()->getUser(dcpp::CID(find("CID")));
	} else if(id == FileListFrame::id && !find("FileList").empty() && QFileInfo::exists(qs(find("FileList")))) {
		user = dcpp::DirectoryListing::getUserFromFilename(find("FileList"));
	}
	return user && favorites->isFavoriteUser(user);
}

} // namespace

void MainWindow::restoreWindows() {
	QWidget* inFront = nullptr;
	for(const auto& window: dcpp::WindowManager::getInstance()->getList()) {
		const auto& params = window.getParams();
		auto* page = openFromParams(this, window.getId(), params);
		const auto active = params.find("Active");
		if(page && active != params.end() && active->second.content == "1") {
			inFront = page;
		}
	}
	if(inFront) {
		tabs->setCurrentWidget(inFront);
	}
}

QStringList MainWindow::windowSummary() const {
	QStringList lines;
	for(int i = 0; i < tabs->count(); ++i) {
		auto* page = tabs->widget(i);
		QString line;
		if(auto* hub = qobject_cast<HubWidget*>(page)) {
			line = QStringLiteral("hub ") + hub->url();
		} else if(auto* chat = qobject_cast<PmWidget*>(page)) {
			line = QStringLiteral("pm ") + chat->nick();
		} else if(auto* list = qobject_cast<FileListFrame*>(page)) {
			line = QStringLiteral("list ") + (list->isOwn() ? QStringLiteral("own") : list->listPath());
		} else if(auto* text = qobject_cast<TextFrame*>(page)) {
			line = QStringLiteral("text ") + text->path();
		} else if(auto* frame = qobject_cast<Frame*>(page)) {
			line = frame->frameId();
		}
		lines << (i == tabs->currentIndex() ? QStringLiteral("*") : QString()) + line;
	}
	return lines;
}

void MainWindow::rememberWindows() {
	auto* windows = dcpp::WindowManager::getInstance();
	windows->clear();
	for(int i = 0; i < tabs->count(); ++i) {
		const auto add = [&](const std::string& id, dcpp::WindowParams params) {
			if(tabs->currentIndex() == i) {
				params["Active"] = dcpp::WindowParam("1");
			}
			windows->add(id, params);
		};
		auto* page = tabs->widget(i);
		std::string id;
		dcpp::WindowParams params;
		if(windowParamsOf(page, id, params)) {
			add(id, params);
		} else if(auto* text = qobject_cast<TextFrame*>(page)) {
			if(text->isTemporary()) {
				continue;
			}
			params["Path"] = dcpp::WindowParam(ss(text->path()), dcpp::WindowParam::FLAG_IDENTIFIES);
			add(TextFrame::id, params);
		} else if(auto* frame = qobject_cast<Frame*>(page)) {
			const auto frameId = frame->frameId();
			if(frameId == QLatin1String(FavHubsFrame::id) || frameId == QLatin1String(PublicHubsFrame::id) || frameId == QLatin1String(QueueFrame::id) ||
				frameId == QLatin1String(FinishedFrame::idOf(false)) || frameId == QLatin1String(FinishedFrame::idOf(true)) ||
				frameId == QLatin1String(ADLSearchFrame::id) || frameId == QLatin1String(NotepadFrame::id) || frameId == QLatin1String(SystemLogFrame::id) ||
				frameId == QLatin1String(StatsFrame::id) || frameId == QLatin1String(UsersFrame::id))
			{
				add(ss(frameId), dcpp::WindowParams());
			}
		}
	}
}

void MainWindow::addRecent(QWidget* page) {
	std::string id;
	dcpp::WindowParams params;
	if(windowParamsOf(page, id, params)) {
		dcpp::WindowManager::getInstance()->addRecent(id, params);
	}
}

void MainWindow::updateRecent(QWidget* page) {
	std::string id;
	dcpp::WindowParams params;
	if(windowParamsOf(page, id, params)) {
		dcpp::WindowManager::getInstance()->updateRecent(id, params);
	}
}

void MainWindow::fillRecentsMenu(QMenu* menu) {
	struct Kind {
		std::string id;
		QString text;
		const char* icon;
		const char* favoriteIcon;
	};
	const Kind kinds[] = {
		{ dcpp::WindowManager::hub(), tr("Recent hubs"), "HubOn", "FavoriteHubs" },
		{ "PM", tr("Recent PMs"), "UserOn", "FavoriteUserOn" },
		{ FileListFrame::id, tr("Recent file lists"), "Directory", "FavoriteUserOn" },
	};
	auto* windows = dcpp::WindowManager::getInstance();
	for(const auto& kind: kinds) {
		auto* popup = menu->addMenu(resIcon(kind.icon), kind.text);
		popup->setObjectName(qs(kind.id));
		popup->addAction(resIcon("Settings"), tr("&Configure..."), this, [this, kind] { configureRecent(qs(kind.id), kind.text); });
		popup->addSeparator();
		const auto found = windows->getRecent().find(kind.id);
		bool any = false;
		if(found != windows->getRecent().end()) {
			for(const auto& info: found->second) {
				auto params = info.getParams();
				const auto title = params.find("Title");
				if(title == params.end() || title->second.content.empty()) {
					continue;
				}
				any = true;
				const auto id = kind.id;
				const bool favorite = isFavoriteWindow(id, params);
				params["Active"] = dcpp::WindowParam("1");
				// A "&" in a title is not a shortcut.
				auto* item = popup->addAction(qs(title->second.content).replace(QLatin1Char('&'), QStringLiteral("&&")));
				if(favorite) {
					item->setIcon(resIcon(kind.favoriteIcon));
				}
				connect(item, &QAction::triggered, this, [this, id, params] {
					if(auto* page = openFromParams(this, id, params)) {
						showPage(page);
					}
				});
			}
		}
		if(!any) {
			popup->addAction(tr("(No recent item found)"))->setEnabled(false);
		}
	}
}

void MainWindow::configureRecent(const QString& id, const QString& title) {
	auto* windows = dcpp::WindowManager::getInstance();
	bool ok = false;
	const int max = QInputDialog::getInt(this, title, tr("Maximum number of recent items to save"),
		static_cast<int>(windows->getMaxRecentItems(ss(id))), 0, 1000, 1, &ok);
	if(!ok) {
		return;
	}
	QMessageBox::information(this, title, tr("%1 recent items will be saved from now on.").arg(max));
	windows->setMaxRecentItems(ss(id), static_cast<unsigned>(max));
}

void MainWindow::closeEvent(QCloseEvent* event) {
	rememberWindows();
	QSettings settings(settingsPath(), QSettings::IniFormat);
	settings.setValue(QStringLiteral("geometry"), saveGeometry());
	settings.setValue(QStringLiteral("windowState"), saveState());
	event->accept();
	// The program ends with its main window, also while no window of it is shown (the icon in the tray).
	tray->setVisible(false);
	QTimer::singleShot(0, qApp, &QCoreApplication::quit);
}

void MainWindow::changeEvent(QEvent* event) {
	QMainWindow::changeEvent(event);
	if(event->type() == QEvent::ActivationChange && menuTemporary && !isActiveWindow() && !QApplication::activePopupWidget()) {
		// A menu bar that is in view for one use goes when the window is left.
		menuTemporary = false;
		menuBar()->hide();
	}
	if(event->type() != QEvent::WindowStateChange || !tray) {
		return;
	}
	const auto before = static_cast<QWindowStateChangeEvent*>(event)->oldState();
	if(isMinimized() && !(before & Qt::WindowMinimized)) {
		windowMinimized();
	} else if(!isMinimized() && (before & Qt::WindowMinimized)) {
		windowRestored();
	}
}

void MainWindow::initToolbar() {
	auto* settings = dcpp::SettingsManager::getInstance();
	toolbar = new MainToolBar(this);
	addToolBar(Qt::TopToolBarArea, toolbar);
	const int size = settings->get(dcpp::SettingsManager::TOOLBAR_SIZE);
	toolbar->setIconSize(QSize(size, size));

	// The buttons of the Windows program, as far as the windows they open exist here; each has the id that program gives it
	// (the layout is saved with them).
	const auto frameButton = [this](const char* id, const char* icon, const QString& text, std::function<void (QMenu*)> menu = nullptr) {
		toolbar->addButton(QString::fromLatin1(id), resIcon(icon), text, [this, id] { openFrame(QString::fromLatin1(id)); }, true, menu);
	};
	frameButton(PublicHubsFrame::id, "PublicHubs", tr("Public Hubs"));
	toolbar->addButton(QStringLiteral("Reconnect"), resIcon("Reconnect"), tr("Reconnect"), [this] { reconnectCurrentHub(); });
	frameButton(FavHubsFrame::id, "FavoriteHubs", tr("Favorite Hubs"), [this](QMenu* menu) { fillFavoriteHubsMenu(menu); });
	frameButton(UsersFrame::id, "Users", tr("Users"));
	frameButton(QueueFrame::id, "Queue", tr("Download Queue"));
	frameButton(FinishedFrame::idOf(false), "FinishedDL", tr("Finished Downloads"));
	frameButton(FinishedFrame::idOf(true), "FinishedUL", tr("Finished Uploads"));
	toolbar->addButton(QString::fromLatin1(SearchFrame::id), resIcon("Search"), tr("Search"), [this] { openSearch(QString(), QString()); });
	frameButton(ADLSearchFrame::id, "ADLSearch", tr("ADL Search"));
	toolbar->addButton(QStringLiteral("OpenDlDir"), resIcon("OpenDLDir"), tr("Open downloads directory"), [this] { openDownloads(); });
	toolbar->addButton(QStringLiteral("OpenFL"), resIcon("OpenFileList"), tr("Open file list..."), [this] { chooseFileList(); });
	toolbar->addButton(QStringLiteral("OpenOwnFL"), resIcon("OpenOwnFileList"), tr("Open own list"), [this] { openOwnList(); });
	toolbar->addButton(QStringLiteral("Refresh"), resIcon("Refresh"), tr("Refresh file list"), [this] { refreshShare(); });
	toolbar->addButton(QStringLiteral("Recents"), resIcon("Recents"), tr("Recent windows"), nullptr, false, [this](QMenu* menu) { fillRecentsMenu(menu); });
	toolbar->addButton(QStringLiteral("Settings"), resIcon("Settings"), tr("Settings"), [this] { openSettings(); });
	frameButton(NotepadFrame::id, "Notepad", tr("Notepad"));
	frameButton(StatsFrame::id, "NetStats", tr("Network Statistics"));

	// The layout of the Windows program; the buttons of windows that do not exist here yet are in it, and not shown.
	const QStringList defaults = {
		QStringLiteral("PublicHubs"), QString(), QStringLiteral("Reconnect"), QStringLiteral("FavHubs"), QStringLiteral("Users"), QString(),
		QStringLiteral("Queue"), QStringLiteral("FinishedDL"), QStringLiteral("FinishedUL"), QString(),
		QStringLiteral("Search"), QStringLiteral("ADLSearch"), QString(), QStringLiteral("Stats"), QString(),
		QStringLiteral("OpenDlDir"), QStringLiteral("OpenFL"), QStringLiteral("OpenOwnFL"), QStringLiteral("Refresh"), QString(),
		QStringLiteral("Recents"), QString(), QStringLiteral("Settings"), QStringLiteral("Experimental"), QStringLiteral("Notepad"), QString(),
		QStringLiteral("Plugins"), QString(), QStringLiteral("CSHelp")
	};
	toolbar->setDefaultLayout(defaults);
	if(settings->isDefault(dcpp::SettingsManager::TOOLBAR)) {
		settings->setDefault(dcpp::SettingsManager::TOOLBAR, ss(defaults.join(QLatin1Char(','))));
	}
	toolbar->setLayout(qs(settings->get(dcpp::SettingsManager::TOOLBAR)).split(QLatin1Char(','), Qt::KeepEmptyParts));

	connect(toolbar, &MainToolBar::customized, this, [this] {
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::TOOLBAR, ss(toolbar->layout().join(QLatin1Char(','))));
	});
	connect(toolbar, &MainToolBar::menuRequested, this, [this](const QPoint& at) {
		std::unique_ptr<QMenu> menu(createToolbarMenu());
		menu->exec(at);
	});
	updateToolbar();
}

void MainWindow::updateToolbar() {
	const auto open = frames();
	for(auto i = viewActions.constBegin(); i != viewActions.constEnd(); ++i) {
		bool found = false;
		for(auto* frame: open) {
			found = found || frame->frameId() == i.key();
		}
		i.value()->setChecked(found);
	}
	if(!toolbar) {
		return;
	}
	for(const auto& id: toolbar->buttons()) {
		if(auto* action = toolbar->buttonAction(id); action && action->isCheckable()) {
			bool found = false;
			for(auto* frame: open) {
				found = found || frame->frameId() == id;
			}
			toolbar->setButtonChecked(id, found);
		}
	}
}

QMenu* MainWindow::createToolbarMenu() {
	auto* menu = new QMenu(tr("Toolbar"), this);
	menu->addAction(resIcon("Settings"), tr("&Customize\tDouble-click"), toolbar, &MainToolBar::customize);
	auto* size = menu->addMenu(tr("Size"));
	const int current = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::TOOLBAR_SIZE);
	for(const int pixels: { 16, 20, 22, 24, 32 }) {
		auto* action = size->addAction(QString::number(pixels), this, [this, pixels] { setToolbarSize(pixels); });
		action->setCheckable(true);
		action->setChecked(pixels == current);
	}
	menu->addSeparator();
	menu->addAction(tr("&Hide\tCtrl+1"), this, &MainWindow::switchToolbar);
	return menu;
}

void MainWindow::setToolbarSize(int size) {
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::TOOLBAR_SIZE, size);
	toolbar->setIconSize(QSize(size, size));
}

void MainWindow::fillFavoriteHubsMenu(QMenu* menu) {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	// A "&" in a name is not a shortcut.
	const auto label = [](const QString& text) { return QString(text).replace(QLatin1Char('&'), QStringLiteral("&&")); };

	QStringList groups;
	for(const auto& group: favorites->getFavHubGroups()) {
		groups << qs(group.first);
	}
	groups.sort(Qt::CaseInsensitive);
	QHash<QString, QMenu*> groupMenus;
	for(const auto& group: groups) {
		if(groupMenus.contains(group.toLower())) {
			// The names of the groups do not depend on the case: one menu for the two.
			continue;
		}
		auto* sub = menu->addMenu(label(group));
		sub->addAction(tr("Connect to all hubs in this group"), this, [this, group] {
			if(checkNick()) {
				connectGroup(group);
			}
		});
		sub->addSeparator();
		groupMenus.insert(group.toLower(), sub);
	}
	for(const auto* entry: favorites->getFavoriteHubs()) {
		auto* target = groupMenus.value(qs(entry->getGroup()).toLower(), menu);
		const auto server = qs(entry->getServer());
		target->addAction(label(qs(entry->getName())), this, [this, server] { openHub(server); });
	}
}

void MainWindow::switchMenuBar() {
	auto* settings = dcpp::SettingsManager::getInstance();
	const bool show = !settings->get(dcpp::SettingsManager::SHOW_MENU_BAR);
	settings->set(dcpp::SettingsManager::SHOW_MENU_BAR, show);
	menuTemporary = false;
	menuBar()->setVisible(show);
	menuBarAction->setChecked(show);
	if(!show) {
		QMessageBox::information(this, QStringLiteral(APPNAME), tr("The menu bar is now hidden. Press Alt or F10 to temporarily bring it back into view."));
	}
}

void MainWindow::switchToolbar() {
	auto* settings = dcpp::SettingsManager::getInstance();
	const bool show = !settings->get(dcpp::SettingsManager::SHOW_TOOLBAR);
	settings->set(dcpp::SettingsManager::SHOW_TOOLBAR, show);
	toolbar->setVisible(show);
	toolbarAction->setChecked(show);
}

void MainWindow::switchTransfers() {
	// The check box of the dock does it (and the setting, see the constructor).
	transfersDock->toggleViewAction()->trigger();
}

void MainWindow::switchStatus() {
	auto* settings = dcpp::SettingsManager::getInstance();
	const bool show = !settings->get(dcpp::SettingsManager::SHOW_STATUSBAR);
	settings->set(dcpp::SettingsManager::SHOW_STATUSBAR, show);
	statusBar()->setVisible(show);
	statusAction->setChecked(show);
}

void MainWindow::showMenuTemporarily() {
	if(menuBar()->isHidden()) {
		menuTemporary = true;
		menuBar()->show();
	}
	// The menu bar takes the keyboard as it does for the Alt key: the first menu is highlighted (not opened), and the
	// arrow keys go from one menu to the next.
	QKeyEvent press(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
	QKeyEvent release(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
	QCoreApplication::sendEvent(this, &press);
	QCoreApplication::sendEvent(this, &release);
	altAlone = false;
}

void MainWindow::hideTemporaryMenu() {
	if(!menuTemporary || QApplication::activePopupWidget() || menuBar()->hasFocus()) {
		return;
	}
	menuTemporary = false;
	menuBar()->hide();
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
	altAlone = event->key() == Qt::Key_Alt;
	if(event->key() == Qt::Key_F10 && (event->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
		showMenuTemporarily();
		event->accept();
		return;
	}
	QMainWindow::keyPressEvent(event);
}

void MainWindow::keyReleaseEvent(QKeyEvent* event) {
	// Alt on its own brings a hidden menu bar (a menu bar in view does that itself).
	if(event->key() == Qt::Key_Alt && altAlone && menuBar()->isHidden()) {
		altAlone = false;
		showMenuTemporarily();
		event->accept();
		return;
	}
	QMainWindow::keyReleaseEvent(event);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
	if(watched == statusBar() && event->type() == QEvent::MouseButtonDblClick &&
		!statusBar()->childAt(static_cast<QMouseEvent*>(event)->position().toPoint()))
	{
		openLocalFile(qs(dcpp::Util::validateFileName(dcpp::LogManager::getInstance()->getPath(dcpp::LogManager::SYSTEM))));
		return true;
	}
	if(watched == menuBar() && menuTemporary && event->type() == QEvent::FocusOut) {
		QTimer::singleShot(0, this, &MainWindow::hideTemporaryMenu);
	}
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::initTray() {
	tray = new Tray(this);
	connect(tray, &Tray::clicked, this, [this] {
		if(isMinimized() || !isVisible()) {
			restoreFromTray();
		} else {
			showMinimized();
		}
	});
	connect(tray, &Tray::doubleClicked, this, &MainWindow::restoreFromTray);
	connect(tray, &Tray::menuAboutToShow, this, &MainWindow::fillTrayMenu);
	connect(tray, &Tray::balloonDone, this, &MainWindow::updateTrayVisibility);
	// What was said of a private message that came while the program was away shows until the program is looked at.
	connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
		if(state == Qt::ApplicationActive) {
			tray->clearPrivate();
		}
	});
	notifications::setBalloon([this](const QString& title, const QString& text, const std::function<void ()>& clicked, const char* icon) {
		showBalloon(title, text, clicked, icon);
	}, [this] { return isActiveWindow(); });
	updateTrayVisibility();
}

void MainWindow::updateTrayVisibility() {
	if(tray) {
		tray->setVisible(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ALWAYS_TRAY) || inTray);
	}
}

void MainWindow::windowMinimized() {
	auto* settings = dcpp::SettingsManager::getInstance();
	if(settings->get(dcpp::SettingsManager::AUTO_AWAY)) {
		dcpp::Util::incAway();
	}
	// Shift reverses what the setting says (as in the Windows program). Without a tray the window would be lost.
	const bool shift = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
	if(settings->get(dcpp::SettingsManager::MINIMIZE_TRAY) != shift && Tray::available()) {
		inTray = true;
		updateTrayVisibility();
		QTimer::singleShot(0, this, [this] {
			if(inTray && isMinimized()) {
				hide();
			}
		});
	}
}

void MainWindow::windowRestored() {
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::AUTO_AWAY)) {
		dcpp::Util::decAway();
	}
	inTray = false;
	updateTrayVisibility();
}

void MainWindow::restoreFromTray() {
	inTray = false;
	if(isMinimized()) {
		showNormal();
	} else {
		show();
	}
	raise();
	activateWindow();
	updateTrayVisibility();
}

void MainWindow::fillTrayMenu() {
	auto* menu = tray->menu();
	menu->clear();
	auto* show = menu->addAction(resIcon("DCPlusPlus"), tr("Show"), this, &MainWindow::restoreFromTray);
	QFont bold = show->font();
	bold.setBold(true);
	show->setFont(bold);
	menu->addAction(resIcon("OpenDLDir"), tr("Open downloads directory"), this, &MainWindow::openDownloads);
	menu->addSeparator();
	menu->addAction(resIcon("Settings"), tr("Settings"), this, [this] {
		restoreFromTray();
		openSettings();
	});
	fillLimiterMenu(menu->addMenu(QString()), false, this);
	fillLimiterMenu(menu->addMenu(QString()), true, this);
	menu->addSeparator();
	menu->addAction(resIcon("Exit"), tr("Exit"), this, &QWidget::close);
}

void MainWindow::showBalloon(const QString& title, const QString& text, const std::function<void ()>& clicked, const char* icon) {
	const auto heading = tr("NoxDC++ - %1").arg(title);
	const auto shown = text.size() > 400 ? text.left(400) + QStringLiteral("...") : text;
	balloonShown = heading + QLatin1Char('\n') + shown;
	balloonsShown << balloonShown;
	if(tray && Tray::available()) {
		tray->message(heading, shown, [this, clicked] {
			restoreFromTray();
			if(clicked) {
				clicked();
			}
		}, resIcon(icon));
	} else {
		// No tray to show it with: the status bar tells.
		statusBar()->showMessage(heading + QStringLiteral(": ") + shown, 8000);
	}
}

void MainWindow::downloadFinished(const QString& file) {
	notifications::notify(notifications::FinishedDownload, file, [this] { openFrame(QString::fromLatin1(FinishedFrame::idOf(false))); });
}

} // namespace nox
