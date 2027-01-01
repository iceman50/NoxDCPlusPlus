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
#include "TabBar.h"

class QCheckBox;
class QComboBox;
class QLabel;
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

	TabConfig choice() const;
	NoxTabBar* mainBar() const;
	void changed();

	QRadioButton* dcppDraw;
	QRadioButton* standard;
	QRadioButton* buttonStyle;
	QRadioButton* browserTheme;
	QRadioButton* closeSelected;
	QRadioButton* closeAll;
	QRadioButton* closeNone;
	QWidget* styleGroup;
	QWidget* themeGroup;
	QWidget* heightGroup;
	QSlider* tabWidth;
	QSlider* tabHeight;
	QCheckBox* heightAuto;
	QLabel* widthValue;
	QLabel* heightValue;
	QWidget* previewHost;
	NoxTabBar* preview;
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
	QComboBox* doubleClick;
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
