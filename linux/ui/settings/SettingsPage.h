/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The base of the pages of the settings dialog, as win32/settings/base/PropPage is for the Windows one: a page
// binds its fields to settings ("items"), reads them when it is made and writes them when the dialog is accepted.

#pragma once

#include <QGroupBox>
#include <QListWidget>
#include <QTreeWidget>
#include <QWidget>

#include <functional>
#include <vector>

class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QCheckBox;
class QGridLayout;
class QHBoxLayout;
class QVBoxLayout;
class QLabel;
class QComboBox;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QSpinBox;

namespace nox {

/** A group box that is as wide as its title; with the dialog's style sheet it would not be. */
class GroupBox : public QGroupBox {
public:
	explicit GroupBox(const QString& title, QWidget* parent = nullptr) : QGroupBox(title, parent) { }

	QSize minimumSizeHint() const override;
	QSize sizeHint() const override;
};

/** Gives a field the id of its help (the cshelp="IDH_..." of the help pages). A field without one has its parent's. */
void setHelp(QWidget* widget, const char* id);
/** The same for the button of a toolbar, which is made from an action. */
void setHelp(QAction* action, const char* id);
/** The help id of an action; empty when it has none. */
QString helpIdOf(const QAction* action);

/** The help id that applies to a field, or an empty string. In a list (or table) it is the one of the row under
 * `position` (in viewport coordinates), or of the current row if there is no position. */
QString helpIdOf(const QWidget* widget, const QPoint* position = nullptr);

/** Gives a row of a table the id of its help (in every column). */
void setRowHelp(QTreeWidgetItem* row, const char* id);

/** A text box that takes only digits (the "int text box" of the Windows pages); as wide as `digits` of them need when that is given. */
QLineEdit* makeNumberBox(QWidget* parent, int digits = 0);

/** A spin box over a range; as wide as its largest value needs. */
QSpinBox* makeSpinBox(int minimum, int maximum, QWidget* parent);

/** Keeps a box from asking for the room of its longest item, where the items are not the program's own (searches, addresses,
 * names): it asks for `letters` of them, and is wider where there is place. */
void limitWidth(QComboBox* box, int letters);

/** Check boxes, radio buttons and buttons with their help id. */
QCheckBox* makeCheck(const QString& text, const char* helpId, QWidget* parent);
QRadioButton* makeRadio(const QString& text, const char* helpId, QWidget* parent);
QPushButton* makeButton(const QString& text, const char* helpId, QWidget* parent);

/** Layouts as the Windows pages make them: a grid of the dialog has 3 pixels between its cells unless a page says otherwise. */
QVBoxLayout* vbox(QWidget* parent = nullptr);
QHBoxLayout* hbox(QWidget* parent = nullptr);
QGridLayout* gridOf(QWidget* parent = nullptr);

/** Takes the spaces out of what is typed in the box (a nick has none). */
void preventSpaces(QLineEdit* box);

/** A report-style list with columns, rows selected one or more at a time, and folders or files dropped on it (the
 * "table" of the Windows pages). */
class Table : public QTreeWidget {
	Q_OBJECT

public:
	explicit Table(const QStringList& columns, QWidget* parent = nullptr);

	QTreeWidgetItem* addRow(const QStringList& cells);
	/** The rows that are selected, from the first to the last. */
	QList<QTreeWidgetItem*> selectedRows() const;
	bool hasSelection() const { return !selectedItems().isEmpty(); }

Q_SIGNALS:
	void pathsDropped(const QStringList& paths);

protected:
	void dragEnterEvent(QDragEnterEvent* event) override;
	void dragMoveEvent(QDragMoveEvent* event) override;
	void dropEvent(QDropEvent* event) override;
};

/** A list of check boxes, one per option, each with its own help; the list of the Windows pages (a table of one
 * column with check boxes). */
class CheckList : public QListWidget {
	Q_OBJECT

public:
	explicit CheckList(QWidget* parent = nullptr);

	QListWidgetItem* add(const QString& text, bool checked, const char* helpId = nullptr);
	bool isChecked(int row) const;
};

class SettingsPage : public QWidget {
	Q_OBJECT

public:
	/** The kinds of values an item has. The *Spin variants fill the field even when the value is the default's (the
	 * field is a spin box); the others leave a field blank when the setting has not been changed. */
	enum Type {
		Str,
		Int,
		IntSpin,
		Int64,
		Int64Spin,
		Bool
	};

	/** A setting to be read into a field and written back from it: `widget` is a QLineEdit or QPlainTextEdit
	 * (Str, Int, Int64), a QSpinBox (IntSpin) or a QCheckBox (Bool); `setting` is a SettingsManager name of the
	 * kind `type` says. */
	struct Item {
		QWidget* widget;
		int setting;
		Type type;
	};
	typedef std::vector<Item> Items;

	/** An option of a check box list. The list ends with an item that has no setting (0). */
	struct ListItem {
		int setting;
		const char* description; // a text to translate, marked with QT_TR_NOOP in the page
		const char* helpId;
		std::function<bool ()> readF; // reads the option when it isn't a bool setting
		std::function<void (bool)> writeF; // the same for writing
	};

	explicit SettingsPage(QWidget* parent, const char* pageHelpId);

	/** Called when the dialog is accepted. */
	virtual void write() { }

	/** The help page of the page (IDH_..., as in help/resource.h): the dialog's Help button opens it. */
	QString pageHelp() const { return pageHelpId; }

	/** Read items from the settings into their fields; fields of settings that were not changed stay blank. */
	static void read(const Items& items);
	/** Write the fields of items to the settings. */
	static void write(const Items& items);

	/** Fill a list with the options of listItems and remember it for write(list). */
	void read(const ListItem* listItems, CheckList* list);
	void write(CheckList* list);

protected:
	QGridLayout* grid; // the page's rows; spacing 10 and the margins of the Windows pages

	void browseDirectory(QLineEdit* box, int setting);
	void browseFile(QLineEdit* box, int setting);

	QGroupBox* addGroup(const QString& title, const char* helpId);
	QLabel* makeLabel(const QString& text, const char* helpId = nullptr);

private:
	QString pageHelpId;
	std::vector<std::pair<CheckList*, const ListItem*>> lists;
};

}
