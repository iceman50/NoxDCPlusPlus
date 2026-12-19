/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "SettingsPage.h"

class QKeyEvent;
class QPushButton;
class QTreeWidgetItem;

namespace nox {

/** The favorite download directories. Changes are made at once, as in the Windows page. */
class FavoriteDirsPage : public SettingsPage {
	Q_OBJECT

public:
	explicit FavoriteDirsPage(QWidget* parent);

	// what the self-test uses
	Table* table() const { return directories; }
	void addDirectory(const QString& path, const QString& name);

private:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void handleDoubleClick();
	void handleSelectionChanged();
	void handleAddClicked();
	void handleRenameClicked();
	void handleRemoveClicked();
	void addRow(const QString& name, const QString& path);
	void askAndAdd(QString path);

	Table* directories;
	QPushButton* rename;
	QPushButton* remove;
};

}
