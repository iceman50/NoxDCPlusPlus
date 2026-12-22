/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The Plugins page (win32/settings/PluginPage): the plugins installed, what each is doing and what the user can do with it.
// What happens takes effect at once, as in the Windows program; the page has nothing to write.

#pragma once

#include "SettingsPage.h"

#include <QString>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTreeWidgetItem;

namespace nox {

class PluginPage : public SettingsPage {
	Q_OBJECT

public:
	explicit PluginPage(QWidget* parent);

private:
	void handleSelectionChanged();
	void handleContextMenu(const QPoint& position);
	void handleAddPlugin();
	void handlePluginSettings();
	void handleEnable();
	void handleDisable();
	void handleMovePlugin(int delta);
	void handleRemovePlugin();

	void refreshList();
	void refreshRow(QTreeWidgetItem* item);
	void addEntry(int index, const QString& uuid);
	/** The UUID of the plugin that is selected. */
	QString sel() const;
	bool hasSelection() const;

	Table* plugins;
	QPushButton* add;
	QPushButton* settings;
	QPushButton* enable;
	QPushButton* disable;
	QPushButton* moveUp;
	QPushButton* moveDown;
	QPushButton* remove;
	QLabel* website;
	QPlainTextEdit* details;
};

}
