/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The line where a chat is typed. Up and Down walk through what was sent before.

#pragma once

#include <QLineEdit>
#include <QStringList>

namespace nox {

class ChatInput : public QLineEdit {
	Q_OBJECT

public:
	explicit ChatInput(QWidget* parent = nullptr);

	/** What was typed, for sending: the line is emptied and remembered. Empty when there was nothing but blanks. */
	QString take();

Q_SIGNALS:
	/** Tab was pressed with something typed (Shift+Tab: `backwards`); the window completes a nick. */
	void completionRequested(bool backwards);

protected:
	bool event(QEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;

private:
	QStringList history;
	int position = -1;
};

} // namespace nox
