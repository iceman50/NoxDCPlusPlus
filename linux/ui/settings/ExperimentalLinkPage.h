/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The Experimental page: the link to the window of the options NoxDC++ adds.

#pragma once

#include "SettingsPage.h"

namespace nox {

class ExperimentalLinkPage : public SettingsPage {
	Q_OBJECT

public:
	explicit ExperimentalLinkPage(QWidget* parent);
};

}
