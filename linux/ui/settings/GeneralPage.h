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
class QLineEdit;

namespace nox {

/** Personal information: nick, description, e-mail, line speed, and the away mode. */
class GeneralPage : public SettingsPage {
	Q_OBJECT

public:
	explicit GeneralPage(QWidget* parent);

	void write() override;

private:
	Items items;
	QComboBox* connections;
};

}
