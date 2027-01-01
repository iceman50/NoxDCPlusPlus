/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "MainWindow.h"

#include "AboutDialog.h"
#include "ChatInput.h"
#include "Core.h"
#include "Convert.h"
#include "CoreHost.h"
#include "CrashLog.h"
#include "DesktopIntegration.h"
#include "FileDialogs.h"
#include "GeoIpUpdate.h"
#include "Limiter.h"
#include "LockPanel.h"
#include "LinkActions.h"
#include "LockPassword.h"
#include "MainToolBar.h"
#include "MenuTitle.h"
#include "Notifications.h"
#include "Paths.h"
#include "PictureDownloads.h"
#include "PlainText.h"
#include "Platform.h"
#include "SessionEnd.h"
#include "SessionLock.h"
#include "Tray.h"
#include "frames/ADLSearchFrame.h"
#include "frames/AboutConfigFrame.h"
#include "frames/BbsFrame.h"
#include "frames/ExperimentalFrame.h"
#include "frames/FavHubsFrame.h"
#include "frames/FavoriteEvents.h"
#include "frames/FileListFrame.h"
#include "frames/FinishedFrame.h"
#include "frames/NotepadFrame.h"
#include "frames/StatsFrame.h"
#include "frames/SystemLogFrame.h"
#include "frames/UsersFrame.h"
#include "settings/HashProgressDialog.h"
#include "plugins/PluginBrowserFrame.h"
#include "plugins/PluginLogFrame.h"
#include "plugins/PluginUiQt.h"
#include "frames/Frame.h"
#include "frames/MagnetDialog.h"
#include "frames/MessageOutboxDialog.h"
#include "frames/PublicHubsFrame.h"
#include "frames/QueueFrame.h"
#include "frames/SearchFrame.h"
#include "frames/TextFrame.h"
#include "TabBar.h"
#include <QShortcut>
#include "theme/Appearance.h"
#include "theme/ThemeManager.h"
#include "TransferView.h"
#include "ProgramFiles.h"
#include "UpdateDialog.h"
#include "HubWidget.h"
#include "PmWidget.h"
#include "PrivateChats.h"
#include "PrivateSendDialog.h"
#include "PrivateSendNotifications.h"
#include "PrivateSendSource.h"
#include "StatusCell.h"
#include "StatusRow.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"
#include "settings/SettingsApply.h"
#include "settings/SettingsDialog.h"
#include "UserActions.h"
#include "UserModel.h"
#include "WhatsThis.h"
#ifdef Q_OS_WIN
#include "win/Taskbar.h"
#endif

#include <algorithm>
#include <limits>
#include <vector>

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QKeyEvent>
#include <QGuiApplication>
#include <QPointer>
#include <QScopeGuard>
#include <QStackedWidget>
#include <QShowEvent>
#include <QWindow>
#include <QDateTime>
#include <QDesktopServices>
#include <QDockWidget>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QSessionManager>
#include <QSettings>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QToolBar>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/ThrottleManager.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/geo/GeoManager.h>
#include <dcpp/core/version.h>
#include <dcpp/hub/Client.h>
#include <dcpp/transfer/private/DirectTransferManager.h>
#include <dcpp/events/LogMessage.h>
#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/filelist/DirectoryListing.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/recents/WindowManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/settings/ProfileImport.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/download/Download.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/util/Util.h>
#include <dcpp/web/WebServerManager.h>

namespace nox {

namespace {

QString speedText(qint64 bytesPerSecond) {
	return qs(dcpp::Util::formatBytes(bytesPerSecond)) + QStringLiteral("/s");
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
	updateTitle();
	resize(1100, 720);

	// The colors of the content. (Connected before there are chats: they draw themselves again with these.)
	const auto takeContentColors = [this] { setPalette(Appearance::instance().contentPalette()); };
	connect(&Appearance::instance(), &Appearance::changed, this, takeContentColors);
	takeContentColors();

	// The tabs are drawn as the older Windows program draws them, as the Tabs settings say; a tab has its own close button.
	tabs = new NoxTabWidget(this);
	tabs->setMovable(true);
	tabs->setDocumentMode(true);
	// The lock panel takes the place of the tabs while the client is locked.
	centralStack = new QStackedWidget(this);
	centralStack->addWidget(tabs);
	lockWidget = new LockPanel(centralStack);
	centralStack->addWidget(lockWidget);
	connect(lockWidget, &LockPanel::submitted, this, &MainWindow::tryUnlock);
	setCentralWidget(centralStack);

	pictureDownloads = std::make_unique<PictureDownloads>();
	chats = std::make_unique<PrivateChats>();
	connect(chats.get(), &PrivateChats::direct, this, &MainWindow::onDirectMessage);
	connect(chats.get(), &PrivateChats::directFailed, this, [this](const QString& cid, const QString& token, const QString& reason) {
		if(auto* chat = privateTab(cid)) {
			chat->directFailed(token, reason);
		}
	});
	connect(chats.get(), &PrivateChats::directClosed, this, [this](const QString& cid, const QString& reason) {
		if(auto* chat = privateTab(cid)) {
			chat->directClosed(reason);
		}
	});
	connect(chats.get(), &PrivateChats::messagesLeftOut, this, [this](const QString& cid, quint64 count) {
		if(auto* chat = privateTab(cid)) {
			chat->note(ChatLine::Error, tr("%1 lines are left out here: they came faster than they can be shown").arg(count));
		}
	});
	connect(chats.get(), &PrivateChats::peerChanged, this, [this](const QString& cid) {
		if(auto* chat = privateTab(cid)) {
			chat->refresh();
		}
	});
	connect(chats.get(), &PrivateChats::peerEvent, this, [this](const QString& cid, PrivateChats::PeerEvent event) {
		if(auto* chat = privateTab(cid)) {
			chat->peerEvent(event);
		}
	});

	// The transfers, under the tabs and above the log.
	transferView = new TransferView(this);
	setHelp(transferView, "IDH_TRANSFERS");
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

	// The order of the older Windows program's File menu; what only this program has (a private message, closing a tab) is set off.
	auto* file = menuBar()->addMenu(tr("&File"));
	auto* connectAction = file->addAction(resIcon("HubOn"), tr("&Quick connect..."), this, &MainWindow::connectToHub);
	connectAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
	auto* groupAction = file->addAction(resIcon("FavoriteHubs"), tr("Connect to a favorite hub &group..."), this, &MainWindow::connectToGroup);
	groupAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
	file->addSeparator();
	auto* reconnect = file->addAction(resIcon("Reconnect"), tr("&Reconnect"), this, &MainWindow::reconnectCurrentHub);
	reconnect->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
	file->addSeparator();
	auto* openList = file->addAction(resIcon("OpenFileList"), tr("Open file list..."), this, &MainWindow::chooseFileList);
	openList->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));
	file->addAction(resIcon("OpenOwnFileList"), tr("Open own list"), this, [this] { openOwnList(); });
	file->addAction(tr("Match downloaded lists"), this, &MainWindow::matchDownloadedLists);
	auto* refreshAction = file->addAction(resIcon("Refresh"), tr("Refresh file list"), this, &MainWindow::refreshShare);
	refreshAction->setShortcuts({ QKeySequence(Qt::Key_F5), QKeySequence(Qt::CTRL | Qt::Key_E) });
	file->addSeparator();
	file->addAction(resIcon("OpenDLDir"), tr("Open downloads directory"), this, &MainWindow::openDownloads);
	file->addAction(tr("Open crash log"), this, [this] { openText(crashlog::path(), false); });
	file->addSeparator();
	auto* privateChat = file->addAction(resIcon("TrayPM"), tr("Send a &private message..."), this, &MainWindow::privateChatWith);
	privateChat->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
	auto* close = file->addAction(tr("&Close tab"), this, &MainWindow::closeCurrentTab);
	close->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_W));
	file->addSeparator();
	auto* settingsAction = file->addAction(resIcon("Settings"), tr("Settings"), this, &MainWindow::openSettings);
	settingsAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F3));
	file->addAction(tr("Import DC++ settings..."), this, &MainWindow::importSettings);
	file->addSeparator();
	file->addAction(tr("GeoIP database update"), this, &MainWindow::updateGeo);
	file->addSeparator();
	pluginMenu = file->addMenu(resIcon("Plugins"), tr("Plugins"));
	connect(pluginMenu, &QMenu::aboutToShow, this, [this] { fillPluginMenu(pluginMenu); });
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
	addFrameAction(tr("E&xperimental"), "Expert", QString::fromLatin1(ExperimentalFrame::id), QKeySequence());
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
	// F1 shows the help of the window in front, and the contents when it has none: the menu item only names the key.
	help->addAction(resIcon("Help"), tr("Help &Contents") + QStringLiteral("\tF1"), this, [this] { showHelpPage(QStringLiteral("IDH_INDEX")); });
	help->addAction(resIcon("WhatsThis"), tr("&What's This?") + QStringLiteral("\tShift+F1"), this, [] { WhatsThis::start(); });
	help->addAction(resIcon("GetStarted"), tr("Get started"), this, [this] { showHelpPage(QStringLiteral("IDH_GET_STARTED")); });
	help->addSeparator();
	help->addAction(resIcon("Changelog"), tr("Change Log"), this, [this] { showHelpPage(QStringLiteral("IDH_CHANGELOG")); });
	help->addAction(tr("Check for updates..."), this, &MainWindow::checkForUpdates);
	help->addAction(resIcon("DCPlusPlus"), tr("About NoxDC++"), this, &MainWindow::about);
	help->addSeparator();
	auto* links = help->addMenu(resIcon("Links"), tr("Links"));
	const auto addLink = [this, links](const QString& text, const QString& address) {
		links->addAction(text, this, [this, address] { urlOpener(QUrl(address)); });
	};
	addLink(tr("Homepage"), QStringLiteral("https://github.com/iceman50/NoxDCPlusPlus"));
	addLink(tr("Report a bug"), QStringLiteral("https://github.com/iceman50/NoxDCPlusPlus/issues"));
	addLink(tr("DC Network Foundation community"), QStringLiteral("https://www.dcbase.org/"));
	connect(new QShortcut(QKeySequence(Qt::Key_F1), this), &QShortcut::activated, this, &MainWindow::showContextHelp);
	setHelp(this, "IDH_MAIN");
	new WhatsThis(this);

	geoUpdate = std::make_unique<GeoIpUpdate>();
	// A license key that was typed before keys were protected is protected now.
	GeoIpUpdate::protectStoredKey();
	updates = std::make_unique<Updates>();
	connect(updates.get(), &Updates::checked, this, &MainWindow::updateChecked);
	initStatusBar();

	connect(tabs, &QTabWidget::tabCloseRequested, this, [this](int tab) { closeTab(tab); });
	tabs->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(tabs->tabBar(), &QWidget::customContextMenuRequested, this, &MainWindow::tabMenu);
	connect(tabs, &QTabWidget::currentChanged, this, &MainWindow::onCurrentChanged);
	connect(core, &CoreHost::logMessage, this, &MainWindow::onLog);

	timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &MainWindow::updateStatus);
	timer->start(1000);
	updateStatus();
	// The country database is looked at once a minute and after the start (the update itself happens when it is due).
	auto* geoTimer = new QTimer(this);
	connect(geoTimer, &QTimer::timeout, this, &MainWindow::checkGeoUpdate);
	geoTimer->start(60 * 1000);
	QTimer::singleShot(0, this, [this] {
		if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::GET_USER_COUNTRY)) {
			checkGeoUpdate();
		}
	});

	saveTimer = new QTimer(this);
	connect(saveTimer, &QTimer::timeout, this, &MainWindow::saveSettings);
	setSaveTimer();

	initTray();
	initTaskbar();
	initToolbar();

	sessionLock = new SessionLock(this);
	connect(sessionLock, &SessionLock::lockedChanged, this, &MainWindow::computerLocked);
	sessionLock->start();
	// The session manager of an X11 desktop asks for this at the end of the session, but also at other times (when the program starts),
	// so nothing is stopped for it. When the session does end, it tells Qt to quit (see eventFilter).
	connect(qApp, &QGuiApplication::commitDataRequest, this, [this] {
		saveSettings();
		dcpp::QueueManager::getInstance()->saveQueue();
	}, Qt::DirectConnection);
	connect(qApp, &QGuiApplication::saveStateRequest, this, [profile = core->configDir()](QSessionManager& session) {
		// The command that starts the program again in the next session: with the same profile.
		auto command = session.restartCommand();
		if(!command.isEmpty()) {
			command = QStringList { command.front(), QStringLiteral("--config"), profile } + command.mid(1);
			session.setRestartCommand(command);
		}
	}, Qt::DirectConnection);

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
	restorePlace(settings);
	restoreLayout(settings);
	// The size of the text of the chats (Ctrl and the wheel of the mouse in a chat) is kept for the next start.
	Appearance::instance().setChatZoom(settings.value(QStringLiteral("chatZoom"), 100).toInt());
	connect(&Appearance::instance(), &Appearance::chatZoomChanged, this, [this](int percent) {
		QSettings(settingsPath(), QSettings::IniFormat).setValue(QStringLiteral("chatZoom"), percent);
	});

	// What the View menu chose is a setting (as in the older Windows program), not part of the saved state of the window.
	auto* manager = dcpp::SettingsManager::getInstance();
	menuBar()->setVisible(manager->get(dcpp::SettingsManager::SHOW_MENU_BAR));
	menuBarAction->setChecked(manager->get(dcpp::SettingsManager::SHOW_MENU_BAR));
	toolbar->setVisible(manager->get(dcpp::SettingsManager::SHOW_TOOLBAR));
	themeBar->setVisible(manager->get(dcpp::SettingsManager::SHOW_TOOLBAR));
	toolbarAction->setChecked(manager->get(dcpp::SettingsManager::SHOW_TOOLBAR));
	statusBar()->setVisible(manager->get(dcpp::SettingsManager::SHOW_STATUSBAR));
	statusAction->setChecked(manager->get(dcpp::SettingsManager::SHOW_STATUSBAR));
	transfersDock->setVisible(manager->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW));
	// Only a change the user makes is kept: closing, minimizing or hiding the window (in the tray) hides the transfers with it,
	// which must not turn the setting off. The user's change is the dock's own state (hidden or not); what the window does to
	// it is not, and neither is what the lock does.
	connect(transfersDock, &QDockWidget::visibilityChanged, this, [this] {
		auto* manager = dcpp::SettingsManager::getInstance();
		const bool wanted = !transfersDock->isHidden();
		if(!closing && !locked && !inTray && manager->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW) != wanted) {
			manager->set(dcpp::SettingsManager::SHOW_TRANSFERVIEW, wanted);
		}
	});

	attachWebServer();
	lastInputAt = QDateTime::currentMSecsSinceEpoch();
	qApp->installEventFilter(this);

	// Plugins that wait for the interface are told; what they asked for meanwhile is done.
	PluginUiQt::attach(this);

	// Lock before the window first shows, and before anything opened from the command line can.
	if(manager->get(dcpp::SettingsManager::LOCK_ON_STARTUP)) {
		lock();
	}
}

MainWindow::~MainWindow() {
	// The window's own destruction hides the dock, whose signal would reach a window that is half gone.
	QObject::disconnect(transfersDock, nullptr, this, nullptr);
	// (It uses the updater, which goes before the windows that are in this one do.)
	delete updateDialog;
	detachWebServer();
	notifications::setBalloon(nullptr, nullptr);
	useractions::setOwnListOpener(nullptr);
	for(auto& matcher : matchers) {
		if(matcher.joinable()) {
			matcher.join();
		}
	}
	// What plugins ask for from now on has no window to go to.
	PluginUiQt::detach();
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
	connect(hub, &HubWidget::bbsRequested, this, [this, hub](const QString& address) { openBbs(address, hub); });
	// The window of the boards follows the hub: its connection, and what the hub offers.
	const auto bbsFollows = [this, hub] {
		for(auto* frame: frames()) {
			if(auto* bbs = qobject_cast<BbsFrame*>(frame); bbs && bbs->hub() == hub) {
				bbs->hubChanged();
			}
		}
	};
	connect(hub, &HubWidget::stateChanged, this, bbsFollows);
	connect(hub, &HubWidget::bbsChanged, this, bbsFollows);
	connect(hub, &HubWidget::searchRequested, this, &MainWindow::openSearch);
	connect(hub, &HubWidget::lockRequested, this, [this] { QTimer::singleShot(0, this, [this] { lock(); }); });
	connect(hub, &HubWidget::frameRequested, this, [this](const QString& frame) { openFrame(frame); });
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
	const int tab = tabs->addTab(hub, hub->tabIcon(), hub->title());
	tabs->setCurrentIndex(tab);
	updateTab(hub);
	addRecent(hub);
	// The boards of this hub that are open were reading what was kept: now there is a connection to follow.
	for(auto* frame: frames()) {
		if(auto* bbs = qobject_cast<BbsFrame*>(frame); bbs && bbs->url().compare(hub->url(), Qt::CaseInsensitive) == 0) {
			bbs->setHub(hub);
		}
	}
	return hub;
}

BbsFrame* MainWindow::openBbs(const QString& address, HubWidget* hub, bool activate) {
	auto url = ss(address.trimmed());
	dcpp::Util::sanitizeUrl(url);
	if(url.empty() || (!dcpp::Util::isAdcUrl(url) && !dcpp::Util::isAdcsUrl(url))) {
		return nullptr;
	}
	if(!hub) {
		for(auto* each: hubs()) {
			if(dcpp::hubHintsEqual(ss(each->url()), url)) {
				hub = each;
				break;
			}
		}
	}
	for(auto* frame: frames()) {
		if(auto* existing = qobject_cast<BbsFrame*>(frame); existing && dcpp::hubHintsEqual(ss(existing->url()), url)) {
			if(hub) {
				existing->setHub(hub);
			}
			if(activate) {
				tabs->setCurrentWidget(existing);
			}
			return existing;
		}
	}
	auto* bbs = new BbsFrame(qs(url), hub, tabs);
	connect(bbs, &BbsFrame::openHubRequested, this, [this](const QString& target) { openHub(target); });
	connect(bbs, &BbsFrame::linkActivated, this, [this, bbs](const QUrl& link) { openLink(link, bbs->url()); });
	addFrame(bbs, activate);
	return bbs;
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
	// (What the other user shares with this one alone can only be had from that user, not by a search.)
	connect(chat, &PmWidget::linkActivated, this, [this, chat](const QUrl& url) { openLink(url, QString(), chat->cid(), chat->hub()); });
	connect(chat, &PmWidget::searchRequested, this, &MainWindow::openSearch);
	// Locked once the chat has finished with the command, so it can't take the focus back.
	connect(chat, &PmWidget::lockRequested, this, [this] { QTimer::singleShot(0, this, [this] { lock(); }); });
	connect(chat, &PmWidget::frameRequested, this, [this](const QString& frame) { openFrame(frame); });
	connect(chat, &PmWidget::searchTextRequested, this, [this](const QString& text, int type, const QString& where) { openSearchFor(text, where, type); });
	connect(chat, &PmWidget::closeRequested, this, [this, chat] { closeTab(tabs->indexOf(chat)); });
	connect(chat, &PmWidget::outboxRequested, this, &MainWindow::showOutbox);
	connect(chat, &PmWidget::privateSendRequested, this, [this](const QString& cid, const QString& hub) { openPrivateSend(cid, hub); });
	connect(chat, &PmWidget::logRequested, this, [this, chat] {
		QDesktopServices::openUrl(QUrl::fromLocalFile(PrivateChats::logPath(chat->cid(), chat->nick(), chat->hub())));
	});
	// The direct channels are held by one object, which hears of them from the core.
	connect(chat, &PmWidget::directRequested, this, [this](const QString& cid, const QString& hub, bool& started, QString& reason, QString& token) {
		started = chats->openDirect(cid, hub, reason, token);
	}, Qt::DirectConnection);
	connect(chat, &PmWidget::directCloseRequested, this, [this](const QString& cid, bool& found) { found = chats->closeDirect(cid); }, Qt::DirectConnection);
	connect(chat, &PmWidget::directAcceptRequested, this, [this](const QString& cid) { chats->accept(cid); });
	chats->setOpen(cid, true);
	tabs->addTab(chat, resIcon("UserOn"), chat->title());
	// The web API's chats follow the private chat tabs.
	if(auto* web = dcpp::web::WebServerManager::getInstance()) {
		if(const auto user = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(cid)))) {
			web->privateChatWindowOpened(dcpp::HintedUser(user, ss(hub)));
		}
	}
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
		tabs->setTabIcon(tab, hub->tabIcon());
		tabs->setTabText(tab, hub->tabTitle());
		tabs->setTabToolTip(tab, plain(hub->windowTitle() + QLatin1Char('\n') + hub->summary()));
	} else if(auto* frame = qobject_cast<Frame*>(page)) {
		tabs->setTabIcon(tab, frame->icon());
		tabs->setTabText(tab, frame->title());
	} else if(auto* chat = qobject_cast<PmWidget*>(page)) {
		const int unread = chat->unread();
		tabs->setTabIcon(tab, resIcon(chat->peer().online ? "UserOn" : "UserOff"));
		tabs->setTabText(tab, unread > 0 ? tr("%1 (%2)").arg(chat->title()).arg(unread) : chat->title());
		tabs->tabBar()->setTabTextColor(tab, unread > 0 ? QColor(0xb3, 0x6b, 0xd6) : QColor());
		tabs->setTabToolTip(tab, plain(chat->title() + QLatin1Char('\n') + chat->summary()));
	}
	updateRecent(page);
#ifdef Q_OS_WIN
	if(taskbar) {
		taskbar->update();
	}
#endif
	if(tabs->currentWidget() == page) {
		onCurrentChanged();
	}
}

QString MainWindow::titleOf(QWidget* page) const {
	if(auto* hub = qobject_cast<HubWidget*>(page)) {
		return hub->windowTitle();
	}
	if(auto* chat = qobject_cast<PmWidget*>(page)) {
		return chat->windowTitle();
	}
	if(auto* frame = qobject_cast<Frame*>(page)) {
		return frame->title();
	}
	return QString();
}

void MainWindow::markTab(QWidget* page, int boldSetting) {
	if(!dcpp::SettingsManager::getInstance()->get(static_cast<dcpp::SettingsManager::BoolSetting>(boldSetting))) {
		return;
	}
	const int tab = tabs->indexOf(page);
	if(tab >= 0 && tab != tabs->currentIndex()) {
		static_cast<NoxTabBar*>(tabs->tabBar())->setMarked(tab, true);
	}
}

bool MainWindow::isTabMarked(QWidget* page) const {
	return static_cast<NoxTabBar*>(tabs->tabBar())->isMarked(tabs->indexOf(page));
}

void MainWindow::onCurrentChanged() {
	if(locked) {
		// Nothing of what is in front is read or named while the client is locked.
		return;
	}
	// What is in front has been seen.
	static_cast<NoxTabBar*>(tabs->tabBar())->setMarked(tabs->currentIndex(), false);
	if(auto* chat = qobject_cast<PmWidget*>(tabs->currentWidget()); chat && chat->unread() > 0) {
		// Looking at a chat is reading it.
		chat->markRead();
	}
	updateTitle();
	updateStatus();
}

void MainWindow::updateTitle() {
	auto title = QStringLiteral(APPNAME " ") + qs(dcpp::versionString);
	if(locked) {
		// The caption shows on the taskbar and in the window lists; it does not name the hub or the user in view.
		title += QStringLiteral(" - ") + tr("Locked");
	} else if(const auto page = tabs ? titleOf(tabs->currentWidget()) : QString(); !page.isEmpty()) {
		title += QStringLiteral(" - [") + page + QLatin1Char(']');
	}
	// (Qt takes [*] in a title for the place where it marks a changed document, unless it is there twice.)
	setWindowTitle(title.replace(QStringLiteral("[*]"), QStringLiteral("[*][*]")));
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
	if(auto* closingHub = qobject_cast<HubWidget*>(page)) {
		// The boards of the hub go on from what was kept.
		for(auto* frame: frames()) {
			if(auto* bbs = qobject_cast<BbsFrame*>(frame); bbs && bbs->hub() == closingHub) {
				bbs->setHub(nullptr);
			}
		}
	}
	if(auto* chat = qobject_cast<PmWidget*>(page)) {
		chats->setOpen(chat->cid(), false);
		if(auto* web = dcpp::web::WebServerManager::getInstance()) {
			if(const auto user = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(chat->cid())))) {
				web->privateChatWindowClosed(user);
			}
		}
	}
	tabs->removeTab(tab);
	// A hub's session leaves the hub as the page is deleted (a little later: the page may be what asked to be closed).
	page->hide();
	page->deleteLater();
	updateToolbar();
}

void MainWindow::closePages(const QVector<QWidget*>& pages) {
	int hubCount = 0;
	QString name;
	for(auto* page: pages) {
		if(auto* hub = qobject_cast<HubWidget*>(page)) {
			++hubCount;
			name = hub->title();
		}
	}
	if(hubCount > 0 && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_HUB_CLOSING) &&
		QMessageBox::question(this, QStringLiteral(APPNAME), hubCount == 1 ? name + QStringLiteral("\n\n") + tr("Really close?") : tr("Really close %1 hub windows?").arg(hubCount),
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
		setStatusText(tr("Open the tab of a hub first: private chats start with a user of a hub."));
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
			source->statusOnly(tr("Ignored message from %1: %2").arg(event.nick, event.line.text));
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
				source->note(ChatLine::Error, tr("Failed to create a new PM window; check the \"Max PM windows\" value in Settings > Experts only"));
				source->showPrivate(event);
			}
			return;
		}
		chat = openPrivate(event.cid, event.hub, event.nick);
		if(!chat) {
			return;
		}
		opened = true;
		if(source) {
			chat->note(ChatLine::Status, tr("Message through hub: %1").arg(source->title()));
		}
		// A window that a message opened comes to the front, unless the settings keep new private chats in the background.
		if(!dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::POPUNDER_PM)) {
			tabs->setCurrentWidget(chat);
		}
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
	} else if(auto* bbs = qobject_cast<BbsFrame*>(tabs->widget(tab))) {
		bbs->fillTabMenu(&menu);
	}
	menu.addAction(resIcon("Exit"), tr("&Close"), this, [this, tab] { closeTab(tab); });
	setMenuTitle(&menu, tabs->tabIcon(tab), titleOf(tabs->widget(tab)));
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
		setStatusText(qs(e.getError()));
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
	const auto file = filedialogs::openFile(this, tr("Open file list..."), qs(dcpp::Util::getListPath()),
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
		hub->readUserIconSize();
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
	connect(frame, &Frame::statusMessage, this, [this](const QString& text) { setStatusText(text); });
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
	} else if(id == QLatin1String(ExperimentalFrame::id)) {
		auto* experimental = new ExperimentalFrame(tabs);
		connect(experimental, &ExperimentalFrame::settingApplied, this, &MainWindow::experimentalSettingApplied);
		connect(experimental, &ExperimentalFrame::userMatchingRequested, this, [this] { openSettingsPage(QStringLiteral("UserMatchPage")); });
		frame = experimental;
	} else if(id == QLatin1String(NotepadFrame::id)) {
		auto* notepad = new NotepadFrame(tabs);
		connect(notepad, &NotepadFrame::searchRequested, this, [this](const QString& text, int type, const QString& hub) { openSearchFor(text, hub, type); });
		connect(notepad, &NotepadFrame::linkRequested, this, [this](const QUrl& url) { openLink(url, QString()); });
		frame = notepad;
	} else if(id == QLatin1String(PluginBrowserFrame::id)) {
		auto* browser = new PluginBrowserFrame(tabs);
		connect(browser, &PluginBrowserFrame::linkRequested, this, [this](const QUrl& url) { openLink(url, QString()); });
		frame = browser;
	} else if(id == QLatin1String(AboutConfigFrame::id)) {
		frame = new AboutConfigFrame(tabs);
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

void MainWindow::openMagnet(const QString& link, const QString& hub, const QString& sender, const QString& senderHub) {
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
	QString target = systemFolder(directory) + qs(metadata.suggestedName());
	const int stored = settings->get(dcpp::SettingsManager::MAGNET_ACTION);
	bool ask = settings->get(dcpp::SettingsManager::MAGNET_ASK)
		|| (stored != dcpp::SettingsManager::MAGNET_AUTO_SEARCH && stored != dcpp::SettingsManager::MAGNET_AUTO_DOWNLOAD)
		|| (stored == dcpp::SettingsManager::MAGNET_AUTO_DOWNLOAD && !metadata.canDownload());
	auto action = stored == dcpp::SettingsManager::MAGNET_AUTO_DOWNLOAD ? MagnetDialog::Action::Download : MagnetDialog::Action::Search;
	bool remember = false;
	const auto user = sender.isEmpty() ? dcpp::UserPtr() : dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(sender)));
	const auto from = user && user != dcpp::ClientManager::getInstance()->getMe() ? dcpp::HintedUser(user, ss(senderHub)) : dcpp::HintedUser();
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
				dcpp::QueueManager::getInstance()->addMagnet(ss(target), metadata.size, dcpp::TTHValue(metadata.hash), ss(hub), from);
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

void MainWindow::openLink(const QUrl& url, const QString& hub, const QString& sender, const QString& senderHub) {
	const auto scheme = url.scheme().toLower();
	if(scheme == QLatin1String("adc") || scheme == QLatin1String("adcs") || scheme == QLatin1String("dchub")
		|| scheme == QLatin1String("nmdcs") || scheme == QLatin1String("dchubs")) {
		openHub(url.toString());
	} else if(scheme == QLatin1String("magnet")) {
		openMagnet(url.toString(QUrl::FullyEncoded), hub, sender, senderHub);
	} else {
		// A web page, a mail address, the scheme of another program: opened as the whitelist of the settings says, or after a question.
		openExternal(this, url);
	}
}

bool MainWindow::isLink(const QString& argument) {
	const auto scheme = QUrl(argument).scheme().toLower();
	return scheme == QLatin1String("adc") || scheme == QLatin1String("adcs") || scheme == QLatin1String("dchub") || scheme == QLatin1String("dchubs")
		|| scheme == QLatin1String("nmdcs") || scheme == QLatin1String("magnet");
}

QString MainWindow::packageOf(const QString& argument) {
	const QUrl url(argument);
	const QFileInfo file(url.isLocalFile() ? url.toLocalFile() : argument);
	return file.suffix().compare(QLatin1String("dcext2"), Qt::CaseInsensitive) == 0 && file.isFile() ? systemPath(file.absoluteFilePath()) : QString();
}

void MainWindow::openLinks(const QStringList& arguments) {
	restoreFromTray();
	// A locked client opens them once it is unlocked.
	runUnlocked([this, arguments] {
		for(const auto& argument: arguments) {
			const auto package = packageOf(argument);
			if(isLink(argument)) {
				openLink(QUrl(argument), QString());
			} else if(!package.isEmpty()) {
				// What is in the package is shown first, and nothing is installed before the user says so.
				PluginActions::installPackage(this, package);
			}
		}
	});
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
	setStatusText(text, time);
	// The log of this run for the self-test (the window of the system log keeps what the settings say).
	while(logLines.size() > 3000) {
		logLines.removeFirst();
	}
}

QString MainWindow::logText() const {
	return logLines.join(QLatin1Char('\n'));
}

QString MainWindow::hubsText() {
	updateCounts();
	return countsCell->text();
}

QString MainWindow::statusText() const {
	return messageCell->text();
}

void MainWindow::setStatusText(const QString& text, qint64 time) {
	messageCell->say(text, time);
}

QStringList MainWindow::statusHistory() const {
	return messageCell->history();
}

void MainWindow::showPage(QWidget* page) {
	tabs->setCurrentWidget(page);
}

void MainWindow::initStatusBar() {
	// The message cell shows the last message of the log and of the windows; a double click opens the system log file.
	statusBar()->setAccessibleName(tr("Status bar"));
	messageCell = new StatusMessage(this);
	messageCell->setObjectName(QStringLiteral("statusMessage"));
	connect(messageCell, &StatusMessage::doubleClicked, this, [this] {
		openLocalFile(qs(dcpp::Util::validateFileName(dcpp::LogManager::getInstance()->getPath(dcpp::LogManager::SYSTEM))));
	});
	statusBar()->addWidget(messageCell, 1);

	// Each cell is as wide as what it has said so far, as in the older Windows program, so that the message has the rest.
	auto cell = [this](const char* name, const char* icon) {
		auto* result = new StatusCell(this);
		result->setObjectName(QString::fromLatin1(name));
		result->setSeparator(true);
		result->setIcon(resIcon(icon));
		statusBar()->addPermanentWidget(result);
		return result;
	};
	awayCell = cell("awayCell", "User");
	privateSendCell = cell("privateSendCell", "File");
	countsCell = cell("countsCell", "HubOn");
	slotsCell = cell("slotsCell", "Slots");
	shareSizeCell = cell("shareSizeCell", "Up");
	filesSharedCell = cell("filesSharedCell", "File");
	downTotalCell = cell("downTotalCell", "Download");
	upTotalCell = cell("upTotalCell", "Upload");
	downDiffCell = cell("downDiffCell", "Download");
	upDiffCell = cell("upDiffCell", "Upload");
	downLimitCell = cell("downLimitCell", "DLimit");
	upLimitCell = cell("upLimitCell", "ULimit");

	privateSend = std::make_unique<PrivateSendNotifications>();
	privateSendCell->setToolTip(tr("No pending private files"));
	connect(privateSendCell, &StatusCell::clicked, this, [this] { handlePrivateSend(); });

	connect(awayCell, &StatusCell::doubleClicked, this, [this] {
		dcpp::Util::switchAway();
		updateStatus();
	});
	updateAwayStatus();

	connect(slotsCell, &StatusCell::clicked, this, &MainWindow::slotsMenu);
	connect(slotsCell, &StatusCell::rightClicked, this, &MainWindow::slotsMenu);
	connect(downLimitCell, &StatusCell::clicked, this, [this](const QPoint& at) { limiterMenu(false, at); });
	connect(downLimitCell, &StatusCell::rightClicked, this, [this](const QPoint& at) { limiterMenu(false, at); });
	connect(upLimitCell, &StatusCell::clicked, this, [this](const QPoint& at) { limiterMenu(true, at); });
	connect(upLimitCell, &StatusCell::rightClicked, this, [this](const QPoint& at) { limiterMenu(true, at); });
	// The totals and the speeds open the window of the network statistics.
	for(auto* each : { downTotalCell, upTotalCell, downDiffCell, upDiffCell }) {
		connect(each, &StatusCell::doubleClicked, this, [this] { openFrame(QString::fromLatin1(StatsFrame::id)); });
	}

	setHelp(messageCell, "IDH_MAIN_STATUS");
	setHelp(awayCell, "IDH_MAIN_AWAY");
	setHelp(countsCell, "IDH_MAIN_HUBS");
	setHelp(slotsCell, "IDH_MAIN_SLOTS");
	setHelp(shareSizeCell, "IDH_MAIN_SHARE_SIZE");
	setHelp(filesSharedCell, "IDH_MAIN_FILES_SHARED");
	setHelp(downTotalCell, "IDH_MAIN_DOWN_TOTAL");
	setHelp(upTotalCell, "IDH_MAIN_UP_TOTAL");
	setHelp(downDiffCell, "IDH_MAIN_DOWN_DIFF");
	setHelp(upDiffCell, "IDH_MAIN_UP_DIFF");
	setHelp(downLimitCell, "IDH_MAIN_DOWN_LIMIT");
	setHelp(upLimitCell, "IDH_MAIN_UP_LIMIT");

	lastTick = dcpp::GET_TICK();
}

void MainWindow::updateAwayStatus() {
	awayCell->setIcon(resIcon(away ? "UserAway" : "User"));
	awayCell->setToolTip(away ? tr("Status: Away - Double-click to switch to Available") : tr("Status: Available - Double-click to switch to Away"));
#ifdef Q_OS_WIN
	if(taskbar) {
		taskbar->setAway(away);
	}
#endif
}

void MainWindow::slotsMenu(const QPoint& at) {
	QMenu menu(this);
	setMenuTitle(&menu, resIcon("Slots"), tr("Upload slots"));
	const int setting = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SLOTS);
	for(int i = 1; i < setting + 10; ++i) {
		auto* action = menu.addAction(QString::number(i), &menu, [this, i] {
			dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::SLOTS, i);
			dcpp::ThrottleManager::setSetting(dcpp::ThrottleManager::getCurSetting(dcpp::SettingsManager::SLOTS), i);
			updateStatus();
		});
		action->setCheckable(true);
		action->setChecked(i == setting);
	}
	menu.exec(at);
}

void MainWindow::limiterMenu(bool upload, const QPoint& at) {
	QMenu menu(this);
	fillLimiterMenu(&menu, upload, this);
	setMenuTitle(&menu, menu.icon(), menu.title());
	menu.exec(at);
}

void MainWindow::updatePrivateSend() {
	if(closing) {
		return;
	}
	privateSend->update(privatesend::snapshot());
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ENABLE_PRIVATE_SEND)) {
		for(const auto& row: privateSend->notices()) {
			const auto text = tr("*** Private Send: %1 file \"%2\" (%3) - %4. Open Private Send from the chat menu to view it.").arg(
				row.incoming ? tr("Incoming") : tr("Outgoing"), qs(row.name), qs(dcpp::Util::formatBytes(static_cast<int64_t>(row.size))), qs(row.status));
			const auto cid = qs(row.contact.user->getCID().toBase32());
			auto* chat = privateTab(cid);
			if(!chat) {
				// The window limit holds here too: the notice waits (it is tried again a second later).
				if(privateChats().size() >= PrivateChats::maxWindows()) {
					continue;
				}
				chat = openPrivate(cid, qs(row.contact.hint), PrivateChats::peer(cid, qs(row.contact.hint)).nick);
				if(!chat) {
					continue;
				}
			}
			// A line of status, not a message: the file names are never commands or links, and stay out of the log of the chat.
			chat->privateSendNotice(text);
			markTab(chat, dcpp::SettingsManager::BOLD_PM);
			privateSend->delivered(row.id);
		}
	}
	const auto pending = privateSend->pending();
	privateSendBlink = !privateSendBlink;
	const bool visible = pending.empty() || !privateSend->needsAttention() || privateSendBlink;
	privateSendCell->setIcon(visible ? resIcon("File") : QIcon(), true);
	privateSendCell->setText(pending.empty() ? QString() : QString::number(pending.size()), true);
	privateSendCell->setToolTip(pending.empty() ? tr("No pending private files") : tr("%1 private file offer(s) - click to review").arg(pending.size()));
}

QMenu* MainWindow::privateSendMenu() {
	const auto pending = privateSend->pending();
	if(pending.empty()) {
		return nullptr;
	}
	auto* menu = new QMenu(this);
	for(const auto& row: pending) {
		const auto cid = qs(row.contact.user->getCID().toBase32());
		const auto hub = qs(row.contact.hint);
		const auto transfer = qs(row.id);
		const auto nicks = qs(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(row.contact.user->getCID())));
		menu->addAction(nicks + QStringLiteral(": ") + qs(row.name), this, [this, cid, hub, transfer] { openPrivateSend(cid, hub, transfer); });
	}
	return menu;
}

void MainWindow::handlePrivateSend() {
	if(closing || privateSendOpen) {
		return;
	}
	updatePrivateSend();
	const auto pending = privateSend->pending();
	if(pending.size() == 1) {
		openPrivateSend(qs(pending.front().contact.user->getCID().toBase32()), qs(pending.front().contact.hint), qs(pending.front().id));
	} else if(!pending.empty()) {
		std::unique_ptr<QMenu> menu(privateSendMenu());
		menu->exec(privateSendCell->mapToGlobal(QPoint(0, 0)));
	}
}

void MainWindow::setPrivateSendOpener(PrivateSendOpener opener) {
	privateSendOpener = std::move(opener);
}

void MainWindow::openPrivateSend(const QString& cid, const QString& hub, const QString& transfer) {
	if(closing || privateSendOpen) {
		return;
	}
	privateSendOpen = true;
	const auto reset = qScopeGuard([this] { privateSendOpen = false; });
	privateSend->update(privatesend::snapshot());
	privateSend->acknowledge(privatesend::peerOf(cid, hub));
	updatePrivateSend();
	if(privateSendOpener) {
		privateSendOpener(this, cid, hub, transfer);
	} else {
		PrivateSendDialog dialog(this, cid, hub, transfer);
		dialog.exec();
	}
	updatePrivateSend();
}

void MainWindow::checkGeoUpdate() {
	if(geoAuto && !closing) {
		geoUpdate->startUpdate(false);
	}
}

void MainWindow::updateGeo() {
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::GET_USER_COUNTRY)) {
		geoUpdate->startUpdate(true);
	} else {
		QMessageBox::warning(this, QStringLiteral("NoxDC++"), tr("IP -> country mappings are disabled. Turn them back on via Settings > Appearance."));
	}
}

void MainWindow::startUpdateChecks() {
	if(QFileInfo::exists(programfiles::previous(programfiles::folder()))) {
		dcpp::LogManager::getInstance()->message(ss(tr("NoxDC++ was updated to %1").arg(qs(dcpp::versionString))), dcpp::LogMessage::SEV_INFO, "noxdc++");
	}
	// Not in the first moments, which the hubs need. What an update left is removed then, too: by now it is plain that the new version runs.
	QTimer::singleShot(60 * 1000, this, [this] {
		updates->removeLeftovers();
		updates->check(false);
	});
	auto* hourly = new QTimer(this);
	connect(hourly, &QTimer::timeout, this, [this] {
		if(!closing && !updateDialog) {
			updates->check(false);
		}
	});
	hourly->start(60 * 60 * 1000);
}

void MainWindow::checkForUpdates() {
	if(updateDialog) {
		showUpdate(true);
	} else if(!updates->busy()) {
		setStatusText(tr("Looking for a new version of NoxDC++..."));
		updates->check(true);
	}
}

void MainWindow::updateChecked(const QString& error, bool asked) {
	if(closing) {
		return;
	}
	if(const auto& found = updates->found()) {
		const auto text = tr("NoxDC++ %1 is available").arg(qs(found->version));
		dcpp::LogManager::getInstance()->message(ss(text), dcpp::LogMessage::SEV_INFO, "noxdc++");
		if(asked) {
			showUpdate(true);
		} else {
			// (See updateStatus: when there is somebody who sees it.)
			updateWaiting = true;
		}
		return;
	}
	if(!asked) {
		if(!error.isEmpty()) {
			dcpp::LogManager::getInstance()->message(ss(tr("There was no answer to whether there is a new version: %1").arg(error)), dcpp::LogMessage::SEV_VERBOSE, "noxdc++");
		}
		return;
	}
	auto* box = new QMessageBox(error.isEmpty() ? QMessageBox::Information : QMessageBox::Warning, QStringLiteral("NoxDC++"),
		error.isEmpty() ? tr("You have the newest version of NoxDC++ (%1).").arg(qs(dcpp::versionString)) :
			tr("It is not known whether there is a new version of NoxDC++: %1").arg(error), QMessageBox::Ok, this);
	box->setAttribute(Qt::WA_DeleteOnClose);
	box->open();
}

void MainWindow::showUpdate(bool asked) {
	updateWaiting = false;
	if(!updateDialog) {
		updateDialog = new UpdateDialog(*updates, this);
		connect(updateDialog, &UpdateDialog::openPage, this, [this](const QString& address) { urlOpener(QUrl(address)); });
		connect(updateDialog, &UpdateDialog::install, this, [this] {
			// main() does it once this run has saved everything and closed. (The user can still say no to the question whether to exit.)
			updatePlan = updates->take();
			if(!close()) {
				updates->giveBack(std::exchange(updatePlan, std::nullopt));
			}
		});
	}
	updateDialog->setAttribute(Qt::WA_ShowWithoutActivating, !asked);
	updateDialog->show();
	if(asked) {
		updateDialog->raise();
		updateDialog->activateWindow();
	}
}

void MainWindow::geoSettingsChanged() {
	geoUpdate->stop();
	if(geoAuto) {
		geoUpdate->startUpdate(true);
	}
}

void MainWindow::refreshGeo() {
	for(auto* hub: hubs()) {
		hub->refreshCountries();
	}
	for(auto* frame: frames()) {
		if(auto* search = qobject_cast<SearchFrame*>(frame)) {
			search->refreshCountries();
		}
	}
	if(transferView) {
		transferView->refreshCountries();
	}
}

void MainWindow::updateCounts() {
	const auto counts = qs(dcpp::Client::getCounts());
	countsCell->setText(counts);
	countsCell->setToolTip(tr("Hubs: %1").arg(counts));
}

void MainWindow::updateStatus() {
	const auto now = dcpp::GET_TICK();
	const auto since = now - lastTick;
	const auto up = dcpp::Socket::getTotalUp();
	const auto down = dcpp::Socket::getTotalDown();
	// A second call soon after the last one (the menu of the slots) would show the speeds of a few milliseconds.
	const bool traffic = since >= 100;
	const quint64 upDiff = up - lastUp;
	const quint64 downDiff = down - lastDown;
	if(traffic) {
		lastTick = now;
		lastUp = up;
		lastDown = down;
		// The totals of all runs: what Windows does in the same place.
		auto* settings = dcpp::SettingsManager::getInstance();
		settings->set(dcpp::SettingsManager::TOTAL_UPLOAD, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::TOTAL_UPLOAD) + static_cast<int64_t>(upDiff));
		settings->set(dcpp::SettingsManager::TOTAL_DOWNLOAD, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::TOTAL_DOWNLOAD) + static_cast<int64_t>(downDiff));
	}

	checkIdle();
	updatePrivateSend();
	if(updateWaiting && !locked && isVisible() && !isMinimized() && !QApplication::activeModalWidget()) {
		showUpdate(false);
	}
	if(geoUpdate && geoUpdate->poll()) {
		refreshGeo();
	}
	if(dcpp::Util::getAway() != away) {
		away = !away;
		updateAwayStatus();
	}

	updateCounts();

	const auto freeSlots = dcpp::UploadManager::getInstance()->getFreeSlots();
	const auto totalSlots = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SLOTS);
	slotsCell->setText(QStringLiteral("%1/%2").arg(freeSlots).arg(totalSlots));
	slotsCell->setToolTip(tr("%1 free slots of %2 total upload slots - Click to adjust").arg(freeSlots).arg(totalSlots));
	if(!freeSlots != fullSlots) {
		fullSlots = !freeSlots;
		slotsCell->setIcon(resIcon(fullSlots ? "SlotsFull" : "Slots"));
	}

	if(!lastShareRead || static_cast<qint64>(now) > lastShareRead + 60 * 1000) {
		lastShareRead = static_cast<qint64>(now);
		const auto size = qs(dcpp::Util::formatBytes(dcpp::ShareManager::getInstance()->getShareSize()));
		shareSizeCell->setText(size);
		shareSizeCell->setToolTip(tr("Share size: %1").arg(size));
	}

	const auto files = QString::number(dcpp::ShareManager::getInstance()->getSharedFiles());
	filesSharedCell->setText(files);
	filesSharedCell->setToolTip(tr("Files shared: %1").arg(files));

	auto bytes = [](quint64 value) { return qs(dcpp::Util::formatBytes(static_cast<int64_t>(value))); };
	const auto downTotal = bytes(down);
	downTotalCell->setText(downTotal);
	downTotalCell->setToolTip(tr("D: %1").arg(downTotal));
	const auto upTotal = bytes(up);
	upTotalCell->setText(upTotal);
	upTotalCell->setToolTip(tr("U: %1").arg(upTotal));

	if(traffic || downDiffCell->text().isEmpty()) {
		const auto downSpeed = bytes(traffic ? downDiff * 1000 / since : 0);
		downDiffCell->setText(tr("%1/s").arg(downSpeed));
		downDiffCell->setToolTip(tr("D: %1/s (%2)").arg(downSpeed).arg(dcpp::DownloadManager::getInstance()->getDownloadCount()));
		const auto upSpeed = bytes(traffic ? upDiff * 1000 / since : 0);
		upDiffCell->setText(tr("%1/s").arg(upSpeed));
		upDiffCell->setToolTip(tr("U: %1/s (%2)").arg(upSpeed).arg(dcpp::UploadManager::getInstance()->getUploadCount()));
	}

	const auto downLimit = bytes(static_cast<quint64>(dcpp::ThrottleManager::getDownLimitBytes()));
	downLimitCell->setText(tr("%1/s").arg(downLimit));
	downLimitCell->setToolTip(tr("Download limit: %1/s - Click to adjust").arg(downLimit));
	const auto upLimit = bytes(static_cast<quint64>(dcpp::ThrottleManager::getUpLimitBytes()));
	upLimitCell->setText(tr("%1/s").arg(upLimit));
	upLimitCell->setToolTip(tr("Upload limit: %1/s - Click to adjust").arg(upLimit));

	if(tray) {
		tray->setToolTip(tr("D: %1 (%2)\nU: %3 (%4)")
			.arg(speedText(dcpp::DownloadManager::getInstance()->getRunningAverage())).arg(dcpp::DownloadManager::getInstance()->getDownloadCount())
			.arg(speedText(dcpp::UploadManager::getInstance()->getRunningAverage())).arg(dcpp::UploadManager::getInstance()->getUploadCount()));
	}
}

void MainWindow::setSaveTimer() {
	// (A timer counts milliseconds, which are enough for 24 days.)
	const int minutes = std::min(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SETTINGS_SAVE_INTERVAL), 24 * 24 * 60);
	if(minutes > 0) {
		saveTimer->start(minutes * 60 * 1000);
	} else {
		saveTimer->stop();
	}
}

std::string MainWindow::withExperimentalButton(const std::string& layout) {
	// Empty items are separators, so the layout is split by hand to keep them.
	std::vector<std::string> items;
	std::string::size_type start = 0;
	for(;;) {
		const auto end = layout.find(',', start);
		items.push_back(layout.substr(start, end == std::string::npos ? std::string::npos : end - start));
		if(end == std::string::npos) {
			break;
		}
		start = end + 1;
	}
	const std::string button = ExperimentalFrame::id;
	if(std::find(items.begin(), items.end(), button) != items.end()) {
		return layout;
	}
	const auto settings = std::find(items.begin(), items.end(), "Settings");
	if(settings != items.end()) {
		items.insert(settings + 1, button);
	} else if(layout.empty()) {
		items.front() = button;
	} else {
		items.push_back(button);
	}
	std::string result;
	for(size_t i = 0; i < items.size(); ++i) {
		result += (i ? "," : "") + items[i];
	}
	return result;
}

void MainWindow::addExperimentalToolbarButton() {
	auto* settings = dcpp::SettingsManager::getInstance();
	if(settings->get(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED)) {
		return;
	}
	// The default layout has it; a layout saved before the button existed gets it once, and keeps it removed if it is taken off
	// afterwards.
	if(!settings->isDefault(dcpp::SettingsManager::TOOLBAR)) {
		settings->set(dcpp::SettingsManager::TOOLBAR, withExperimentalButton(settings->get(dcpp::SettingsManager::TOOLBAR)));
	}
	settings->set(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED, true);
}

void MainWindow::experimentalSettingApplied(int setting) {
	// What follows a setting that is changed here is added with the parts that show it (the icon pack, the emoticons ...).
	switch(setting) {
	case dcpp::SettingsManager::THEME_MODE:
		// the themes (a saved one, a changed style) and the picker's selection
		reloadThemes();
		break;
	case dcpp::SettingsManager::GEOIP_DOWNLOAD_URL:
	case dcpp::SettingsManager::GEOIP_USE_MAXMIND:
	case dcpp::SettingsManager::MAXMIND_ACCOUNT_ID:
	case dcpp::SettingsManager::MAXMIND_LICENSE_KEY:
		geoSettingsChanged();
		break;
	default:
		break;
	}
}

void MainWindow::openSettings() {
	openSettingsPage(QString());
}

void MainWindow::openSettingsPage(const QString& page) {
	SettingsApply apply;
	SettingsDialog dialog(this);
	if(!page.isEmpty()) {
		dialog.setInitialPage(page);
	}
	const auto accepted = dialog.exec() == QDialog::Accepted;
	if(accepted) {
		const auto error = apply.apply();
		if(apply.saveIntervalChanged()) {
			setSaveTimer();
		}
		if(!dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::GET_USER_COUNTRY)) {
			geoUpdate->stop();
		}
		if(apply.geoSourceChanged()) {
			geoSettingsChanged();
		} else {
			checkGeoUpdate();
		}
		if(apply.countriesChanged()) {
			refreshGeo();
		}
		if(apply.fileIconsChanged()) {
			// The rows ask for their icon each time they are drawn.
			for(auto* view: findChildren<QAbstractItemView*>()) {
				view->viewport()->update();
			}
		}
		updateTrayVisibility();
		reloadThemes();
		// The message boxes are as tall as the settings say.
		ChatInput::refreshAll();
		// The Experimental window shows what the dialog changed.
		for(auto* frame: frames()) {
			if(auto* experimental = qobject_cast<ExperimentalFrame*>(frame)) {
				experimental->refresh();
			}
		}
		if(!error.isEmpty()) {
			QMessageBox::critical(this, tr("NoxDC++"),
				tr("Unable to open %1 port. Searching or file transfers will not work correctly until you change settings or turn off any application that might be using that port.").arg(error));
		}
		if(!apply.desktopError().isEmpty()) {
			QMessageBox::warning(this, tr("NoxDC++"), apply.desktopError());
		}
	}
	// The Tabs page tries its choices on this strip as they are made: the saved settings are the strip again, and are the
	// choice when the dialog was accepted.
	static_cast<NoxTabBar*>(tabs->tabBar())->applySettings();
	if(dialog.experimentalWindowRequested()) {
		if(auto* experimental = qobject_cast<ExperimentalFrame*>(openFrame(QString::fromLatin1(ExperimentalFrame::id)))) {
			experimental->showPage(static_cast<ExperimentalFrame::Page>(dialog.experimentalPage()));
		}
	}
	if(dialog.pluginBrowserRequested()) {
		openFrame(QString::fromLatin1(PluginBrowserFrame::id));
	}
}

void MainWindow::fillPluginMenu(QMenu* menu) {
	menu->clear();
	// The submenus of the last filling are children of the menu: they go with what they were made for.
	qDeleteAll(menu->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly));
	menu->addAction(tr("Browse..."), this, [this] { openFrame(QString::fromLatin1(PluginBrowserFrame::id)); });
	menu->addAction(tr("Add"), this, [this] { PluginActions::addPlugin(this); });
	menu->addAction(tr("Configure"), this, [this] { openSettingsPage(QStringLiteral("PluginPage")); });

	auto* manager = dcpp::PluginManager::getInstance();
	const auto plugins = manager->getPluginList();
	if(!plugins.empty()) {
		menu->addSeparator();
	}
	const auto items = manager->menuItems(DCAPI2_MENU_PLUGINS);
	for(const auto& uuid: plugins) {
		const auto plugin = manager->getPlugin(uuid);
		const bool running = plugin.state == dcpp::PluginState::Running;
		const bool startable = plugin.state == dcpp::PluginState::Stopped || plugin.state == dcpp::PluginState::Failed ||
			plugin.state == dcpp::PluginState::Quarantined;
		const auto id = qs(uuid);

		auto* sub = menu->addMenu(resIcon(running ? "BallGreen" : "BallRed"), PluginActions::menuLabel(plugin).replace(QLatin1Char('&'), QStringLiteral("&&")));
		sub->addAction(resIcon("BallGreen"), tr("Enable"), this, [this, id] { PluginActions::enable(id, this); })->setEnabled(startable);
		sub->addAction(resIcon("BallRed"), tr("Disable"), this, [id] { PluginActions::disable(id); })->setEnabled(running || plugin.state == dcpp::PluginState::Starting);
		sub->addSeparator();
		sub->addAction(tr("Settings..."), this, [this, id] { PluginActions::configure(id, this); })->setEnabled(!plugin.settings.empty());
		const auto logs = PluginUiQt::logsOf(uuid);
		if(logs.empty()) {
			sub->addAction(tr("Show log"))->setEnabled(false);
		}
		for(const auto& log : logs) {
			const auto view = log.first;
			sub->addAction(logs.size() == 1 ? tr("Show log") : tr("Show log: %1").arg(qs(log.second).replace(QLatin1Char('&'), QStringLiteral("&&"))),
				this, [view] { PluginUiQt::showLog(view); });
		}

		if(running && std::any_of(items.begin(), items.end(), [&uuid](const dcpp::PluginMenuItem& item) { return item.owner == uuid; })) {
			sub->addSeparator();
			PluginUiQt::addMenuItemsOf(sub, uuid, DCAPI2_MENU_PLUGINS);
		}
	}
}

PluginLogFrame* MainWindow::openPluginLog(quint64 id, const dcpp::PluginLogs::Log& log, bool activate) {
	auto* frame = new PluginLogFrame(id, log, tabs);
	addFrame(frame, activate);
	return frame;
}

void MainWindow::closeFrame(Frame* frame) {
	const int tab = tabs->indexOf(frame);
	if(tab >= 0) {
		closeTab(tab, false);
	}
}

void MainWindow::pluginsChanged() {
	for(auto* frame: frames()) {
		if(auto* browser = qobject_cast<PluginBrowserFrame*>(frame)) {
			browser->pluginsChanged();
		}
	}
}

void MainWindow::pluginNotice(const QString& title, const QString& text) {
	showBalloon(title, text, nullptr, "Plugins");
}

bool MainWindow::requestImport(const QString& folder) {
	if(!dcpp::ProfileImport::isProfile(ss(folder))) {
		importPrompts.tell(tr("There are no DC++ settings in \"%1\". Give the folder that holds DCPlusPlus.xml.").arg(folder), true);
		return false;
	}
	const auto answer = importPrompts.ask(tr("Import the settings of DC++ from %1?\n\n"
		"NoxDC++ closes, copies them and starts again. The settings, favorite hubs, download queue, certificate and file "
		"hashes of DC++ replace those of NoxDC++; each file that is replaced is kept with .bak added to its name.\n\n"
		"Don't use DC++ and NoxDC++ on the same hub at the same time: they are the same user there.").arg(folder), false, false);
	return answer == ImportPrompts::Yes;
}

void MainWindow::importSettings() {
	// Start where the settings of DC++ are likely to be.
	auto source = dcpp::ProfileImport::describe(dcpp::Util::getPath(dcpp::Util::PATH_GLOBAL_CONFIG));
	if(source.empty()) {
		source = dcpp::ProfileImport::findDefault();
	}
	const auto file = filedialogs::openFile(this, tr("Choose the DCPlusPlus.xml of DC++"), source.empty() ? QString() : qs(source.config),
		tr("Settings of DC++") + QStringLiteral(" (DCPlusPlus.xml)"));
	if(file.isEmpty()) {
		return;
	}
	const auto folder = systemPath(QFileInfo(file).absolutePath());
	if(requestImport(folder)) {
		// main() copies them once this run has saved everything and closed, and starts the program again.
		importFolder = folder;
		close();
	}
}

void MainWindow::showHelpPage(const QString& id) {
	helpOpener(this, id);
}

void MainWindow::showContextHelp() {
	if(locked) {
		return;
	}
	// The window in front has the help of its own: a frame its page, a hub or a private chat the page of those windows.
	QString id = QStringLiteral("IDH_INDEX");
	auto* page = tabs->currentWidget();
	if(auto* frame = qobject_cast<Frame*>(page); frame && frame->helpId()) {
		id = QString::fromLatin1(frame->helpId());
	} else if(qobject_cast<HubWidget*>(page)) {
		id = QStringLiteral("IDH_HUB");
	} else if(qobject_cast<PmWidget*>(page)) {
		id = QStringLiteral("IDH_PM");
	}
	showHelpPage(id);
}

void MainWindow::about() {
	AboutDialog dialog(this);
	dialog.setUrlOpener(urlOpener);
	dialog.exec();
}

namespace {

/** What the core remembers of a window that comes back after a restart, and that is listed in the recent windows when it
is a hub, a private chat or a file list: its id and the parameters that name it (the ones the older Windows program saves). False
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
		params["Nick"] = dcpp::WindowParam(ss(chat->nick()));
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
	} else if(auto* bbs = qobject_cast<BbsFrame*>(page)) {
		id = BbsFrame::id;
		params["Address"] = dcpp::WindowParam(ss(bbs->url()), dcpp::WindowParam::FLAG_IDENTIFIES);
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
			// (A user who is in no hub yet has the name of last time, or else the one the core makes for everybody it does not know.)
			auto nick = PrivateChats::peer(cid, hub).nick;
			if(nick.isEmpty()) {
				nick = param("Nick");
			}
			return window->openPrivate(cid, hub, nick.isEmpty() ? qs(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(dcpp::CID(ss(cid))))) : nick);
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
	} else if(id == BbsFrame::id) {
		if(!param("Address").isEmpty()) {
			return window->openBbs(param("Address"), nullptr, false);
		}
	} else if(id == TextFrame::id) {
		if(QFileInfo::exists(param("Path"))) {
			return window->openText(param("Path"), false);
		}
	} else if(id == FavHubsFrame::id || id == PublicHubsFrame::id || id == QueueFrame::id ||
		id == FinishedFrame::idOf(false) || id == FinishedFrame::idOf(true) || id == ADLSearchFrame::id ||
		id == NotepadFrame::id || id == SystemLogFrame::id || id == StatsFrame::id || id == UsersFrame::id ||
		id == ExperimentalFrame::id || id == AboutConfigFrame::id)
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
		} else if(auto* bbs = qobject_cast<BbsFrame*>(page)) {
			line = QStringLiteral("bbs ") + bbs->url();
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
				frameId == QLatin1String(StatsFrame::id) || frameId == QLatin1String(UsersFrame::id) ||
				frameId == QLatin1String(ExperimentalFrame::id) || frameId == QLatin1String(AboutConfigFrame::id))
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

namespace {

QByteArray checksum(const QByteArray& data) {
	return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex().left(16);
}

}

void MainWindow::saveSettings() {
	rememberWindows();
	QSettings settings(settingsPath(), QSettings::IniFormat);
	settings.setValue(QStringLiteral("geometry"), saveGeometry());
	// A maximized window is saved with the place it has otherwise, by our own notes: Qt knows nothing of "maximized" when the window
	// is hidden in the tray, and may have the size of the maximized window for the normal one (see normalPlace).
	const auto state = (inTray ? trayState : windowState()) & (Qt::WindowMaximized | Qt::WindowFullScreen);
	if(state && normalPlace.isValid()) {
		settings.setValue(QStringLiteral("state"), state.toInt());
		settings.setValue(QStringLiteral("place"), normalPlace);
	} else {
		settings.remove(QStringLiteral("state"));
		settings.remove(QStringLiteral("place"));
	}
	const auto layout = saveState();
	settings.setValue(QStringLiteral("layout"), QString::fromLatin1(checksum(layout) + ':' + layout.toHex()));
	settings.remove(QStringLiteral("windowState"));
	settings.sync();
	dcpp::SettingsManager::getInstance()->save();
}

void MainWindow::restorePlace(const QSettings& settings) {
	if(restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray())) {
		normalPlace = normalGeometry();
	}
	const auto state = Qt::WindowStates::fromInt(settings.value(QStringLiteral("state")).toInt()) & (Qt::WindowMaximized | Qt::WindowFullScreen);
	const auto place = settings.value(QStringLiteral("place")).toRect();
	const auto* screen = QGuiApplication::screenAt(place.center());
	if(state && place.isValid() && screen && place.width() <= screen->virtualSize().width() && place.height() <= screen->virtualSize().height()) {
		// (Qt notes the place when the window gets the state.)
		setWindowState(Qt::WindowNoState);
		setGeometry(place);
		setWindowState(state);
		normalPlace = place;
	}
}

/** The places of the toolbars and of the transfers. Qt does not check all of what it reads there: with a wrong byte, some versions end the
program, which would then happen at each start, and others can go on counting for a long time. So it gets only what is whole. */
void MainWindow::restoreLayout(const QSettings& settings) {
	if(!settings.contains(QStringLiteral("layout"))) {
		// Of a version that saved it without the checksum.
		restoreState(settings.value(QStringLiteral("windowState")).toByteArray());
		return;
	}
	const auto saved = settings.value(QStringLiteral("layout")).toString().toLatin1();
	const auto end = saved.indexOf(':');
	const auto layout = QByteArray::fromHex(saved.mid(end + 1));
	if(end > 0 && saved.left(end) == checksum(layout)) {
		restoreState(layout);
	}
}

void MainWindow::notePlace() {
	if(!(windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen))) {
		normalPlace = geometry();
	}
}

void MainWindow::watchSessionEnd() {
	sessionEnd = new SessionEnd(this);
	connect(sessionEnd, &SessionEnd::ending, this, &MainWindow::sessionEnds);
	connect(sessionEnd, &SessionEnd::ended, this, &MainWindow::closeNow);
	sessionEnd->start();
}

void MainWindow::sessionEnds() {
	saveSettings();
	// The downloads stop, so that the queue knows how far they got. They have the four seconds that the older Windows program gives them; a
	// computer that shuts down waits for five.
	dcpp::ConnectionManager::getInstance()->disconnectAll();
	auto* queue = dcpp::QueueManager::getInstance();
	for(int i = 0; i < 20 && queue->hasRunning(); ++i) {
		QThread::msleep(200);
	}
	queue->saveQueue();
}

void MainWindow::closeEvent(QCloseEvent* event) {
	if(!closing && !confirmExit()) {
		event->ignore();
		return;
	}
	closing = true;
	saveSettings();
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
	if(event->type() == QEvent::ActivationChange && locked && isActiveWindow()) {
		lockWidget->focusPassword();
	}
	if(!tray) {
		return;
	}
	if(event->type() == QEvent::WindowStateChange) {
		if(isMinimized()) {
			// (On X11 Qt says that a window which was hidden while it was minimized is still so when it is shown again, until the window
			// manager says something else a moment later. The timer looks again.)
			if(!restoring->isActive()) {
				countMinimized(true);
			}
		} else if(!inTray && !desktop::onWayland()) {
			// (Wayland does not say that a window is not minimized anymore, so what Qt says of that means nothing there. The window managers
			// of X11 say it of a window that was just hidden for the tray, where it would be lost without its icon.)
			countMinimized(false);
		}
	} else if(event->type() == QEvent::ActivationChange && minimized && desktop::onWayland()) {
		if(!isActiveWindow()) {
			focusLeft = true;
		} else if(focusLeft && !inTray) {
			// The window has the focus again: the desktop brought it back. (Without the two conditions this could be late word of the
			// time before it was minimized. One that is hidden for the tray comes back with restoreFromTray only.)
			setWindowState(windowState() & ~Qt::WindowMinimized);
			countMinimized(false);
		}
	}
}

void MainWindow::moveEvent(QMoveEvent* event) {
	QMainWindow::moveEvent(event);
	if(placing) {
		placing->start();
	}
}

void MainWindow::resizeEvent(QResizeEvent* event) {
	QMainWindow::resizeEvent(event);
	if(placing) {
		placing->start();
	}
}

void MainWindow::showEvent(QShowEvent* event) {
	QMainWindow::showEvent(event);
	// On Wayland the title bar may be one that Qt draws. Its button minimizes the window, and tells the window but not the widget.
	connect(windowHandle(), &QWindow::windowStateChanged, this, &MainWindow::handleWindowState, Qt::UniqueConnection);
}

void MainWindow::handleWindowState(Qt::WindowState state) {
	if(state == Qt::WindowMinimized && !isMinimized() && desktop::onWayland()) {
		setWindowState(windowState() | Qt::WindowMinimized);
	}
}

void MainWindow::initToolbar() {
	auto* settings = dcpp::SettingsManager::getInstance();
	toolbar = new MainToolBar(this);
	addToolBar(Qt::TopToolBarArea, toolbar);
	setToolbarIcons(settings->get(dcpp::SettingsManager::TOOLBAR_SIZE));

	// The buttons of the older Windows program, as far as the windows they open exist here; each has the id that program gives it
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
	toolbar->addButton(QStringLiteral("Plugins"), resIcon("Plugins"), tr("Plugins"), nullptr, false, [this](QMenu* menu) {
		fillPluginMenu(menu);
		setMenuTitle(menu, resIcon("Plugins"), tr("Plugins"));
	});
	frameButton(NotepadFrame::id, "Notepad", tr("Notepad"));
	frameButton(StatsFrame::id, "NetStats", tr("Network Statistics"));
	frameButton(ExperimentalFrame::id, "Expert", tr("Experimental"));

	// The layout of the older Windows program; the buttons of windows that do not exist here yet are in it, and not shown.
	const QStringList defaults = {
		QStringLiteral("PublicHubs"), QString(), QStringLiteral("Reconnect"), QStringLiteral("FavHubs"), QStringLiteral("Users"), QString(),
		QStringLiteral("Queue"), QStringLiteral("FinishedDL"), QStringLiteral("FinishedUL"), QString(),
		QStringLiteral("Search"), QStringLiteral("ADLSearch"), QString(), QStringLiteral("Stats"), QString(),
		QStringLiteral("OpenDlDir"), QStringLiteral("OpenFL"), QStringLiteral("OpenOwnFL"), QStringLiteral("Refresh"), QString(),
		QStringLiteral("Recents"), QString(), QStringLiteral("Settings"), QStringLiteral("Experimental"), QStringLiteral("Notepad"), QString(),
		QStringLiteral("Plugins"), QString(), QStringLiteral("CSHelp")
	};
	toolbar->addButton(QStringLiteral("CSHelp"), resIcon("WhatsThis"), tr("What's This?"), [] { WhatsThis::start(); });
	addExperimentalToolbarButton();
	const std::pair<const char*, const char*> help[] = {
		{ PublicHubsFrame::id, "IDH_TOOLBAR_PUBLIC_HUBS" }, { "Reconnect", "IDH_TOOLBAR_RECONNECT" }, { FavHubsFrame::id, "IDH_TOOLBAR_FAVORITE_HUBS" },
		{ UsersFrame::id, "IDH_TOOLBAR_USERS" }, { QueueFrame::id, "IDH_TOOLBAR_QUEUE" }, { FinishedFrame::idOf(false), "IDH_TOOLBAR_FINISHED_DL" },
		{ FinishedFrame::idOf(true), "IDH_TOOLBAR_FINISHED_UL" }, { SearchFrame::id, "IDH_TOOLBAR_SEARCH" }, { ADLSearchFrame::id, "IDH_TOOLBAR_ADL_SEARCH" },
		{ "OpenDlDir", "IDH_TOOLBAR_DOWNLOADS_DIR" }, { "OpenFL", "IDH_TOOLBAR_FILE_LIST" }, { "OpenOwnFL", "IDH_TOOLBAR_OWN_FILE_LIST" },
		{ "Refresh", "IDH_TOOLBAR_REFRESH" }, { "Recents", "IDH_TOOLBAR_RECENT" }, { "Settings", "IDH_TOOLBAR_SETTINGS" }, { "Plugins", "IDH_TOOLBAR_PLUGINS" },
		{ NotepadFrame::id, "IDH_TOOLBAR_NOTEPAD" }, { StatsFrame::id, "IDH_TOOLBAR_NET_STATS" }, { ExperimentalFrame::id, "IDH_TOOLBAR_EXPERIMENTAL" },
		{ "CSHelp", "IDH_TOOLBAR_WHATS_THIS" }
	};
	for(const auto& [button, page]: help) {
		toolbar->setButtonHelp(QString::fromLatin1(button), page);
	}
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
	initThemeSelector();
	updateToolbar();
}

void MainWindow::initThemeSelector() {
	// In the older Windows program the picker is a band of the toolbar's rebar, without a grip: a second toolbar on the same line.
	themeBar = new QToolBar(this);
	themeBar->setObjectName(QStringLiteral("themeBar"));
	themeBar->setAccessibleName(tr("Theme"));
	themeBar->setMovable(false);
	themeBar->setFloatable(false);
	themeBar->setContextMenuPolicy(Qt::CustomContextMenu);
	addToolBar(Qt::TopToolBarArea, themeBar);
	// The last toolbar of a line has all the room that is left, so what is in it can be at the right end.
	auto* space = new QWidget(themeBar);
	space->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	themeBar->addWidget(space);
	auto* label = new QLabel(tr("Theme"), themeBar);
	label->setContentsMargins(6, 0, 4, 0);
	themeBar->addWidget(label);
	themePicker = new QComboBox(themeBar);
	themePicker->setObjectName(QStringLiteral("themePicker"));
	themePicker->setAccessibleName(tr("Theme"));
	themePicker->setMaxVisibleItems(12);
	themePicker->setSizeAdjustPolicy(QComboBox::AdjustToContents);
	themePicker->setMinimumWidth(200);
	themeBar->addWidget(themePicker);
	reloadThemes();
	connect(themePicker, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
		// A named theme: the last entry is the current settings and stands for nothing to apply.
		const auto name = themePicker->itemData(index).toString();
		if(name.isEmpty()) {
			return;
		}
		// Let the list close before the whole interface is restyled.
		QTimer::singleShot(0, this, [this, name] { applyThemeNamed(name); });
	});
	connect(themeBar, &QToolBar::customContextMenuRequested, this, [this](const QPoint& at) {
		std::unique_ptr<QMenu> menu(createToolbarMenu());
		menu->exec(themeBar->mapToGlobal(at));
	});
}

void MainWindow::reloadThemes() {
	if(!themePicker) {
		return;
	}
	const QSignalBlocker blocker(themePicker);
	themePicker->clear();
	const auto themes = ThemeManager::getThemes();
	int selected = static_cast<int>(themes.size());
	for(size_t i = 0; i < themes.size(); ++i) {
		themePicker->addItem(qs(themes[i].name), qs(themes[i].name));
		if(selected == static_cast<int>(themes.size()) && ThemeManager::isCurrent(themes[i])) {
			selected = static_cast<int>(i);
		}
	}
	themePicker->addItem(tr("Custom / current settings"), QString());
	themePicker->setCurrentIndex(selected);
}

void MainWindow::applyThemeNamed(const QString& name) {
	for(const auto& theme: ThemeManager::getThemes()) {
		if(qs(theme.name) != name) {
			continue;
		}
		if(!ThemeManager::isCurrent(theme)) {
			ThemeManager::apply(theme);
			Appearance::instance().refresh();
			dcpp::SettingsManager::getInstance()->save();
			// The Experimental window shows the new theme.
			for(auto* frame: frames()) {
				if(auto* experimental = qobject_cast<ExperimentalFrame*>(frame)) {
					experimental->refresh();
				}
			}
		}
		break;
	}
	reloadThemes();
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
	setMenuTitle(menu, QIcon(), tr("Toolbar"));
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
	setToolbarIcons(size);
}

void MainWindow::setToolbarIcons(int size) {
	size = std::clamp(size, 8, 128);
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
	themeBar->setVisible(show);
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
	if(locked) {
		return;
	}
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

qint64 MainWindow::idleMilliseconds() const {
	const auto here = QDateTime::currentMSecsSinceEpoch() - lastInputAt;
	const auto computer = lastInputPretended ? -1 : platform::unusedFor();
	return computer < 0 ? here : std::min(here, computer);
}

void MainWindow::setLastInputAgo(qint64 milliseconds) {
	lastInputAt = QDateTime::currentMSecsSinceEpoch() - milliseconds;
	lastInputPretended = true;
}

void MainWindow::checkIdle() {
	const int minutes = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::AWAY_IDLE);
	if(!minutes) {
		return;
	}
	const quint64 limit = static_cast<quint64>(minutes) * 60 * 1000;
	// Somebody using the web interface counts as being at the computer.
	auto* web = dcpp::web::WebServerManager::getInstance();
	const quint64 webIdle = web ? web->getUserIdleMillis() : std::numeric_limits<uint64_t>::max();
	const bool idle = idleMilliseconds() > static_cast<qint64>(limit) && webIdle > limit;
	if(idle != awayIdle) {
		awayIdle = idle;
		dcpp::Util::setIdleAway(awayIdle);
	}
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
	switch(event->type()) {
	case QEvent::KeyPress:
	case QEvent::MouseButtonPress:
	case QEvent::Wheel:
	case QEvent::TouchBegin:
		lastInputAt = QDateTime::currentMSecsSinceEpoch();
		break;
	case QEvent::MouseMove:
		// A move that Qt made up (after the layout changed) is not the user's.
		if(static_cast<QMouseEvent*>(event)->source() == Qt::MouseEventNotSynthesized) {
			lastInputAt = QDateTime::currentMSecsSinceEpoch();
		}
		break;
	case QEvent::Quit:
		if(watched == qApp && !closing) {
			// Not the program's own: the session manager of an X11 desktop ends it. The window closes first, which saves everything, and
			// without a question, which nobody would answer.
			closeNow();
		}
		break;
	default:
		break;
	}
	if(watched == menuBar() && menuTemporary && event->type() == QEvent::FocusOut) {
		QTimer::singleShot(0, this, &MainWindow::hideTemporaryMenu);
	}
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::initTray() {
	placing = new QTimer(this);
	placing->setSingleShot(true);
	placing->setInterval(300);
	connect(placing, &QTimer::timeout, this, [this] {
		if(isVisible() && !inTray) {
			notePlace();
		}
	});
	restoring = new QTimer(this);
	restoring->setSingleShot(true);
	restoring->setInterval(300);
	connect(restoring, &QTimer::timeout, this, [this] {
		if(!isMinimized()) {
			return;
		}
		if(windowHandle() && windowHandle()->isExposed()) {
			// It can be seen. Without a window manager nobody tells Qt so.
			setWindowState(windowState() & ~Qt::WindowMinimized);
		} else {
			countMinimized(true);
		}
	});
	tray = new Tray(this);
	connect(tray, &Tray::clicked, this, [this] {
		// (On Wayland the desktop may have minimized the window without a word: one without the focus is brought up.)
		if(minimized || !isVisible() || (desktop::onWayland() && !isActiveWindow())) {
			restoreFromTray();
		} else if(goesToTray()) {
			// (It need not be minimized to be hidden.)
			countMinimized(true);
		} else {
			restoring->stop();
			showMinimized();
		}
	});
	connect(tray, &Tray::doubleClicked, this, &MainWindow::restoreFromTray);
	connect(tray, &Tray::menuAboutToShow, this, &MainWindow::fillTrayMenu);
	connect(tray, &Tray::balloonDone, this, &MainWindow::updateTrayVisibility);
	// The desktop lost its tray (a panel that does not start again, a session that came back without one) while the window
	// is hidden for the icon: nothing could bring the window back but ending the program, so it is shown.
	connect(tray, &Tray::unreachable, this, [this] {
		if(inTray) {
			restoreFromTray();
		}
	});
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

void MainWindow::computerLocked(bool locked) {
	if(locked) {
		if(!awayForLock && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::AWAY_COMP_LOCK)) {
			awayForLock = true;
			dcpp::Util::incAway();
		}
	} else if(awayForLock) {
		// Whatever the setting says now: what the lock raised is lowered, or the program would stay away.
		awayForLock = false;
		dcpp::Util::decAway();
	}
}

void MainWindow::initTaskbar() {
#ifdef Q_OS_WIN
	if(!dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ENABLE_TASKBAR_PREVIEW)) {
		return;
	}
	taskbar = new Taskbar(this, tabs);
	connect(static_cast<NoxTabWidget*>(tabs), &NoxTabWidget::pagesChanged, taskbar, &Taskbar::update);
	connect(taskbar, &Taskbar::activated, this, [this](QWidget* page) {
		if(auto* dialog = QApplication::activeModalWidget()) {
			// It has to be answered first.
			dialog->activateWindow();
			return;
		}
		if(!locked) {
			tabs->setCurrentWidget(page);
		}
		restoreFromTray();
	});
	connect(taskbar, &Taskbar::closeRequested, this, [this](QWidget* page) {
		if(locked || QApplication::activeModalWidget()) {
			return;
		}
		if(isMinimized() && qobject_cast<HubWidget*>(page) && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_HUB_CLOSING)) {
			// The question is shown with the window.
			restoreFromTray();
		}
		closeTab(tabs->indexOf(page));
	});
#endif
}

#ifdef Q_OS_WIN
bool MainWindow::nativeEvent(const QByteArray& type, void* message, qintptr* result) {
	const auto* const said = static_cast<const MSG*>(message);
	if(said->message == WM_SYSCOMMAND && (said->wParam & 0xFFF0) == SC_MINIMIZE) {
		// Locked before Windows minimizes the window: the picture it keeps of it is one of the panel then, not of the chat that was open.
		if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::LOCK_ON_MINIMIZE)) {
			lock();
		}
	} else if(taskbar && said->message == Taskbar::buttonMessage()) {
		taskbar->buttonCreated();
	}
	return QMainWindow::nativeEvent(type, message, result);
}
#endif

bool MainWindow::event(QEvent* event) {
	if(event->type() == QEvent::WinIdChange) {
		if(locked) {
			// (The program was locked before it had a window.)
			platform::hideContents(this, true);
		}
		PluginUiQt::nativeWindowChanged();
	}
	return QMainWindow::event(event);
}

void MainWindow::countMinimized(bool now) {
	if(now == minimized) {
		return;
	}
	minimized = now;
	focusLeft = !isActiveWindow();
	if(minimized) {
		windowMinimized();
	} else {
		windowRestored();
	}
}

bool MainWindow::goesToTray() const {
	// Shift reverses what the setting says (as in the older Windows program). Without a tray the window would be lost, and so it would while a
	// dialog is open: Qt takes no click on the icon then when the tray is one of the older kind of X11 (XEmbed). (In Windows such a
	// window cannot be minimized.)
	const bool shift = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
	return dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::MINIMIZE_TRAY) != shift && Tray::available() && !QApplication::activeModalWidget();
}

void MainWindow::windowMinimized() {
	auto* settings = dcpp::SettingsManager::getInstance();
	if(settings->get(dcpp::SettingsManager::LOCK_ON_MINIMIZE)) {
		lock();
	}
	if(settings->get(dcpp::SettingsManager::AUTO_AWAY)) {
		dcpp::Util::incAway();
	}
	if(goesToTray()) {
		inTray = true;
		trayState = windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen);
		notePlace();
		updateTrayVisibility();
		QTimer::singleShot(0, this, [this] {
			if(!inTray) {
				return;
			}
			if(transfersDock->isFloating() && transfersDock->isVisible()) {
				// The transfers are a window of their own then, which would stay on the desktop.
				transfersInTray = true;
				transfersDock->hide();
			}
			hide();
		});
	}
}

void MainWindow::windowRestored() {
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::AUTO_AWAY)) {
		dcpp::Util::decAway();
	}
	updateTrayVisibility();
}

void MainWindow::restoreFromTray() {
	// (Not showNormal: a window that was maximized is maximized again.)
	const auto state = (windowState() & ~Qt::WindowMinimized) | (inTray ? trayState : Qt::WindowStates());
	const bool wayland = desktop::onWayland(), x11 = QGuiApplication::platformName() == QStringLiteral("xcb");
	if(x11) {
		restoring->start();
	}
	inTray = false;
	if(wayland && isVisible() && !desktop::hasActivationToken() && (minimized || !windowHandle()->isExposed())) {
		// A program cannot bring its window back on Wayland. The desktop does that when the window asks for the front with the token
		// of a click; without one the window is taken down and opened again.
		hide();
	}
	if(x11 && !isVisible()) {
		// The window manager forgot the window when it was hidden, and opens it as the window asks for now. Whether that is minimized
		// Qt writes down only when "minimized" comes or goes, and with its going the window is opened, before it can ask to be
		// maximized. So it comes and goes here (or xfwm4 opens the window minimized), and the window is opened in its normal size
		// and gets its state then (or openbox forgets it).
		setWindowState(Qt::WindowMinimized);
		if(normalPlace.isValid()) {
			// Its place is one that the window asks for too, or it would get a new one. For a place that the widget believes to have it does
			// nothing, so the QWindow is told; and Qt writes down what the window asks for when something of that changes, which is the base
			// size here (it means nothing without steps for the size).
			setGeometry(normalPlace);
			if(auto* handle = windowHandle()) {
				handle->setGeometry(normalPlace);
				const auto base = handle->baseSize();
				handle->setBaseSize(base + QSize(1, 1));
				handle->setBaseSize(base);
			}
		}
		setWindowState(Qt::WindowNoState);
		show();
	}
	setWindowState(state);
	show();
	if(transfersInTray) {
		transfersInTray = false;
		if(!locked) {
			// (The end of a lock shows them.)
			transfersDock->show();
		}
	}
	raise();
	activateWindow();
	if(wayland) {
		// The token was for this once.
		desktop::forgetActivationToken();
	}
	countMinimized(false);
	updateTrayVisibility();
}

void MainWindow::fillTrayMenu() {
	auto* menu = tray->menu();
	menu->clear();
	auto* show = menu->addAction(resIcon("DCPlusPlus"), tr("Show"), this, &MainWindow::restoreFromTray);
	QFont bold = show->font();
	bold.setBold(true);
	show->setFont(bold);
	// While the client is locked, the tray offers only what the lock panel and exiting already allow.
	if(!locked) {
		menu->addAction(resIcon("OpenDLDir"), tr("Open downloads directory"), this, &MainWindow::openDownloads);
		menu->addSeparator();
		menu->addAction(resIcon("Settings"), tr("Settings"), this, [this] {
			restoreFromTray();
			openSettings();
		});
		fillLimiterMenu(menu->addMenu(QString()), false, this);
		fillLimiterMenu(menu->addMenu(QString()), true, this);
	}
	menu->addSeparator();
	menu->addAction(resIcon("Exit"), tr("Exit"), this, &QWidget::close);
}

void MainWindow::showBalloon(const QString& title, const QString& text, const std::function<void ()>& clicked, const char* icon) {
	const auto heading = tr("NoxDC++ - %1").arg(title);
	// While the client is locked a balloon says what happened but not what was said.
	const auto shown = locked ? tr("Unlock NoxDC++ to see it.") : text.size() > 400 ? text.left(400) + QStringLiteral("...") : text;
	balloonShown = heading + QLatin1Char('\n') + shown;
	balloonsShown << balloonShown;
	while(balloonsShown.size() > 1000) {
		balloonsShown.removeFirst();
	}
	const auto open = [this, clicked] {
		restoreFromTray();
		if(clicked) {
			// Opens what the balloon is about, once the client is unlocked.
			runUnlocked(clicked);
		}
	};
	const auto otherwise = [this, heading, shown, open, image = resIcon(icon)] {
		if(tray && Tray::available()) {
			tray->message(heading, shown, open, image);
		} else {
			// Nothing to show it with: the status bar tells.
			setStatusText(heading + QStringLiteral(": ") + shown);
		}
	};
	if(!notifications::showOnDesktop(heading, shown, resIcon(icon), open, otherwise)) {
		otherwise();
	}
}

void MainWindow::downloadFinished(const QString& file) {
	notifications::notify(notifications::FinishedDownload, file, [this] { openFrame(QString::fromLatin1(FinishedFrame::idOf(false))); });
}

} // namespace nox
