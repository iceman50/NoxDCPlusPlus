/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The box where a chat is typed (the message box of the older Windows program): it grows with what is typed, between the least and the
// most lines the settings give it. Enter sends; Shift, Ctrl or Alt with Enter start a new line. Alt and the up or down arrow
// (Ctrl too, when the setting says so) walk through what was sent before, and so do the arrows alone while the box holds one line.

#pragma once

#include <QPlainTextEdit>
#include <QStringList>

namespace nox {

class ChatInput : public QPlainTextEdit {
	Q_OBJECT

public:
	explicit ChatInput(QWidget* parent = nullptr);

	/** What is typed (the lines are separated by "\n"). */
	QString text() const { return toPlainText(); }
	/** Replaces what is typed, with the cursor after it. Not an edit by the user: textEdited() is not sent. */
	void setText(const QString& text);
	/** Empties the box (not an edit by the user either). */
	void clear();
	/** What was typed, for sending: the box is emptied and the text remembered. Empty when there was nothing but blanks. */
	QString take();

	/** How many lines tall the box is now: what is typed (as many as there are lines of it), kept between the least and the most
	 * that the settings allow. */
	int shownLines() const;
	/** Takes the height from the settings again (they changed). */
	void refreshHeight();
	/** Every box of the program takes its height from the settings again. */
	static void refreshAll();

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

Q_SIGNALS:
	/** Enter was pressed: the window sends what is typed. */
	void returnPressed();
	/** The user changed the text (typed, pasted, deleted), as against setText() and clear(). */
	void textEdited(const QString& text);
	/** Page Up or Page Down was pressed: the chat above the box turns a page. */
	void pageRequested(bool up);
	/** Tab was pressed with something typed (Shift+Tab: `backwards`); the window completes a nick. */
	void completionRequested(bool backwards);

protected:
	bool event(QEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;

private:
	/** The height the box has for this many lines. */
	int heightFor(int lines) const;
	/** Walks one step through what was sent (up: older), as the arrow keys do. */
	void walkHistory(bool older);
	/** Goes to the first message that is remembered, or back to what was being typed (Home and End). */
	void jumpHistory(bool oldest);

	QStringList history;
	/** Where in the history the box is: -1 for what is being typed. */
	int position = -1;
	/** What was being typed when the walk through the history began. */
	QString unfinished;
	bool programmatic = false;
};

} // namespace nox
