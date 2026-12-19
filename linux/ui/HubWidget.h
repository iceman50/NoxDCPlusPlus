/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The window of one hub: its chat, what you type, and its users.

#pragma once

#include "HubSession.h"

#include <QStringList>
#include <QUrl>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QMenu;
class QSortFilterProxyModel;
class QTableView;

namespace nox {

class ChatInput;
class ChatView;
class UserModel;

class HubWidget : public QWidget {
	Q_OBJECT

public:
	/** Opens the hub and connects to it. */
	explicit HubWidget(const QString& url, QWidget* parent = nullptr);
	~HubWidget() override;

	HubSession* session() const { return hub; }
	QString url() const { return hub->url(); }
	/** The name the hub gave itself, or its address until it has. */
	QString title() const;
	/** What the tab says: the tab text of the hub's favorite when it has one, else the title. */
	QString tabTitle() const;
	/** What the page says of the hub and the connection, in one line. */
	QString summary() const;
	UserModel* users() const { return model; }
	/** What the user table shows, in the order it shows it: the users without the hidden ones, sorted and filtered. */
	QSortFilterProxyModel* listedUsers() const { return proxy; }
	/** The line the user types in (for the self-test). */
	ChatInput* inputBox() const { return input; }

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

	/** Says something in the chat that is the program's own (a note, an error). */
	void note(ChatLine::Kind kind, const QString& text);
	/** Shows a private message in the chat, for the ones that get no window of their own. */
	void showPrivate(const PmEvent& event);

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
	void onUserMenu(const QPoint& position);

private:
	void refreshHeader();
	void command(const QString& line);
	void sendLine(const QString& text, bool thirdPerson);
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
	QLabel* header;
	ChatView* chat;
	ChatInput* input;
	QLineEdit* filter;
	QTableView* table;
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
