/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the user menus do to the core: the favorite users, the ignore list, the extra slots and the file lists. A user
// is a CID and the hub they are seen in.

#pragma once

#include "HubTypes.h"

#include <functional>

namespace nox {

namespace useractions {

UserState state(const QString& cid, const QString& hub);
/** The names the user has in the hubs, and the names of those hubs, separated by commas ("Offline" when the user is in none). */
QString nicks(const QString& cid);
QString hubNames(const QString& cid);
/** Adds the user to the favorites, or removes them. */
void setFavorite(const QString& cid, bool favorite);
/** Stops showing what the user writes (in the hub and in private), or shows it again. Only for a user that is in
the hub. */
void setIgnored(const QString& cid, const QString& hub, bool ignored);
/** Lets the user download from us whatever the number of slots is. */
void grantSlot(const QString& cid, const QString& hub);
/** Asks for the file list of the user: all of it, or (`browse`) a start from the top folder, the rest asked for as
folders are opened. The window opens when the list is there; for ourselves it opens at once. A failure goes to the log. */
void getList(const QString& cid, const QString& hub, bool browse);
/** Matches the queue with the file list of the user. */
void matchQueue(const QString& cid, const QString& hub);
/** Takes the user away as a source of everything in the queue. */
void removeFromQueue(const QString& cid);
/** What opens our own file list when it is asked for like that of another user (the main window sets it). */
void setOwnListOpener(std::function<void ()> opener);

} // namespace useractions

} // namespace nox
