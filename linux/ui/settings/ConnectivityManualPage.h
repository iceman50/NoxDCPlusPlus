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

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QGroupBox;
class QLineEdit;
class QRadioButton;

namespace nox {

class ConnectivityBridge;

/** The settings of IPv4 or IPv6: how others connect to us, the external address, the port mapper and the bind address. */
class ConnectivityStack {
public:
	ConnectivityStack(SettingsPage* page, QGroupBox* group, bool v6);

	void read();
	void write();
	void clear();

private:
	SettingsPage* page;
	bool v6;
	SettingsPage::Items items;
	QRadioButton *active, *upnp, *passive, *inactive;
	QComboBox *mapper, *bind;
	QButtonGroup* choice;
	int settingIncomingConnections, settingExternalIP, settingNoIPOverride, settingBindAddress, settingMapper, settingIsBroad;
};

/** Manual configuration: the ports, and for each IP version how the program is reached. */
class ConnectivityManualPage : public SettingsPage {
	Q_OBJECT

public:
	explicit ConnectivityManualPage(QWidget* parent);
	~ConnectivityManualPage() override;

	void write() override;

private:
	void read();
	void updateAuto();
	void validatePort(QLineEdit* source, QLineEdit* other, const QString& sourceName, const QString& otherName);

	Items items;
	ConnectivityBridge* bridge;
	QGroupBox* autoGroup;
	QCheckBox* autoDetect;
	QWidget* portGrid;
	QGroupBox* v4Group;
	QGroupBox* v6Group;
	QLineEdit* transferBox;
	QLineEdit* tlstransferBox;
	std::unique_ptr<ConnectivityStack> v4;
	std::unique_ptr<ConnectivityStack> v6;
};

}
