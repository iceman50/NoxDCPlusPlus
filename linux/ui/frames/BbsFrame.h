/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// The bulletin boards of a hub (win32/frames/bbs/BBSFrame): the boards the hub offers, the posts of the one chosen in threads, and
// the post that is chosen, with the buttons to subscribe, write, reply, fetch and withdraw. The index is what the hub sent and the
// program kept (BBSManager); a post is fetched, and verified by its hash, only when asked for. A hub that is not connected shows
// what was kept.

#pragma once

#include "Frame.h"

#include <QPointer>
#include <QString>
#include <QUrl>

#include <atomic>
#include <functional>
#include <memory>

class QAction;
class QLabel;
class QLineEdit;
class QMenu;
class QToolBar;
class QTreeWidget;
class QSplitter;

namespace nox {

class StatusCell;
class StatusMessage;

class ChatView;
class HubWidget;

class BbsFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	/** `url` is the hub; `hub` is the window that is connected to it, when there is one. */
	BbsFrame(const QString& url, HubWidget* hub, QWidget* parent = nullptr);
	~BbsFrame() override;

	QString url() const { return address; }
	HubWidget* hub() const { return hubWidget; }
	/** The window of the hub that the frame follows (null when the hub is not open). */
	void setHub(HubWidget* hub);
	/** The hub connected, left, or negotiated its features: everything is read again. */
	void hubChanged();
	/** The items of the tab's menu: the hub's window and address. */
	void fillTabMenu(QMenu* menu);

	QTreeWidget* boardList() const { return boards; }
	QTreeWidget* entryList() const { return entries; }
	QLineEdit* filterBox() const { return filter; }
	ChatView* documentView() const { return document; }
	QLabel* documentTitle() const { return documentTitleLabel; }
	QLabel* documentMeta() const { return documentMetaLabel; }
	/** One of the buttons: "Refresh", "Subscribe", "Leave", "New", "Reply", "Fetch", "Withdraw", "CopyTTH". */
	QAction* action(const QString& name) const;
	/** The four cells of the status bar: the last message, the connection, the board and the number of posts. */
	QString statusText() const;
	QString connectionText() const;
	QString boardText() const;
	QString entriesText() const;
	QString currentBoardName() const { return currentBoard; }
	QString currentPost() const { return currentTth; }
	/** Whether the hub is connected and has negotiated BBS0. */
	bool isOnline() const;

	/** Reads the boards, the posts and the post that is shown again. */
	void refresh();
	/** Chooses a board or a post (by its hash); false when it is not listed. */
	bool selectBoard(const QString& name);
	bool selectEntry(const QString& tth);
	/** What the buttons do, for the self-test too. */
	void subscribe();
	void leave();
	void newThread();
	void reply();
	void fetch();
	void withdraw();
	void copyTth();
	void openHub();
	/** The menus of the right button on the chosen board and on the chosen post; null for none. The caller deletes them. */
	QMenu* boardMenu();
	QMenu* entryMenu();

	/** What asks whether to withdraw a post (the self-test puts its own). */
	static void setWithdrawPrompt(std::function<bool (QWidget* parent, const QString& text)> prompt);

Q_SIGNALS:
	/** The window of the hub is to be shown, or opened. */
	void openHubRequested(const QString& url);
	/** A link in a post was clicked. */
	void linkActivated(const QUrl& url);

private:
	class Listener;
	friend class Listener;
	enum RefreshFlag { RefreshBoards = 1, RefreshEntries = 2, RefreshDocument = 4, RefreshConnection = 8, RefreshMarkDirty = 16 };

	void queueRefresh(unsigned flags, bool markDirty = false);
	void processRefresh();
	void refreshBoards();
	void refreshEntries();
	void refreshDocument();
	void showBoardDetails();
	void updateTitle();
	void updateActions();
	void updateStatusCounts();
	void say(const QString& text);
	void boardSelected();
	void entrySelected();
	QString address;
	QPointer<HubWidget> hubWidget;
	QString currentBoard;
	QString currentTth;
	QToolBar* toolbar;
	QLineEdit* filter;
	QSplitter *paned, *contentPaned;
	QTreeWidget *boards, *entries;
	QLabel *documentTitleLabel, *documentMetaLabel;
	ChatView* document;
	StatusMessage* messageLabel;
	StatusCell *connection, *boardCell, *entriesCell;
	bool refreshing = false;
	std::atomic<unsigned> refreshFlags { 0 };
	std::unique_ptr<Listener> listener;
};

} // namespace nox
