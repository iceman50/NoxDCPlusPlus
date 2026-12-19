/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The User commands page.

#pragma once

#include "SettingsPage.h"

namespace dcpp {
class UserCommand;
}

namespace nox {

class UCPage : public SettingsPage {
	Q_OBJECT

public:
	explicit UCPage(QWidget* parent);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void handleAddClicked();
	void handleChangeClicked();
	void handleMoveClicked(int delta);
	void handleRemoveClicked();

	void addEntry(const dcpp::UserCommand& uc, int index = -1);
	/** The row that is selected when there is just one. */
	int single() const;
	/** The id of the user command of a row. */
	static int idOf(QTreeWidgetItem* row);

	Table* commands;
};

}
