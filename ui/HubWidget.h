/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The window of one hub, laid out as the one of the older Windows program: what the hub is, in the middle at the top; the chat, and
// its users with their filter, the size of their icons and the button of the bulletin boards under them; what you type, over
// the whole width; and the status row, with the last message, the lock of an encrypted connection and the numbers of the users.

#pragma once

#include "HubSession.h"

#include <QIcon>
#include <QStringList>
#include <QUrl>
#include <QWidget>

#include <memory>

class QCheckBox;
class QComboBox;
class QMenu;
class QPushButton;
class QSortFilterProxyModel;
class QSplitter;
class QTableView;
class QTimer;

namespace nox {

class ChatDrops;
class ChatInput;
class ChatView;
class EmojiButton;
class HubBbs;
class ListFilter;
class LoginPanel;
class PageHeader;
class StatusCell;
class StatusRow;
class UserModel;
class WorkQueue;

class HubWidget : public QWidget {
	Q_OBJECT

public:
	/** Opens the hub and connects to it. */
	explicit HubWidget(const QString& url, QWidget* parent = nullptr);
	~HubWidget() override;

	HubSession* session() const { return hub; }
	/** The countries of the users are looked up again (the country database or the way countries are written changed). */
	void refreshCountries();
	QString url() const { return hub->url(); }
	/** The name the hub gave itself, or its address until it has. */
	QString title() const;
	/** What the tab says: the tab text of the hub's favorite when it has one, else the title. */
	QString tabTitle() const;
	/** What the window is called while it is in front: the name and the description of the hub, and its address. */
	QString windowTitle() const;
	/** The icon of the tab: the hub, connected or not, with the mark of what the user is in it. */
	QIcon tabIcon() const;
	/** What the page says of the hub and the connection, in one line. */
	QString summary() const;
	UserModel* users() const { return model; }
	/** What the user table shows, in the order it shows it: the users without the hidden ones, sorted and filtered. */
	QSortFilterProxyModel* listedUsers() const { return proxy; }
	/** The line the user types in (for the self-test). */
	ChatInput* inputBox() const { return input; }
	/** The button next to the box that offers the emoji (for the self-test). */
	EmojiButton* emojiButton() const { return emojiBox; }
	/** The "RTF..." button next to the box: there (not hidden) while the hub takes rich text (for the self-test). */
	QPushButton* richTextButton() const { return rtfButton; }
	/** Shows or hides the button, as the hub and the settings say now. */
	void updateRichText();
	/** What the button does: the editor of rich text, sending what it finishes with. */
	void openRichEditor();
	/** The chat, and what takes the files that are dropped on it (for the self-test). */
	ChatView* chatView() const { return chat; }
	ChatDrops* chatDrops() const { return drops; }

	/** The chat as plain text (for the self-test and for copying). */
	QString chatText() const;
	void clearChat(int linesToKeep = 0);
	/** Types a line as the user would. */
	void submit(const QString& line);

	/** Whether the hub is a favorite. */
	bool isFavorite() const;
	/** The hub is added to the favorites with its name, description and the password typed for it; a note in the chat
	says what happened. */
	void addAsFavorite();
	void removeFavoriteHub();
	/** Asks for the text of the tab, to keep with the favorite or, for a hub that is not one, until it is closed. */
	void askTabText();
	/** Copies the address of the hub (with its key print for an encrypted hub) to the clipboard. */
	void copyAddress(bool keyprint);
	/** Opens the chat log of the hub, or its status log. */
	void openLog(bool status);
	/** The list of users is shown; it is a setting, as in the Windows window. */
	bool usersShown() const;
	void setUsersShown(bool shown);
	/** Goes to another hub in this window. */
	void redirect(const QString& target);
	/** The items of the tab's context menu (the Windows window's tab menu). */
	void fillTabMenu(QMenu* menu);
	/** Completes the nick before the cursor, as Tab does; `backwards` is Shift+Tab (the whole nick). For the self-test. */
	void completeNick(bool backwards);

	/** Says something that is the program's own (a note, an error): in the status row, and in the chat if the settings want
	status messages there. */
	void note(ChatLine::Kind kind, const QString& text);
	/** Says something in the status row only, and in the log of status messages. */
	void statusOnly(const QString& text);
	/** Answers a command (/help, /info): always in the chat. */
	void tell(const QString& text);
	/** Shows a private message in the chat, for the ones that get no window of their own. */
	void showPrivate(const PmEvent& event);
	/** Writes a text of the program's own that must be seen (what /bbs lists, a post that was read): `markup` is how it looks, `plain`
	what the log keeps. Unlike a status, it is shown also when the settings keep statuses out of the chat. */
	void addDocument(const QString& plain, const QString& markup, qint64 time);
	/** The "BBS" button, which is there while the hub has bulletin boards. */
	QPushButton* bbsButton() const { return bbsBox; }
	/** The click on it: the window of the boards (the main window opens it). */
	void openBbs();
	/** What the window does for the bulletin boards (for the self-test). */
	HubBbs* bbsHelper() const { return bbs.get(); }
	/** The box that chooses the size of the icons of the user list: Default, or one of the sizes a hub can have. */
	QComboBox* userIconSizeBox() const { return iconSizeBox; }
	/** The size of the icons that the user list has now, in pixels. */
	int userIconSize() const { return iconPixels; }
	/** The table of users (for the self-test). */
	QTableView* userTable() const { return table; }
	/** The filter of the users, the panel that asks for the password, and the status row (for the self-test). */
	ListFilter* userFilter() const { return filter; }
	LoginPanel* loginPanel() const { return login; }
	StatusRow* statusBarRow() const { return statusRow; }
	PageHeader* pageHeader() const { return header; }
	/** Brings the numbers in the status row up to date now (they follow a little later by themselves). */
	void refreshStatus();
	/** Reads the size from the hub's favorite (and the settings) again; used when a favorite changed. */
	void readUserIconSize();

	/** The menu of the users with these nicks (what the right button gives on them); the caller deletes it. For the
	self-test, which cannot click. */
	QMenu* userMenuFor(const QStringList& nicks);

Q_SIGNALS:
	/** Something was added to the chat: the tab is marked when the window is not in front. */
	void activity();
	/** A line of chat was added (what a notification says: "<nick> text"). */
	void chatReceived(const QString& text);
	void titleChanged(const QString& title);
	void stateChanged(nox::HubSession::State state);
	/** The user asked to search the hub: /search text, or "Search hub" in the tab menu (empty text). */
	void searchRequested(const QString& text, const QString& hub);
	/** "Search Hubs for ..." or "Search this hub for ..." in the menu of the chat (`type` is a SearchManager::TypeModes). */
	void searchTextRequested(const QString& text, int type, const QString& hub);
	/** /close: the window is to be closed. */
	void closeRequested();
	/** The window of the bulletin boards of this hub is to be shown (the button, or the tab menu). */
	void bbsRequested(const QString& url);
	/** The hub got or lost its bulletin boards, or the boards changed: what follows the hub looks again. */
	void bbsChanged();
	/** /lock was typed (and a lock password is set): the client locks. */
	void lockRequested();
	/** A command opens a window that exists once (/about:config). */
	void frameRequested(const QString& id);
	/** /join: another hub, in a window of its own. */
	void joinRequested(const QString& url);
	/** /getlist: the file list of a user. */
	void fileListRequested(const nox::UserRow& user, const QString& hub);
	/** A link in the chat was clicked; the main window knows what to do with it. */
	void linkActivated(const QUrl& url);
	void userCountChanged(int count);
	/** A private message came through this hub. */
	void privateMessage(const nox::PmEvent& event);
	/** /pm user text: the text goes to the chat that is opened. */
	void privateMessageToSend(const nox::UserRow& user, const QString& text);
	/** The user asked to chat in private with a user of this hub. */
	void privateChatRequested(const nox::UserRow& user);

private Q_SLOTS:
	void onState(nox::HubSession::State state, const QString& text);
	void onInfo(const QString& name, const QString& description);
	void onChat(const nox::ChatLine& line);
	void addLine(const ChatLine& line);
	void onUsers(const QVector<nox::UserOp>& operations);
	void onPassword();
	void onReturn();
	void onRedirect(const QString& target, bool downgrade);
	void onAnchor(const QUrl& url);
	void onUserDoubleClicked(const QModelIndex& index);
	/** What the setting for a double click on a user says (a file list, a private chat, the name in the message box). */
	void activateUser(const UserRow& user);
	void onUserMenu(const QPoint& position);

private:
	void refreshHeader();
	/** The lock in the status row: there while the connection is encrypted. */
	void refreshSecure();
	/** The answer of the panel, or of /password. */
	void passwordGiven();
	/** The button of the bulletin boards is under the list of users, or in the status row while the list is hidden. */
	void placeBbsButton();
	/** Says at the message box why what was typed was not sent. */
	void refuse(const QString& title, const QString& text);
	/** Keeps the order, widths and sort of the user list in the settings (HUBFRAME_ORDER, HUBFRAME_WIDTHS, HUBFRAME_SORT). */
	void saveColumns();
	void command(const QString& line);
	/** Sends a line to the chat of the hub; false when it was not sent, which is said at the message box. */
	bool sendLine(const QString& text, bool thirdPerson);
	/** Sends Markdown as RTF0 (/rtf, /stats rtf), or says why it was not sent; `report` is a report of the program (its
	messages say what to check in the layouts). */
	void sendRichLine(const QString& text, bool report);
	/** What to tell of a message sent as RTF0 that was not sent (empty when it was). */
	static QString richFailure(HubSession::RichResult result, bool report);
	QStringList nicks() const;
	/** The users that are chosen in the table, in the order of the model. */
	QVector<UserRow> selectedUsers() const;
	QMenu* makeMenu(const QVector<UserRow>& users);
	/** The commands that the hub gives for its own menus (a separator first, nothing when it gave none). */
	void addHubCommands(QMenu* menu);
	void mention(const QStringList& nicks);

	HubSession* hub;
	UserModel* model;
	QSortFilterProxyModel* proxy;
	PageHeader* header;
	ChatView* chat;
	ChatInput* input;
	ChatDrops* drops;
	ListFilter* filter;
	QTableView* table;
	QSplitter* splitter;
	LoginPanel* login;
	StatusRow* statusRow;
	StatusCell* secureCell;
	StatusCell* usersCell;
	StatusCell* sharedCell;
	StatusCell* averageCell;
	QTimer* statusTimer;
	/** The lines about users who came and went that there was no time for yet. */
	WorkQueue* comings;
	/** The hub has asked for the password and has no answer yet. */
	bool waitingForPassword = false;
	QPushButton* bbsBox = nullptr;
	QPushButton* rtfButton = nullptr;
	EmojiButton* emojiBox = nullptr;
	QComboBox* iconSizeBox = nullptr;
	int iconPixels = 16;
	std::unique_ptr<HubBbs> bbs;
	int userIconSizeOverride() const;
	void updateUserIconSize();
	void userIconSizeChosen();
	QString stateText;
	/** The text of the tab of a hub that is not a favorite. */
	QString temporaryTabText;
	QWidget* usersPane = nullptr;
	QCheckBox* showUsersBox = nullptr;
	/** The state of the nick completion: the text it started from, the nicks that match, and whether the matches were listed. */
	QString completePrefix;
	QStringList completeNicks;
	bool inCompletion = false;
};

} // namespace nox
