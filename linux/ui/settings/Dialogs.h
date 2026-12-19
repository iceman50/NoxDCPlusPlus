/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The small dialogs the settings pages use, made like those of the Windows program: ParamDialog (win32/dialog/
// ParamDlg) asks for one or more values; StringListDialog (win32/dialog/StringListDlg) edits a list of lines.

#pragma once

#include <QDialog>
#include <QStringList>

#include <functional>
#include <vector>

class QKeyEvent;
class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QVBoxLayout;

namespace nox {

/** Asks for values, each in a group box of its own, with OK and Cancel beside them. */
class ParamDialog : public QDialog {
	Q_OBJECT

public:
	ParamDialog(QWidget* parent, const QString& title);
	/** A dialog with one text box, as ParamDlg(parent, title, name, value) is. */
	ParamDialog(QWidget* parent, const QString& title, const QString& name, const QString& value, bool password = false);

	void addTextBox(const QString& name, const QString& value, bool password = false);
	void addIntTextBox(const QString& name, const QString& value, int minimum, int maximum);
	void addComboBox(const QString& name, const QStringList& choices, int selected, bool editable = false);

	/** What the fields held when OK was clicked. */
	const QStringList& values() const { return result; }
	QString value() const { return result.isEmpty() ? QString() : result.front(); }

	void done(int code) override;

private:
	QVBoxLayout* left;
	std::vector<std::function<QString ()>> getters;
	QStringList result;
};

/** A list of lines to add to, edit, move and remove from. */
class StringListDialog : public QDialog {
	Q_OBJECT

public:
	enum HelpField {
		HelpDialog, HelpEditBox, HelpList, HelpAdd, HelpMoveUp, HelpMoveDown, HelpEdit, HelpRemove
	};

	StringListDialog(QWidget* parent, const QStringList& initial, bool unique = true);

	QStringList values() const { return result; }

	int exec() override;
	void done(int code) override;

protected:
	void keyPressEvent(QKeyEvent* event) override;

	virtual QString title() const;
	virtual QString editTitle() const;
	virtual QString editDescription() const;
	virtual const char* helpId(HelpField field) const;
	/** The text of the "Add" box was added: a line, or more of them. */
	virtual void add(const QString& text);
	virtual void edit(int row, const QString& text);

	void insert(const QString& line, int index = -1);
	void modify(int row, const QString& text);

	void build();

private:
	bool checkUnique(const QString& text);
	void moveUp();
	void moveDown();
	void editSelected();
	void removeSelected();
	void updateButtons();
	void addClicked();

	QLineEdit* editBox;
	QListWidget* list;
	QPushButton *addBtn, *up, *down, *editBtn, *remove;
	bool unique;
	bool built = false;
	QStringList pending;
	QStringList result;
};


/** The list of the Windows dialog ItemsEditDlg: lines of a semicolon-separated setting; a line with semicolons is
 * more lines. */
class ItemsEditDialog : public StringListDialog {
	Q_OBJECT

public:
	ItemsEditDialog(QWidget* parent, const QString& name, const QStringList& lines, bool unique = true);

	void setTitle(const QString& text) { titleText = text; }
	void setEditTitle(const QString& text) { editTitleText = text; }
	void setDescription(const QString& text) { descriptionText = text; }

protected:
	QString title() const override { return titleText; }
	QString editTitle() const override { return editTitleText; }
	QString editDescription() const override { return descriptionText; }
	void add(const QString& text) override;
	void edit(int row, const QString& text) override;

private:
	QString name, titleText, editTitleText, descriptionText;
};

}
