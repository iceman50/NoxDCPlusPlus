/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <QString>

namespace nox {

/**
 * The files of the program where it was unpacked into a folder by the user (a portable copy), for an update that puts new ones in their place.
 * The running program can't be written over on Windows, but it can be moved. So the files that are replaced go into the folder previous-version
 * beside the program, where they stay until the new version has run for a while: with them the user can go back by hand when it does not start.
 */
namespace programfiles {

/** The folder of this program, with a separator at the end. */
QString folder();
/** Whether new files can be put into a folder. */
bool writable(const QString& folder);

/** An empty folder in that of the program, for the files of the new version until they are needed: to move them from there is quick, and can't
 * fail for want of space. Empty when it can't be made. */
QString prepare(const QString& folder);
/** Puts the files in `from` into `folder`. What was there under the same names goes to previous-version. What the user has besides stays, and so does
 * noxboot.xml, which says where the settings are.
 * @return what went wrong, or nothing. Then everything is as it was before. */
QString replace(const QString& from, const QString& folder);
/** Where replace() puts the files there were: the folder is there after an update, until removeLeftovers(). */
QString previous(const QString& folder);
/** Removes what replace() and prepare() left. Returns whether nothing is left of it. */
bool removeLeftovers(const QString& folder);

} // namespace programfiles
} // namespace nox
