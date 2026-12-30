/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// The internal settings list (/about:config, win32/frames/settings/ACFrame): every setting of the core with its type, its
// value and whether the user set it, to look at, change, put back to the default and export. A warning comes first, once.

#pragma once

#include "Frame.h"

#include <QString>

#include <functional>

class QLabel;
class QMenu;
class QPushButton;
class QTreeView;

namespace nox {

class ListFilter;
class AboutConfigModel;
class StatusCell;

class AboutConfigFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	explicit AboutConfigFrame(QWidget* parent = nullptr);
	~AboutConfigFrame() override;

	QTreeView* view() const { return table; }
	ListFilter* listFilter() const { return filter; }
	/** The warning that comes before the list (it is there until a click dismisses it, once for good). */
	QLabel* disclaimerLabel() const { return disclaimer; }
	QPushButton* modifyButton() const { return modifyBox; }
	QPushButton* defaultButton() const { return defaultBox; }
	QPushButton* saveButton() const { return saveBox; }
	QPushButton* exportButton() const { return exportBox; }
	QPushButton* refreshButton() const { return refreshBox; }
	/** The two texts at the bottom: what was done last, and how many settings match the filter. */
	QString statusText() const;
	QString matchText() const;
	int shown() const;
	int total() const { return loaded; }

	/** The row of a setting by its name; false when the filter hides it. */
	bool select(const QString& name);
	/** The name, the type, the value and whether it is the default, of the setting in a row, for the self-test. */
	QStringList rowOf(const QString& name) const;
	/** The setting in front, if any: a boolean is switched, anything else asks for its value. */
	void modify();
	void setDefaultValue();
	void exportSettings();
	/** The warning is dismissed (a click on it); the list is enabled. */
	void dismissDisclaimer();
	/** The menu of the right button on the chosen setting; null for none. The caller deletes it. */
	QMenu* makeMenu();

	/** What asks for a new value: true and the text when it was given. The real one is a dialog; a test puts its own. */
	static void setValuePrompt(std::function<bool (QWidget* parent, const QString& name, QString& value)> prompt);
	/** What asks for the file to export to (empty when canceled); a test puts its own. */
	static void setExportPrompt(std::function<QString (QWidget* parent)> prompt);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void fillList();
	void updateStatus(const QString& text = QString());
	void showDisclaimer();
	void contextMenu(const QPoint& position);

	AboutConfigModel* model;
	QTreeView* table;
	QLabel* disclaimer;
	ListFilter* filter;
	QWidget* filterBox;
	QWidget* optionsBox;
	QPushButton *modifyBox, *defaultBox, *saveBox, *exportBox, *refreshBox;
	QLabel* statusLabel;
	StatusCell* matchLabel;
	int loaded = 0;
	int visible = 0;
};

} // namespace nox
