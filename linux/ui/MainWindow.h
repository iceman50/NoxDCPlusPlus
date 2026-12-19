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

#include <functional>
#include <memory>
#include <thread>
#include <vector>

#include <QDesktopServices>
#include <QHash>
#include <QMainWindow>
#include <QString>
#include <QUrl>
#include <QVector>

class QDockWidget;
class QAction;
class QKeyEvent;
class QLabel;
class QMenu;
class QTabWidget;
class QTimer;

namespace nox {

class ClickLabel;
class CoreHost;
class FavoriteEvents;
class FileListFrame;
class Frame;
class HubWidget;
class MainToolBar;
class MessageOutboxDialog;
class PmWidget;
class PrivateChats;
class SearchFrame;
class TextFrame;
class Tray;
class TransferView;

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
	/** What a link asks for; `hub` is the hub it was seen in, which a search from a magnet link is limited to. */
	void openLink(const QUrl& url, const QString& hub);
	/** Whether an argument of the command line is a link that this program opens (a hub or a magnet link). */
	static bool isLink(const QString& argument);
	/** Opens the links that the desktop gave (those that are not links of this program are left out) and brings the window
	to the front, also from the tray. */
	void openLinks(const QStringList& arguments);
	/** Opens a window that exists once ("FavHubs", "PublicHubs", ...) in a tab, or shows the tab it already has. Null
	for a name that is not one. */
	Frame* openFrame(const QString& id);
	/** Opens a file the way a double click in the Windows program does: the own file list and the file lists of users in
	their window, anything else with the program the system has for it. */
	void openLocalFile(const QString& path);
	/** What opens a file that no window of the program takes (the desktop's program for it); the self-test puts its own. */
	void setUrlOpener(std::function<void (const QUrl&)> opener) { urlOpener = std::move(opener); }
	QVector<Frame*> frames() const;
	/** The windows that were open when the program ended last time, in their order (the Windows program's start): hubs,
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
	/** What the status bar says of the hubs (for the self-test). */
	QString hubsText();
	/** The open windows in the order of the tabs, one line each ("hub <address>", "pm <nick>", "list <path or own>", "text <path>" or
	the id of the window), and the one in front marked with a "*" in front (for the self-test). */
	QStringList windowSummary() const;
	/** Shows the tab of a page (for the self-test). */
	void showPage(QWidget* page);
	/** Marks the tab of a page that is not in front (its caption goes bold) when the "Tabs" setting is on; the mark
	goes when the tab is shown. `boldSetting` is a dcpp::SettingsManager::BoolSetting (BOLD_HUB and so on). */
	void markTab(QWidget* page, int boldSetting);
	bool isTabMarked(QWidget* page) const;

	/** The icon in the tray of the desktop (for the self-test). */
	Tray* trayIcon() const { return tray; }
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
	void closeEvent(QCloseEvent* event) override;
	void changeEvent(QEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;
	void keyReleaseEvent(QKeyEvent* event) override;
	bool eventFilter(QObject* watched, QEvent* event) override;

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
	void refreshTotals();
	void onLog(qint64 time, int severity, const QString& area, const QString& text);
	void onLink(const QUrl& url);
	void onCurrentChanged();
	void onDirectMessage(const nox::PmEvent& event);

private:
	class QueueListener;

	QWidget* tabWidget(int tab) const;
	HubWidget* hubAt(int tab) const;
	PmWidget* privateAt(int tab) const;
	PmWidget* privateTab(const QString& cid) const;
	/** Closes a tab; for a hub it asks first when the setting says so (unless `confirm` is false). */
	void closeTab(int tab, bool confirm = true);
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
	void openMagnet(const QString& url, const QString& hub);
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
	void fillTrayMenu();
	void windowMinimized();
	void windowRestored();
	/** A balloon of the notifications: through the tray when there is one, else in the status bar. */
	void showBalloon(const QString& title, const QString& text, const std::function<void ()>& clicked, const char* icon);
	void initToolbar();
	/** The buttons of the windows that are open are down. */
	void updateToolbar();
	/** Opens all the hubs of a favorite group. */
	void connectGroup(const QString& group);
	void setToolbarSize(int size);
	/** The menu bar goes after a temporary show, once its menus are left. */
	void hideTemporaryMenu();
	QString settingsPath() const;
	/** Saves the settings every SETTINGS_SAVE_INTERVAL minutes (not at all with 0). */
	void setSaveTimer();

	CoreHost* core;
	std::unique_ptr<PrivateChats> chats;
	std::unique_ptr<FavoriteEvents> favoriteEvents;
	std::unique_ptr<QueueListener> queueListener;
	QTabWidget* tabs;
	QDockWidget* transfersDock;
	TransferView* transferView;
	/** The text of the log for the self-test (the window of the system log shows what the settings say). */
	QStringList logLines;
	/** The items of the View menu that open a window, by the id of the window (checked while it is open). */
	QHash<QString, QAction*> viewActions;
	/** The status of the user, as the Windows status bar has it: available or away (a double click switches). */
	std::function<void (const QUrl&)> urlOpener = [](const QUrl& url) { QDesktopServices::openUrl(url); };
	ClickLabel* awayLabel;
	bool away = false;
	void updateAwayStatus();
	QLabel* hubsLabel;
	QLabel* shareLabel;
	ClickLabel* downLabel;
	ClickLabel* upLabel;
	Tray* tray = nullptr;
	/** The window is hidden because it was minimized to the tray. */
	bool inTray = false;
	QString balloonShown;
	QStringList balloonsShown;
	MainToolBar* toolbar = nullptr;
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
