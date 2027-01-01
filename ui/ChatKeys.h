/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The keys of a window with a chat and a message box (a hub, a private chat), as in the older Windows program: Alt+C goes to the chat
// and Alt+M to the message box, Alt+S sends what is typed, Page Up and Page Down in the message box turn the pages of the chat,
// Ctrl+F looks for a text in the chat and F3 for the one above it, and Esc ends that and goes back to the message box. Ctrl+. offers
// the emoji.

#pragma once

#include <QObject>

class QWidget;

namespace nox {

class ChatInput;
class ChatView;
class EmojiButton;

class ChatKeys : public QObject {
	Q_OBJECT

public:
	/** The keys work anywhere in `window`, whose child this becomes. */
	ChatKeys(QWidget* window, ChatView* chat, ChatInput* input, EmojiButton* emoji);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	QWidget* window;
	ChatView* chat;
	ChatInput* input;
};

} // namespace nox
