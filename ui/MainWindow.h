/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The main window: a tab for each hub, private chat and window of the program, and the totals in the status bar.

#pragma once

#include "HubSession.h"
#include "ProfileImportUi.h"
#include "Updates.h"
#include "settings/HelpViewer.h"

#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

#include <QDesktopServices>
#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVector>

#include <dcpp/plugins/PluginLogs.h>

class QDockWidget;
class QAction;
class QComboBox;
class QKeyEvent;
class QLabel;
class QMenu;
class QSettings;
class QStackedWidget;
class QTabWidget;
class QTimer;
class QToolBar;

namespace nox {

class BbsFrame;
class CoreHost;
class FavoriteEvents;
class FileListFrame;
class Frame;
class GeoIpUpdate;
class HubWidget;
class LockPanel;
class MainToolBar;
class MessageOutboxDialog;
class PluginLogFrame;
class PmWidget;
class PictureDownloads;
class PrivateChats;
class PrivateSendNotifications;
class SearchFrame;
class StatusCell;
class StatusMessage;
class TextFrame;
class SessionEnd;
class SessionLock;
class Taskbar;
class Tray;
class TransferView;
class UpdateDialog;

class MainWindow : public QMainWindow {
	Q_OBJECT

public:
	explicit MainWindow(CoreHost* core, QWidget* parent = nullptr);
	~MainWindow() override;

	/** Opens a hub in a tab, or shows the tab it already has. */
	HubWidget* openHub(const QString& url);
	QVector<HubWidget*> hubs() const;
	/** Opens the private chat with a user (by CID), or shows the tab it already has. `hub` is where the user is
	seen; `nick` is what they are called there. */
	PmWidget* openPrivate(const QString& cid, const QString& hub, const QString& nick);
	QVector<PmWidget*> privateChats() const;
	/** What the web API does with windows: a hub, or a private chat, opens in a tab that does not take the focus (marked as new
	text is), as it would if the user opened it. False when the address is empty. */
	bool openHubInBackground(const QString& url);
	PmWidget* openPrivateInBackground(const QString& cid, const QString& hub);
	/** The bulletin boards of an ADC hub, in a tab of their own (one for each hub): `hub` is the window that is connected to it, when
	there is one (found by the address when null). Null for an address that is not an ADC hub's. */
	BbsFrame* openBbs(const QString& url, HubWidget* hub = nullptr, bool activate = true);
	/** The menu of the offers that wait for an answer (the status bar's cell when there are several): one item per offer, with the
	nicks and the file name. The caller deletes it. Null when none waits. */
	QMenu* privateSendMenu();
	/** What shows the window of the files of a contact (`transfer` is the offer to have chosen): the real one runs the dialog; the
	self-test puts one that records the call. */
	using PrivateSendOpener = std::function<void (QWidget* parent, const QString& cid, const QString& hub, const QString& transfer)>;
	void setPrivateSendOpener(PrivateSendOpener opener);
	/** Shows the window of the files exchanged with a contact (`transfer` is the offer to have chosen). Does nothing while one is
	open. */
	void openPrivateSend(const QString& cid, const QString& hub, const QString& transfer = QString());
	/** The cell's click, as the user does it. */
	void clickPrivateSend() { handlePrivateSend(); }
	StatusCell* privateSendStatusCell() const { return privateSendCell; }
	/** Opens a search window for a kind of search (a SearchManager::TypeModes: a file hash for TYPE_TTH); `hub` is the hub
	it is limited to (all the hubs for none). */
	SearchFrame* openSearchFor(const QString& text, const QString& hub, int type);
	/** View > Message outbox...: shows the window of the messages that wait to be sent (the one that is open, if any). */
	MessageOutboxDialog* showOutbox();
	/** Asks for the file list of a user (the folder `directory` is shown first when that is not empty); the window
	opens when the list is there. For ourselves it opens at once. */
	void requestFileList(const QString& cid, const QString& hub, const QString& nick, const QString& directory);
	/** Opens the window of a list that is in a file; the one this user has already is replaced. `activate` shows it even
	when the settings say that file lists open in the background. */
	FileListFrame* openFileList(const QString& file, const QString& directory, const QString& cid, const QString& hub, const QString& nick, qint64 speed, bool activate);
	/** Opens our own file list. */
	FileListFrame* openOwnList(const QString& directory = QString());
	/** What came of a request for a folder: shown in the window of the user (a new one when there is none). */
	FileListFrame* openPartialList(const QString& cid, const QString& hub, const QString& xml);
	/** The window of the file list of a user, if there is one. */
	FileListFrame* fileListOf(const QString& cid) const;
	/** Opens a text viewer for a file (one for each call); `temporary` is for a file that is deleted when the window closes. */
	TextFrame* openText(const QString& file, bool temporary);
	/** What a link asks for; `hub` is the hub it was seen in, which a search from a magnet link is limited to.
	 * @param sender The CID of the user who sent it in a private chat, and the hub of that chat: a file of a magnet link is asked for there first. */
	void openLink(const QUrl& url, const QString& hub, const QString& sender = QString(), const QString& senderHub = QString());
	/** Whether an argument of the command line is a link that this program opens (a hub or a magnet link). */
	static bool isLink(const QString& argument);
	/** The whole path of the package of a plugin (.dcext2) that an argument names, by its path or its address; empty when it is none. */
	static QString packageOf(const QString& argument);
	/** A toolbar layout (comma separated button ids, an empty one is a separator) with the Experimental button: after Settings, or
	at the end; a layout that has it is returned as it is. */
	static std::string withExperimentalButton(const std::string& layout);
	/** A layout saved before the button existed gets it once (the default layout has it); it stays off when it is taken off after. */
	static void addExperimentalToolbarButton();
	/** Opens the links that the desktop gave (those that are not links of this program are left out) and brings the window
	to the front, also from the tray. */
	void openLinks(const QStringList& arguments);
	/** Opens a window that exists once ("FavHubs", "PublicHubs", ...) in a tab, or shows the tab it already has. Null
	for a name that is not one. */
	Frame* openFrame(const QString& id);
	/** Opens a file the way a double click in the older Windows program does: the own file list and the file lists of users in
	their window, anything else with the program the system has for it. */
	void openLocalFile(const QString& path);
	/** What opens a file that no window of the program takes (the desktop's program for it); the self-test puts its own. */
	void setUrlOpener(std::function<void (const QUrl&)> opener) {
		urlOpener = opener ? std::move(opener) : [](const QUrl& url) { QDesktopServices::openUrl(url); };
	}
	/** The folder of the DC++ settings that the program is to copy once it has closed (File > Import DC++ settings); empty for none. */
	QString pendingImport() const { return importFolder; }
	/** After a folder was chosen for File > Import DC++ settings: checks it holds DCPlusPlus.xml and asks the user; true when the user
	agreed (the program then closes and imports). The questions go through `prompts` (the self-test answers them). */
	bool requestImport(const QString& folder);
	void setImportPrompts(ImportPrompts prompts) { importPrompts = std::move(prompts); }
	/** What shows a page of the help (the help window; the self-test puts its own here). */
	void setHelpOpener(std::function<void (QWidget*, const QString&)> opener) {
		helpOpener = opener ? std::move(opener) : [](QWidget* parent, const QString& id) { showHelp(parent, id); };
	}
	QVector<Frame*> frames() const;
	/** The windows that were open when the program ended last time, in their order (the older Windows program's start): hubs,
	private chats, file lists, the windows of the View menu and text windows; the one that was in front is in front. */
	void restoreWindows();
	/** The Window menu: reconnects the hubs that are not connected. */
	void reconnectDisconnected();
	/** Closes all the hubs, or only those that are not connected. Asks first when the setting says so. */
	void closeHubs(bool disconnectedOnly);
	/** Closes the hubs of a favorite group, or (`reversed`) those that are not in it. */
	void closeHubGroup(const QString& group, bool reversed);
	/** Closes all private chats, or only those whose user is not online. */
	void closePrivateChats(bool offlineOnly);
	void closeFileLists();
	void closeSearches();
	/** The list of transfers (for the self-test). */
	TransferView* transfers() const { return transferView; }
	/** What the log shows (for the self-test). */
	QString logText() const;
	/** What the status bar says of the hubs, as "normal/registered/op" (for the self-test). */
	QString hubsText();
	/** File > GeoIP database update: downloads the country database now (the program does it on its own once a day when it
	is older, unless it was started with --passive). */
	void updateGeo();
	/** The country database or the way countries are shown changed: the lists of users, search results and transfers show them again. */
	void refreshGeo();
	/** What decides where the country database comes from changed: the download starts again. */
	void geoSettingsChanged();
	/** The country database updater (for the self-test). */
	GeoIpUpdate* geoUpdater() const { return geoUpdate.get(); }
	/** Help > Check for updates: looks for a new version of the program now, and says so when there is none. */
	void checkForUpdates();
	/** From now on the program looks for one on its own, once a day while the setting is on, and removes what its last update left. */
	void startUpdateChecks();
	/** The updater (for the self-test). */
	Updates* updater() const { return updates.get(); }
	/** What main() installs when the core is stopped: the user wants the new version now. */
	const std::optional<Updates::Plan>& pendingUpdate() const { return updatePlan; }
	/** Whether the program downloads the country database on its own (when it is due, and when its settings change). */
	void setGeoAutoUpdate(bool on) { geoAuto = on; }
	/** The message cell of the status bar: the last message of the log, or what a window says (for the self-test). */
	QString statusText() const;
	/** Tells the status bar's message cell (with the time in front, as the Windows status bar does). */
	void setStatusText(const QString& text, qint64 time = 0);
	/** The last messages of the status bar, as the cell shows them (time in front), the newest last: what its tool tip lists. */
	QStringList statusHistory() const;
	/** The open windows in the order of the tabs, one line each ("hub <address>", "pm <nick>", "list <path or own>", "text <path>", "bbs <address>" or
	the id of the window), and the one in front marked with a "*" in front (for the self-test). */
	QStringList windowSummary() const;
	/** Shows the tab of a page (for the self-test). */
	void showPage(QWidget* page);
	/** Marks the tab of a page that is not in front (its caption goes bold) when the "Tabs" setting is on; the mark
	goes when the tab is shown. `boldSetting` is a dcpp::SettingsManager::BoolSetting (BOLD_HUB and so on). */
	void markTab(QWidget* page, int boldSetting);
	bool isTabMarked(QWidget* page) const;
	/** What the title of the window says while this page is in front, which is also the title of the menu of its tab. */
	QString titleOf(QWidget* page) const;

	/** Locks the client until the lock password is typed (the menus, the toolbars, the tabs, the transfers and the status bar
	go; a panel asks for the password). False when no lock password is set or the window is closing; true also when a dialog is
	open, and the client locks once it is closed. */
	bool lock();
	bool isLocked() const { return locked; }
	/** Reads the password box of the lock panel: the client unlocks when it holds the lock password, else the panel says so. */
	void tryUnlock();
	/** Runs `f` now, or once the client is unlocked (what a balloon or a link asked for while it was locked). */
	void runUnlocked(std::function<void ()> f);
	LockPanel* lockPanel() const { return lockWidget; }
	/** The tabs of the window. */
	QTabWidget* tabView() const { return tabs; }

	/** The tab of a log of a plugin (DCAPI2 log_open), one for each log. The plugin opens it without taking the focus; the user
	opens it again, and goes to it, from the Plugins menu. */
	PluginLogFrame* openPluginLog(quint64 id, const dcpp::PluginLogs::Log& log, bool activate);
	/** Closes the tab of a frame the program opened for something else than the user's choice (the log of a plugin). */
	void closeFrame(Frame* frame);
	/** What a plugin says (DCAPI2 notify): a balloon of the notifications, with the tray's message or the status bar's. */
	void pluginNotice(const QString& title, const QString& text);
	/** A plugin was installed, removed, started or stopped. */
	void pluginsChanged();

	/** What asks before the program exits, when the settings say so. The real ones are dialogs; the self-test puts its own. The
	password is null when the question was canceled. */
	struct ExitPrompts {
		std::function<QString (QWidget* parent)> password;
		std::function<void (QWidget* parent)> wrongPassword;
		std::function<bool (QWidget* parent)> reallyExit;
	};
	void setExitPrompts(ExitPrompts prompts) { exitPrompts = std::move(prompts); }
	/** Whether the program may exit now: the lock password when "Ask for the lock password before exiting" is on, else the
	question "Really exit?" when "Confirm application exit" is on. */
	bool confirmExit();
	/** Closes the window without the questions of confirmExit: the program was told to end (a signal, the end of a
	self-test), not asked by the user. */
	void closeNow();

	/** Listens for the end of the session, which the desktop and the computer tell on the buses of the session and of the system. */
	void watchSessionEnd();
	/** The session ends (the user logs out, the computer shuts down, the desktop is gone): saves what the older Windows program saves then. */
	void sessionEnds();
	/** Saves the settings, with the windows that are open and the place and the parts of this one. */
	void saveSettings();

	/** How long it is since the last key or mouse use, of the computer or, where that is not known, of the program (the "inactivity" of the
	setting that turns the away mode on). */
	qint64 idleMilliseconds() const;
	/** For the self-test: pretends the last key or mouse use was `milliseconds` ago. */
	void setLastInputAgo(qint64 milliseconds);

	/** The icon in the tray of the desktop (for the self-test). */
	Tray* trayIcon() const { return tray; }
	/** The file with what the window keeps for itself (its geometry, the size of the text of the chats). */
	QString settingsFile() const { return settingsPath(); }
	/** The screen was locked or unlocked (the desktop said so): with the setting on, the program is away while it is locked. */
	void computerLocked(bool locked);
	/** Whether the lock of the screen made the program away (for the self-test). */
	bool isAwayForLock() const { return awayForLock; }
	/** Shows the window again after it was minimized (to the tray or not) and brings it to the front. */
	void restoreFromTray();
	/** The icon is shown when the setting says so (always), and while the window is hidden for it. */
	void updateTrayVisibility();
	/** A file was downloaded: the notification (a file list that was asked for is told when its window opens). */
	void downloadFinished(const QString& file);
	/** What the last balloon said: the title and the text (for the self-test). */
	QString lastBalloon() const { return balloonShown; }
	/** What all of them said, in the order they came (for the self-test). */
	QStringList balloons() const { return balloonsShown; }
	/** The toolbar (it is there when it is hidden, too). */
	MainToolBar* toolBar() const { return toolbar; }
	/** The View menu: the menu bar (Ctrl+0), the toolbar (Ctrl+1), the transfers (Ctrl+2) and the status bar (Ctrl+3) are
	shown or hidden; the choice is a setting. */
	void switchMenuBar();
	void switchToolbar();
	/** Fill the theme picker of the toolbar again (the themes on disk, the current settings). */
	void reloadThemes();
	QComboBox* themeSelector() const { return themePicker; }
	void switchTransfers();
	void switchStatus();
	/** Brings the menu bar into view for one use (Alt or F10) when it is hidden; it goes when the menu is left. */
	void showMenuTemporarily();
	bool isMenuTemporary() const { return menuTemporary; }
	/** The menu of the favorite hubs (the drop-down of the toolbar button): the groups, with the hubs. */
	void fillFavoriteHubsMenu(QMenu* menu);
	/** The menu of the right button on the toolbar (customize, the size, hide); the caller deletes it. */
	QMenu* createToolbarMenu();

protected:
	bool event(QEvent* event) override;
	void closeEvent(QCloseEvent* event) override;
	void changeEvent(QEvent* event) override;
	void showEvent(QShowEvent* event) override;
	void moveEvent(QMoveEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;
	void keyReleaseEvent(QKeyEvent* event) override;
	bool eventFilter(QObject* watched, QEvent* event) override;
#ifdef Q_OS_WIN
	bool nativeEvent(const QByteArray& type, void* message, qintptr* result) override;
#endif

private Q_SLOTS:
	/** File > Quick connect: a hub address, or a magnet link. */
	void connectToHub();
	/** File > Connect to a favorite hub group. */
	void connectToGroup();
	void closeCurrentTab();
	void reconnectCurrentHub();
	void privateChatWith();
	void about();
	/** The settings dialog (File > Settings). */
	void openSettings();
	void openSettingsPage(const QString& page);
	/** A setting changed in the Experimental window took effect: the parts of the program that show it follow. */
	void experimentalSettingApplied(int setting);
	/** The cells of the status bar are refreshed (every second, as the Windows updateStatus). */
	void updateStatus();
	void onLog(qint64 time, int severity, const QString& area, const QString& text);
	void onLink(const QUrl& url);
	void onCurrentChanged();
	/** The name and version of the program, and the tab in front (not while the client is locked). */
	void updateTitle();
	void onDirectMessage(const nox::PmEvent& event);

private:
	class QueueListener;

	QWidget* tabWidget(int tab) const;
	HubWidget* hubAt(int tab) const;
	PmWidget* privateAt(int tab) const;
	PmWidget* privateTab(const QString& cid) const;
	/** Gives the web server what it needs to use the windows (see WebServerManager::WindowHandlers), and takes it back. */
	void attachWebServer();
	void detachWebServer();
	/** Closes a tab; for a hub it asks first when the setting says so (unless `confirm` is false). */
	void closeTab(int tab, bool confirm = true);
	/** Shows a page of the help by its id (IDH_INDEX, IDH_CHANGELOG...), and what F1 shows: the help of the window in front. */
	void showHelpPage(const QString& id);
	/** File > Import DC++ settings...: asks for the settings file of DC++, and when it is one and the user agrees, closes the
	program to import it (main() starts it again with --import). `requestImport` is the part after the file was chosen: whether
	the user agreed. */
	void importSettings();
	/** The items of the Plugins menu (File > Plugins and the drop-down of the toolbar's button): Add and Configure, then a submenu
	for each plugin. */
	void fillPluginMenu(QMenu* menu);
	void showContextHelp();
	void unlock();
	void lockWhenFree();
	void updateTab(QWidget* page);
	/** Closes the pages (after one question, for hubs, when there are any and the setting says so). */
	void closePages(const QVector<QWidget*>& pages);
	/** The name of a favorite hub group, chosen by the user; empty when none was. */
	QString chooseFavoriteGroup(const QString& title);
	void openHubs(const QStringList& urls);
	/** The context menu of a tab. */
	void tabMenu(const QPoint& position);
	/** Opens a search window; `hub` is the hub it is limited to (all the hubs for none). */
	void openSearch(const QString& text, const QString& hub);
	/** Asks what to do with a magnet link (unless the choice was remembered) and does it. */
	/** @param sender The CID of the user who sent the link in a private chat, and the hub of that chat. */
	void openMagnet(const QString& url, const QString& hub, const QString& sender = QString(), const QString& senderHub = QString());
	/** Adds the tab of a frame; `activate` shows it. */
	void addFrame(Frame* frame, bool activate = true);
	void connectFileList(FileListFrame* frame);
	/** File > Open file list: asks for a file. */
	void chooseFileList();
	void matchDownloadedLists();
	void refreshShare();
	void openDownloads();
	void showIndexing();
	/** The hub tabs show the tab text of their favorite, so a change of the favorites changes them. */
	void refreshHubTabs();
	bool checkNick();
	/** Shows a private message in its window, opening one if the settings say so; `source` is the hub it came
	through (none for a direct channel). */
	void showPrivate(HubWidget* source, const PmEvent& event);
	void rememberWindows();
	/** The button "Recent windows": the hubs, private chats and file lists that were open before. */
	void fillRecentsMenu(QMenu* menu);
	void configureRecent(const QString& id, const QString& title);
	/** A window of a kind that is listed in the recent ones was opened (or changed its name). */
	void addRecent(QWidget* page);
	void updateRecent(QWidget* page);
	void initTray();
	void initTaskbar();
	void fillTrayMenu();
	/** The window was minimized, or is back: does what the settings say of that, once for each. */
	void countMinimized(bool now);
	/** Whether the window goes to the tray when it is minimized. */
	bool goesToTray() const;
	/** The window gets the place and the state it had at the last end. */
	void restorePlace(const QSettings& settings);
	void restoreLayout(const QSettings& settings);
	/** Takes in where the window is, unless it is maximized or has the whole screen (see normalPlace). */
	void notePlace();
	void windowMinimized();
	void windowRestored();
	/** What the window of the platform says of its state (see showEvent). */
	void handleWindowState(Qt::WindowState state);
	/** A balloon of the notifications: one of the desktop's own when it shows them, else through the tray when there is one, else in
	the status bar. */
	void showBalloon(const QString& title, const QString& text, const std::function<void ()>& clicked, const char* icon);
	void initToolbar();
	void initThemeSelector();
	/** Apply the theme of that name (the toolbar's picker). */
	void applyThemeNamed(const QString& name);
	/** The buttons of the windows that are open are down. */
	void updateToolbar();
	/** Opens all the hubs of a favorite group. */
	void connectGroup(const QString& group);
	void setToolbarSize(int size);
	void setToolbarIcons(int size);
	/** The menu bar goes after a temporary show, once its menus are left. */
	void hideTemporaryMenu();
	QString settingsPath() const;
	/** Saves the settings every SETTINGS_SAVE_INTERVAL minutes (not at all with 0). */
	void setSaveTimer();

	CoreHost* core;
	std::unique_ptr<PictureDownloads> pictureDownloads;
	std::unique_ptr<PrivateChats> chats;
	std::unique_ptr<FavoriteEvents> favoriteEvents;
	std::unique_ptr<QueueListener> queueListener;
	QTabWidget* tabs = nullptr;
	/** The tabs, and the lock panel that takes their place while the client is locked. */
	QStackedWidget* centralStack = nullptr;
	/** The time (milliseconds since the epoch) of the last key or mouse use, and whether the away mode is on because of the lack of it. */
	qint64 lastInputAt = 0;
	/** The self-test says when that was. */
	bool lastInputPretended = false;
	bool awayIdle = false;
	void checkIdle();
	LockPanel* lockWidget = nullptr;
	bool locked = false;
	/** The lock waits for the dialog that is open. */
	bool lockPending = false;
	/** The actions of the window itself (the shortcuts of the menus) that are taken away while it is locked. */
	QList<QAction*> lockedActions;
	/** What was asked for while the client was locked (a balloon was clicked, a link came). */
	std::vector<std::function<void ()>> afterUnlock;
	ExitPrompts exitPrompts;
	bool exitWithoutAsking = false;
	QDockWidget* transfersDock;
	TransferView* transferView;
	/** The text of the log for the self-test (the window of the system log shows what the settings say). */
	QStringList logLines;
	/** What the message cell of the status bar said last, for its tool tip. */
	QStringList statusLines;
	/** The items of the View menu that open a window, by the id of the window (checked while it is open). */
	QHash<QString, QAction*> viewActions;
	std::function<void (const QUrl&)> urlOpener = [](const QUrl& url) { QDesktopServices::openUrl(url); };
	QMenu* pluginMenu = nullptr;
	QString importFolder;
	ImportPrompts importPrompts = ImportPrompts::boxes();
	std::function<void (QWidget*, const QString&)> helpOpener = [](QWidget* parent, const QString& id) { showHelp(parent, id); };
	/** The cells of the status bar in the order of the Windows status bar: message, away, Private Send, hub counts, upload slots,
	share size, files shared, total downloaded and uploaded, speeds, limits. */
	void initStatusBar();
	void updateAwayStatus();
	void updateCounts();
	void updatePrivateSend();
	void handlePrivateSend();
	void slotsMenu(const QPoint& at);
	void limiterMenu(bool upload, const QPoint& at);
	StatusMessage* messageCell = nullptr;
	StatusCell* awayCell = nullptr;
	StatusCell* privateSendCell = nullptr;
	StatusCell* countsCell = nullptr;
	StatusCell* slotsCell = nullptr;
	StatusCell* shareSizeCell = nullptr;
	StatusCell* filesSharedCell = nullptr;
	StatusCell* downTotalCell = nullptr;
	StatusCell* upTotalCell = nullptr;
	StatusCell* downDiffCell = nullptr;
	StatusCell* upDiffCell = nullptr;
	StatusCell* downLimitCell = nullptr;
	StatusCell* upLimitCell = nullptr;
	/** The state of the user, as the Windows status bar has it: available or away (a double click switches). */
	bool away = false;
	bool fullSlots = false;
	bool privateSendBlink = false;
	bool privateSendOpen = false;
	PrivateSendOpener privateSendOpener;
	qint64 lastShareRead = 0;
	quint64 lastTick = 0;
	quint64 lastUp = 0;
	quint64 lastDown = 0;
	std::unique_ptr<PrivateSendNotifications> privateSend;
	std::unique_ptr<GeoIpUpdate> geoUpdate;
	bool geoAuto = true;
	void checkGeoUpdate();
	std::unique_ptr<Updates> updates;
	std::optional<Updates::Plan> updatePlan;
	QPointer<UpdateDialog> updateDialog;
	/** A new version was found while nobody could see a window say so. */
	bool updateWaiting = false;
	void updateChecked(const QString& error, bool asked);
	/** `asked`: the user wants to see it. Otherwise it leaves the focus where it is: somebody may be typing. */
	void showUpdate(bool asked);
	Tray* tray = nullptr;
	/** The previews of the tabs in the taskbar of Windows; null elsewhere, and with the setting off. */
	Taskbar* taskbar = nullptr;
	SessionLock* sessionLock = nullptr;
	SessionEnd* sessionEnd = nullptr;
	/** The away mode was raised for a locked screen and is not lowered yet. */
	bool awayForLock = false;
	/** The window counts as minimized. (On Wayland that is not always what Qt says; see changeEvent.) */
	bool minimized = false;
	/** The focus was elsewhere since the window was minimized. */
	bool focusLeft = false;
	/** The window is hidden because it was minimized to the tray. Only restoreFromTray ends that, whatever the desktop says of a window
	that is not there. */
	bool inTray = false;
	/** What the window was when it was hidden (maximized, the full screen, or neither). */
	Qt::WindowStates trayState;
	/** The place of the window when it is neither maximized nor full screen. Qt has a note of it too (normalGeometry), but takes the
	maximized window for the normal one with a window manager that says of the new size before it says "maximized" (xfwm4). */
	QRect normalPlace;
	/** Runs for a moment after each move, until the window manager has said everything. */
	QTimer* placing = nullptr;
	/** The transfers were a window of their own and are hidden with the main window. */
	bool transfersInTray = false;
	/** Runs for a moment after restoreFromTray on X11 (see changeEvent). */
	QTimer* restoring = nullptr;
	/** Set while the window closes: what hides with it is not a choice of the user. */
	bool closing = false;
	QString balloonShown;
	QStringList balloonsShown;
	MainToolBar* toolbar = nullptr;
	QToolBar* themeBar = nullptr;
	QComboBox* themePicker = nullptr;
	QAction* menuBarAction = nullptr;
	QAction* toolbarAction = nullptr;
	QAction* statusAction = nullptr;
	/** The menu bar is in view for one use, though the setting hides it. */
	bool menuTemporary = false;
	/** Alt was pressed and nothing since: letting go of it brings the menu bar. */
	bool altAlone = false;
	QTimer* timer;
	QTimer* saveTimer;
	/** The threads that match the lists of the folder of file lists (a menu item); they are joined when the window goes. */
	std::vector<std::thread> matchers;
};

} // namespace nox
