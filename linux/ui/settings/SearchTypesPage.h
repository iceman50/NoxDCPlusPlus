/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The Search types page and the dialog of the extensions of a type.

#pragma once

#include "Dialogs.h"
#include "SettingsPage.h"

class QPushButton;

namespace nox {

/** The extensions of a search type. */
class SearchTypeDialog : public StringListDialog {
	Q_OBJECT

public:
	SearchTypeDialog(QWidget* parent, const QString& name, const QStringList& extensions);

protected:
	QString title() const override;
	QString editTitle() const override;
	QString editDescription() const override;
	void add(const QString& text) override;
	void edit(int row, const QString& text) override;

private:
	void showError(const QString& badExtension);

	QString name;
};

class SearchTypesPage : public SettingsPage {
	Q_OBJECT

public:
	explicit SearchTypesPage(QWidget* parent);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void handleSelectionChanged();
	void handleAddClicked();
	void handleModClicked();
	void handleDefaultsClicked();
	void handleRenameClicked();
	void handleRemoveClicked();

	QTreeWidgetItem* addRow(const QString& name, bool predefined, const QStringList& extensions);
	void findRealName(std::string& name) const;
	void fillList();
	void showError(const std::string& message);
	QTreeWidgetItem* current() const;

	Table* types;
	QPushButton* rename;
	QPushButton* remove;
	QPushButton* modify;
};

}
