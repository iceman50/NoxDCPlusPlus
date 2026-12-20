/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// What the main window shows while the client is locked (the lock panel of win32/MainWindow): one centered column with
// a title, a hint, the password box, the Unlock button and a line for errors.

#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

namespace nox {

class LockPanel : public QWidget {
	Q_OBJECT

public:
	explicit LockPanel(QWidget* parent = nullptr);

	/** What was typed; the box is emptied, so that the password does not stay on the screen. */
	QString takePassword();
	void showError(const QString& text);
	/** An empty box and no error: the panel as it is when the client locks. */
	void reset();
	void focusPassword();

	QLabel* titleLabel() const { return title; }
	QLabel* hintLabel() const { return hint; }
	QLineEdit* passwordBox() const { return password; }
	QPushButton* unlockButton() const { return unlock; }
	QLabel* errorLabel() const { return error; }

Q_SIGNALS:
	/** Enter was pressed in the box, or Unlock was clicked. */
	void submitted();

private:
	QLabel* title;
	QLabel* hint;
	QLineEdit* password;
	QPushButton* unlock;
	QLabel* error;
};

} // namespace nox
