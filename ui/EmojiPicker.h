/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The button beside a message box that offers the emoji, and the small window it opens: what was used last, the groups of Unicode, and a
// search by name. Only the emoji that the font of this computer can draw are there.

#pragma once

#include <functional>

#include <QFrame>
#include <QPushButton>
#include <QString>
#include <QStringList>

class QButtonGroup;
class QLabel;
class QLineEdit;
class QListView;
class QToolButton;

namespace nox {

class ChatInput;
class EmojiModel;

/** Typing searches, the arrows walk through the emoji, and Enter or a click takes one. With Shift the window stays open for more. */
class EmojiPicker : public QFrame {
	Q_OBJECT

public:
	explicit EmojiPicker(QWidget* button);

	/** Opens above the button (below it, where there is no room), with what was used last or else the first group. `note` is shown
	 * above the emoji, when there is something to say. */
	void open(const QString& note);

	/** What was used last, the newest first. */
	static QStringList recent();

	// For the self-test.
	QLineEdit* searchBox() const { return search; }
	QListView* list() const { return view; }
	QLabel* noteLabel() const { return notes; }
	QLabel* nameLabel() const { return names; }
	QList<QToolButton*> groupButtons() const;

Q_SIGNALS:
	/** The user took one. The window is closed by then, unless it stays open. */
	void chosen(const QString& emoji);
	/** The window was closed, whatever for. */
	void closed();

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void hideEvent(QHideEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;

private:
	void showGroup(int group);
	void showFound();
	void take(const QModelIndex& index, bool stay);
	/** The name of the emoji that Enter would take, or of the one under the mouse. */
	void showName(const QModelIndex& index);

	QWidget* button;
	EmojiModel* model;
	QLineEdit* search;
	QButtonGroup* groups;
	QLabel* notes;
	QListView* view;
	QLabel* names;
};

class EmojiButton : public QPushButton {
	Q_OBJECT

public:
	/** The emoji go into `input`, where its cursor is. */
	EmojiButton(ChatInput* input, QWidget* parent);

	/** Asked each time the window opens: what is to be said about emoji in this chat, empty for nothing. */
	void setNote(std::function<QString ()> ask) { note = std::move(ask); }

	/** Opens the window, or closes it. */
	void toggle();

	/** Null before it was opened for the first time. */
	EmojiPicker* picker() const { return window; }

protected:
	void hideEvent(QHideEvent* event) override;

private:
	ChatInput* input;
	EmojiPicker* window = nullptr;
	std::function<QString ()> note;
};

} // namespace nox
