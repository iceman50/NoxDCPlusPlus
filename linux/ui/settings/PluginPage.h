/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The Plugins page: the plugins installed and what can be done with them.

#pragma once

#include "SettingsPage.h"

#include <QString>

class QGridLayout;
class QPushButton;
class QWidget;

namespace nox {

class PluginPage : public SettingsPage {
	Q_OBJECT

public:
	explicit PluginPage(QWidget* parent);

	/** What the page's buttons do, for the File > Plugins menu as well: they ask and tell as the page does, and return
	 * after they did (or could not). `addPlugin` asks for the file; false when nothing was installed. */
	static bool addPlugin(QWidget* parent);
	static void enablePlugin(const QString& guid, QWidget* parent);
	static void disablePlugin(const QString& guid);
	static void configurePlugin(const QString& guid, QWidget* parent);

private:
	void handleSelectionChanged();
	void handleContextMenu(const QPoint& position);
	void handleAddPlugin();
	void handleConfigurePlugin();
	void handleEnable();
	void handleDisable();
	void handleMovePlugin(int delta);
	void handleRemovePlugin();

	void refreshList();
	void addEntry(int index, const QString& guid);
	/** The GUID of the plugin that is selected. */
	QString sel() const;
	bool hasSelection() const;

	Table* plugins;
	QPushButton* add;
	QPushButton* configure;
	QPushButton* enable;
	QPushButton* disable;
	QPushButton* moveUp;
	QPushButton* moveDown;
	QPushButton* remove;
	QWidget* pluginInfo;
	QGridLayout* infoLayout;
};

}
