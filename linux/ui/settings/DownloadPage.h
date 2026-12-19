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

class QComboBox;

namespace nox {

/** Where downloads go, the limits, the public hub lists and what a magnet link does. */
class DownloadPage : public SettingsPage {
	Q_OBJECT

public:
	explicit DownloadPage(QWidget* parent);

	void write() override;

private:
	void handleConfigHubLists();
	void handleResetHubLists();

	Items items;
	QComboBox* magnetAction;
};

}
