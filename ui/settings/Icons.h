/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The icons of the older Windows program (res/*.ico), as far as the dialogs use them; the program carries them.

#pragma once

#include <QIcon>
#include <QString>

namespace nox {

/** An icon of res/, by its file name without ".ico" ("User", "OK"). */
QIcon resIcon(const char* name);
/** The program's own icon of that name (res/<name>.ico), never one from the icon pack in use: what the older Windows program draws
from its resources, as the icons of the system log's lines. Made once. */
QIcon programIcon(const char* name);

/** The icon of a user in a list, made as the older Windows program makes it: the user, the user who is away or the bot (the
user with the bot's mark on it), and over it the marks for a user nobody can connect to, a user with no free slot and
an operator. */
QIcon userIcon(bool bot, bool away, bool noConnect, bool noSlot, bool op);

/** The icon of the window of a hub, made as the older Windows program makes it: the hub that is not connected, or the one that is
with the mark of what the user is there (`rank`: 0 for nothing special, 1 for registered, 2 for an operator). */
QIcon hubIcon(bool connected, int rank);

/** The flag of a country (res/flags/XX.ico) by its two-letter code; an empty icon for a code without one. */
QIcon flagIcon(const QString& code);

/** The icon of a file in a list, by its name: the one the desktop has for this type of file (its icon theme) when the
setting "Use system icons" is on and it has one, else the program's. */
QIcon fileIcon(const QString& name);

/** The icon of a folder in a list, from the desktop too with that setting. One that is not complete (what it holds is not
known yet) has a mark on it. */
QIcon directoryIcon(bool complete = true);

}
