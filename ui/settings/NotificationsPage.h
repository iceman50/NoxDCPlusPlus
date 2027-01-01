/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The Notifications page: which events play a sound or pop up a balloon.

#pragma once

#include "Notifications.h"
#include "SettingsPage.h"

#include <QString>

class QCheckBox;
class QGroupBox;
class QLineEdit;
class QPushButton;

namespace nox {

/** Shows a balloon: a notification of the desktop, through the tray icon, or a message box where there is none. */
void showBalloon(QWidget* parent, const QString& title, const QString& text);

class NotificationsPage : public SettingsPage {
	Q_OBJECT

public:
	explicit NotificationsPage(QWidget* parent);

	void write() override;

private:
	enum Column { ColumnText, ColumnSound, ColumnBalloon, ColumnLast };

	struct Option {
		QString sound; // empty: no sound, "beep": the beep, else a file
		int balloon; // SettingsManager::BALLOON_*
	};

	void handleSelectionChanged();
	void handleSoundClicked();
	void handleBalloonClicked();
	void handlePlayClicked();
	void handleSoundChanged();
	void handleBrowseClicked();
	void handleBalloonBgClicked();
	void handleExampleClicked();
	void updateSound(int row);
	void updateBalloon(int row);

	Table* table;
	QCheckBox* sound;
	QCheckBox* balloon;
	QGroupBox* soundGroup;
	QLineEdit* soundFile;
	QGroupBox* balloonGroup;
	QCheckBox* balloonBg;

	std::vector<Option> options;
};

}
