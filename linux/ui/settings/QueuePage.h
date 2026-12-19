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

namespace nox {

/** The download queue: the priorities files get by size, dropping slow sources, and other options. */
class QueuePage : public SettingsPage {
	Q_OBJECT

public:
	explicit QueuePage(QWidget* parent);

	void write() override;

private:
	static const ListItem optionItems[];

	Items items;
	CheckList* otherOptions;
};

}
