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

class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace nox {

class ConnectivityBridge;

/** Automatic connectivity setup: on or off, the log of the detection, and a way to the manual settings. */
class ConnectivityPage : public SettingsPage {
	Q_OBJECT

public:
	explicit ConnectivityPage(QWidget* parent);

private Q_SLOTS:
	void handleEdit();
	void updateAuto();
	void updateFirewall();

private:
	void addLogLine(const QString& text);

	Items items;
	ConnectivityBridge* bridge;
	QCheckBox* autoDetect;
	QPushButton* detectNow;
	QPlainTextEdit* log;
	QPushButton* edit;
	/** What Windows Firewall does (there is none to tell of elsewhere). */
	QLabel* firewall;
	QPushButton* allowFirewall;
};

}
