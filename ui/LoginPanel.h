/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a hub window shows over its chat when the hub asks for a password: the nick to use there and the password. It is part
// of the window, not a dialog, so a hub that connects by itself does not stop what the user is doing in another one.

#pragma once

#include <QFrame>

class QLabel;
class QLineEdit;
class QPushButton;

namespace nox {

class LoginPanel : public QFrame {
	Q_OBJECT

public:
	explicit LoginPanel(QWidget* parent = nullptr);

	/** Shows the panel with this nick and no password. It takes the focus only when `focus` says so (the window is in front). */
	void ask(const QString& nick, bool focus);
	/** Forgets the password and hides the panel. */
	void done();

	QLineEdit* nickBox() const { return nick; }
	QLineEdit* passwordBox() const { return password; }
	QPushButton* sendButton() const { return send; }
	/** What is missing, as the panel says it. */
	QString problemText() const;

Q_SIGNALS:
	/** Both are filled in and were sent. */
	void answered(const QString& nick, const QString& password);

protected:
	void keyPressEvent(QKeyEvent* event) override;

private:
	void answer();

	QLineEdit* nick;
	QLineEdit* password;
	QPushButton* send;
	QLabel* problem;
};

} // namespace nox
