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
class QComboBox;
class QGroupBox;

namespace nox {

/** Transfer rate limiting, and a second set of limits for a time of the day. */
class BandwidthLimitPage : public SettingsPage {
	Q_OBJECT

public:
	explicit BandwidthLimitPage(QWidget* parent);

	void write() override;

private:
	void fixControls();

	Items items;
	QGroupBox* secondary;
	QCheckBox* throttleTime;
	QComboBox* timeBound[2];
};

}
