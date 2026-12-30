/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// What a hub's window does with bulletin boards (win32/frames/hub/HubFrame: handleBBSCommand, showBBSBoards, showBBSBoard,
// showBBSDocument, updateBBSAvailability): the /bbs command, the lists and posts it shows in the chat, and the button that is there
// while the hub has boards (it negotiated BBS0, or boards of an earlier visit are kept).

#pragma once

#include <QString>

#include <memory>

namespace nox {

class HubWidget;
class WorkQueue;

class HubBbs {
public:
	explicit HubBbs(HubWidget* widget);
	~HubBbs();

	/** /bbs and what follows it. */
	void command(const QString& parameter);
	/** Looks again whether the hub has boards: the button is shown or hidden, and says what a click does. */
	void updateAvailability();
	/** The click on the button: the window of the boards, or a word in the chat when the hub has none. False when there is
	nothing to open. */
	bool canOpen();

	/** The lines /bbs prints, for the self-test too. */
	void showBoards();
	void showBoard(const QString& name);

private:
	class Listener;
	struct Data;

	void showDocument(const QString& board, const QString& tth);

	HubWidget* widget;
	std::unique_ptr<Data> data;
	/** From the threads of the core to the one of the window. */
	std::unique_ptr<WorkQueue> queue;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
