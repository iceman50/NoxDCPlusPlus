/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The pages that are lists of options and a few fields: Appearance, Tabs, Windows, History.

#pragma once

#include "SettingsPage.h"

class QComboBox;
class QLineEdit;
class QRadioButton;
class QSlider;
class QSpinBox;
class QTabBar;
class QWidget;

namespace nox {

/** Options of the look and the chat, the formats, the height of the message box, the language. */
class AppearancePage : public SettingsPage {
	Q_OBJECT

public:
	explicit AppearancePage(QWidget* parent);

	void write() override;

private:
	static const ListItem listItems[];

	Items items;
	CheckList* options;
	QComboBox* languages;
};

/** How the tabs look, and which of them are highlighted when something happens in them. */
class TabsPage : public SettingsPage {
	Q_OBJECT

public:
	explicit TabsPage(QWidget* parent);

	void write() override;

private:
	static const ListItem listItems[];

	void createPreview();
	void updateWidth();

	QRadioButton* dcppDraw;
	QRadioButton* buttonStyle;
	QRadioButton* browserTheme;
	QWidget* themeGroup;
	QSlider* tabWidth;
	QWidget* previewHost;
	QTabBar* preview;
	CheckList* options;
};

/** What opens in windows of its own, and what asks for confirmation. */
class WindowsPage : public SettingsPage {
	Q_OBJECT

public:
	explicit WindowsPage(QWidget* parent);

	void write() override;

private:
	static const ListItem optionItems[];
	static const ListItem confirmItems[];

	CheckList* options;
	CheckList* confirm;
};

/** How many lines and items are kept of what happened. */
class HistoryPage : public SettingsPage {
	Q_OBJECT

public:
	explicit HistoryPage(QWidget* parent);

	void write() override;

private:
	Items items;
	QSpinBox *hubRecents, *pmRecents, *flRecents;
	unsigned hubRecentsInit, pmRecentsInit, flRecentsInit;
};

}
