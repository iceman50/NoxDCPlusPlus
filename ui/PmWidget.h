/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The window of a private chat with one user, laid out as the one of the older Windows program: who it is with, in the middle at the
// top; what was said; what you type; and the status row, with the last message, Private Send, and the channel the messages go
// through (a click on it gives the menu that changes it).

#pragma once

#include "HubTypes.h"
#include "PrivateChats.h"

#include <QUrl>
#include <QWidget>

class QMenu;
class QPushButton;
class QTimer;

namespace nox {

class ChatDrops;
class ChatInput;
class ChatView;
class EmojiButton;
class PageHeader;
class StatusCell;
class StatusRow;

class PmWidget : public QWidget {
	Q_OBJECT

public:
	/** `hub` is the address of the hub the chat starts in; `nick` is what the user was called there. */
	PmWidget(const QString& cid, const QString& hub, const QString& nick, QWidget* parent = nullptr);
	~PmWidget() override;

	QString cid() const { return userCid; }
	/** The chat, and what takes the files that are dropped on it (for the self-test). */
	ChatView* chatView() const { return chat; }
	ChatDrops* chatDrops() const { return drops; }
	QString hub() const { return hubUrl; }
	QString nick() const { return userNick; }
	/** What the user is known by (a tab's name). */
	QString title() const { return userNick; }
	/** What the window is called while it is in front: the nick, and the hubs both are in. */
	QString windowTitle() const;
	/** What is known of the user now: online or not, in which hubs, whether a direct channel is open. */
	PeerInfo peer() const { return info; }
	/** What the header says. */
	QString summary() const;
	QString chatText() const;
	/** The number of messages from the other party that have not been looked at (the window was not shown). */
	int unread() const { return unreadCount; }
	/** The window is being looked at: nothing is unread. */
	void markRead();
	/** How many of the messages came over a direct channel. */
	int directMessages() const { return directCount; }

	/** A message of this chat came in, or went out. */
	void add(const PmEvent& event);
	/** Says something of the program's own: in the status row, and in the chat if the settings want status messages there. */
	void note(ChatLine::Kind kind, const QString& text);
	/** Answers a command: always in the chat. */
	void tell(const QString& text);
	/** Types a line as the user would. */
	void submit(const QString& line);
	/** Sends a text to the user, as the program does of its own (an away message): no commands, no outbox. */
	bool sendText(const QString& text);
	/** Sends a message the web API wrote, as the window does for what is typed (the outbox applies; a failure is told in the chat
	and in the result). */
	bool sendFromWeb(const QString& text, bool thirdPerson);
	/** What the other client told over the direct channel: typing, that it has seen the messages, that it closed the window. */
	void peerEvent(PrivateChats::PeerEvent event);
	/** Whether the other client is typing (it tells so over a direct channel). */
	bool isRemoteTyping() const { return remoteTyping; }
	/** Whether a message to a user that is not online waits for a direct channel (the chat has had one). */
	bool requiresDirect() const { return requireDirect; }
	/** Whether the other client has been told that this user is typing (for the self-test). */
	bool isLocalTyping() const { return localTyping; }
	/** How often the other client said it was typing, and that it had seen the messages (for the self-test). */
	int typingEvents() const { return typings; }
	int seenEvents() const { return seens; }
	/** Puts a text in the box without sending it, as a user who is typing does (for the self-test). */
	void typeText(const QString& text);
	/** Asks for a direct encrypted channel to the user; what happens is told in the chat. */
	void openDirect() { startDirect(false); }
	/** Closes the direct channel, or gives up the attempt to open one; no new one is opened until the user asks for it. */
	void closeDirect() { endDirect(false); }
	/** An attempt to open a direct channel failed, or the channel closed (what the core tells). */
	void directFailed(const QString& token, const QString& reason);
	void directClosed(const QString& reason);
	/** The messages go through this hub from now on, not over a direct channel. */
	void changeHub(const QString& url);
	/** The items of the menu of the channel. */
	void fillChannelMenu(QMenu* menu);
	/** Looks at the user and the direct channel again (it does so by itself now and then too). */
	void refresh();
	/** Adds the items of the tab's menu: the menu of the user, and the user commands of the hub. */
	void fillTabMenu(QMenu* menu);
	/** Whether Private Send is on and running: its menu items and button are shown. */
	static bool privateSendReady();
	/** "Private Send...": starts a direct channel to the user when one can be (Private Send goes over it), and asks for the
	Private Send window of the contact. */
	void requestPrivateSend();
	/** A line about a private file (an offer, its progress): plain status text, never a command, a link or a message to send,
	and not in the log of the chat. */
	void privateSendNotice(const QString& text);
	/** The cells of the status row, and the row (for the self-test). */
	StatusCell* privateSendStatus() const { return sendCell; }
	StatusCell* channelStatus() const { return channelCell; }
	StatusRow* statusBarRow() const { return statusRow; }
	PageHeader* pageHeader() const { return header; }
	/** The box a message is typed in (for the self-test). */
	ChatInput* inputBox() const { return input; }
	/** The button next to the box that offers the emoji (for the self-test). */
	EmojiButton* emojiButton() const { return emojiBox; }
	/** The "RTF..." button next to the box: there (not hidden) while a message can be sent to the user as rich text (for the self-test). */
	QPushButton* richTextButton() const { return rtfButton; }
	/** What the button does: the editor of rich text, sending what it finishes with. */
	void openRichEditor();

Q_SIGNALS:
	/** Something was added to the chat: the tab is marked when the window is not in front. */
	void activity();
	/** The nick, the state or the number of unread messages changed: the tab shows them. */
	void changed();
	/** A link in the chat was clicked. */
	void linkActivated(const QUrl& url);
	/** The user asked to search the hub the chat goes through (/search). */
	void searchRequested(const QString& text, const QString& hub);
	/** "Search this hub for ..." in the menu of the chat (`type` is a SearchManager::TypeModes). */
	void searchTextRequested(const QString& text, int type, const QString& hub);
	/** /close */
	void closeRequested();
	/** /lock was typed (and a lock password is set): the client locks. */
	void lockRequested();
	/** A command opens a window that exists once (/about:config). */
	void frameRequested(const QString& id);
	/** /log: the log of the chat is to be opened. */
	void logRequested();
	/** /outbox, or "Message outbox..." of the menu: the window of the queued messages is to be shown. */
	void outboxRequested();
	/** "Private Send...": the window of the files exchanged with this user is to be shown. */
	void privateSendRequested(const QString& cid, const QString& hub);
	/** The object that holds the direct channels is the main window's: it is asked to open one (the arguments get what became
	of it), to close one, and to let them in again. */
	void directRequested(const QString& cid, const QString& hub, bool& started, QString& reason, QString& token);
	void directCloseRequested(const QString& cid, bool& found);
	void directAcceptRequested(const QString& cid);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private Q_SLOTS:
	void onReturn();

private:
	/** Tells the other client whether this user is typing (a direct channel only): when there is a text in the box that has
	the focus in the window that is in front; it ends after five seconds without a key. */
	void updateTyping(bool refreshTimeout = true);
	/** Tells the other client that its messages were seen, once the window is in front. */
	void sendSeenIfActive();
	/** The user commands of the hub for users, added to a menu. */
	void addCommands(QMenu* menu);
	/** Sends what was typed, or queues it in the outbox; tells what became of it. False: it stays in the box. */
	bool deliverText(const QString& text, bool thirdPerson, bool fromCommand, bool fromWeb = false);
	/** Sends Markdown as RTF0 (/rtf, /stats rtf): to a user that is here, never saved for later. False: it was not sent,
	and the window said why. */
	bool deliverRichText(const QString& text);
	/** Opens a direct channel: because the user asked for it, or by itself (`automatic`, the setting "Always attempt ..."),
	which says little and is tried again later, a few times. */
	void startDirect(bool automatic);
	void endDirect(bool silent);
	/** The attempt that is under way is over. */
	void directAttemptFailed(const QString& reason);
	/** Shows the status row as it is now: the last message or that the user is typing, and the channel. */
	void refreshStatus();
	/** Says at the message box why what was typed was not sent. */
	void refuse(const QString& title, const QString& text);
	bool requireDirect = false;
	bool localTyping = false;
	bool remoteTyping = false;
	bool seenPending = false;
	int typings = 0, seens = 0;
	QTimer* typingTimer;
	QString userCid;
	QString hubUrl;
	QString userNick;
	PeerInfo info;
	int unreadCount = 0;
	int directCount = 0;
	/** The attempt to open a direct channel: when it started (zero for none), what it is known by, and whether the program
	started it by itself. */
	qint64 directAttemptStarted = 0;
	QString directToken;
	bool directAutomatic = false;
	/** The channels the program opens by itself: allowed (until the user closes one, the other client asks for none, or too
	many failed), how many were tried in a row, and when the next one may be. */
	bool allowAutomatic = true;
	unsigned automaticAttempts = 0;
	qint64 nextAutomatic = 0;
	/** When the channel that is open was opened, and what went wrong with it when it closed. */
	qint64 directSince = 0;
	QString directReason;
	/** The user has been looked up once (what changes after that is told). */
	bool known = false;
	/** When the last message came or went (the start of the window until there is one), for /lastmessage. */
	qint64 lastMessageTime = 0;
	bool wasDirect = false;
	PageHeader* header;
	StatusRow* statusRow;
	StatusCell* sendCell;
	StatusCell* channelCell;
	ChatDrops* drops;
	QPushButton* rtfButton;
	EmojiButton* emojiBox;
	ChatView* chat;
	ChatInput* input;
	QTimer* timer;
};

} // namespace nox
