/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The dialog that makes or changes a user command.

#pragma once

#include <QDialog>
#include <QString>

class QCheckBox;
class QLineEdit;
class QPlainTextEdit;
class QRadioButton;

namespace nox {

class CommandDialog : public QDialog {
	Q_OBJECT

public:
	CommandDialog(QWidget* parent, int type = -1, int ctx = 0, const QString& name = QString(), const QString& command = QString(),
		const QString& to = QString(), const QString& hub = QString());

	/** What the user has made, after exec() returned Accepted: a UserCommand::TYPE_*, a UserCommand::CONTEXT_* mask, ... */
	int getType() const { return type; }
	int getCtx() const { return ctx; }
	const QString& getName() const { return name; }
	const QString& getCommand() const { return command; }
	const QString& getTo() const { return to; }
	const QString& getHub() const { return hub; }

protected:
	void showEvent(QShowEvent* event) override;

private:
	// the kinds the radio buttons stand for
	enum Kind { None = -1, Separator, Raw, Chat, PM };

	void handleOKClicked();
	Kind kind() const;
	void updateControls();

	QRadioButton* separator;
	QRadioButton* raw;
	QRadioButton* chat;
	QRadioButton* pm;
	QCheckBox* hubMenu;
	QCheckBox* userMenu;
	QCheckBox* searchMenu;
	QCheckBox* fileListMenu;
	QLineEdit* nameBox;
	QPlainTextEdit* commandBox;
	QLineEdit* hubBox;
	QLineEdit* nick;
	QCheckBox* once;
	QCheckBox* openHelp;

	int type;
	int ctx;
	QString name;
	QString command;
	QString to;
	QString hub;
	bool helpShown;
};

}
