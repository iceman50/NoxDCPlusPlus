/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The pages of the Advanced part of the tree and the logs: Logs, Advanced, Experts only.

#pragma once

#include "SettingsPage.h"

#include <utility>
#include <vector>

class QLineEdit;

namespace nox {

/** What is logged and where, with the file name and the format of each log. */
class LogPage : public SettingsPage {
	Q_OBJECT

public:
	explicit LogPage(QWidget* parent);

	void write() override;

private:
	static const ListItem listItems[];

	void handleSelectionChanged();
	void getValues();

	Items items;
	QLineEdit* dir;
	CheckList* options;
	QLineEdit* logFormat;
	QLineEdit* logFile;

	// file name and format of each log, as edited
	std::vector<std::pair<QString, QString>> logOptions;
	int oldSelection;
};

/** The options that don't belong anywhere else. */
class AdvancedPage : public SettingsPage {
	Q_OBJECT

public:
	explicit AdvancedPage(QWidget* parent);

	void write() override;

private:
	static const ListItem listItems[];

	CheckList* options;
};

/** Values that are best left alone. */
class ExpertsPage : public SettingsPage {
	Q_OBJECT

public:
	explicit ExpertsPage(QWidget* parent);

	void write() override;

private:
	QGroupBox* addItem(const QString& text, int setting, const char* helpId, const QString& unit = QString());
	QGroupBox* addPrivateIdItem();
	QGroupBox* addWhitelistItem();
	void place(QGroupBox* group);

	Items items;
	int placed;
};

}
