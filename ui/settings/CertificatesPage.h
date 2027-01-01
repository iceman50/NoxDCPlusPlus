/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The Security & certificates page.

#pragma once

#include "SettingsPage.h"

namespace nox {

class CertificatesPage : public SettingsPage {
	Q_OBJECT

public:
	explicit CertificatesPage(QWidget* parent);

	void write() override;

private:
	static const ListItem listItems[];

	void handleGenerateCertsClicked();

	Items items;
	CheckList* options;
};

}
