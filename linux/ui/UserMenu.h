/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The menu of a user (or several): what the program can do with them. The windows that show users make one with
// the users that are chosen; what only the window can do (open a private chat, write a nick in the input) it is
// called back for.

#pragma once

#include "HubTypes.h"

#include <functional>

#include <QMenu>

namespace nox {

struct UserMenuActions {
	/** Opens the private chat with the user. Left out for a window that has no such thing. */
	std::function<void (const UserRow&)> privateMessage;
	/** Writes the nicks in the input of the chat ("nick: "). Left out for a window that has none. */
	std::function<void (const QStringList&)> mention;
};

/** What is known of a user, one fact to a line: for the tool tip (long lines are cut) or, with the CID, for copying. */
QString userInfoText(const UserRow& user, bool forTip);

/** Makes the menu; the caller shows it (QMenu::exec) and deletes it. `hub` is the address of the hub the users are
seen in. */
QMenu* makeUserMenu(QWidget* parent, const QString& hub, const QVector<UserRow>& users, const UserMenuActions& actions);

} // namespace nox
