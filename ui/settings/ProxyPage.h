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
class QGroupBox;
class QRadioButton;

namespace nox {

class ConnectivityBridge;

/** The proxy for outgoing connections: direct or SOCKS5. */
class ProxyPage : public SettingsPage {
	Q_OBJECT

public:
	explicit ProxyPage(QWidget* parent);

	void write() override;

private:
	void read();
	void updateAuto();
	void fixControlsOut();

	Items items;
	ConnectivityBridge* bridge;
	QGroupBox* autoGroup;
	QCheckBox* autoDetect;
	QRadioButton* directOut;
	QRadioButton* socks5;
	QGroupBox* socksSettings;
};

}
