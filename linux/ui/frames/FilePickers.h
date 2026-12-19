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

// The folders a download can go to, as the Windows FilePickers keeps them: the last ten chosen, and the one that
// is offered first.

#pragma once

#include "Core.h"

#include <QString>
#include <QStringList>

namespace nox {

namespace filepickers {

/** The last folders chosen (the most recent last), at most ten. */
const QStringList& lastDirs();
/** Remembers a folder that was chosen to save in. */
void addLastDir(const QString& folder);
/** The folder to offer: the last one chosen when it is still there, else the download folder; with the separator at
the end. */
QString downloadToFolder();
/** The download folder, with the separator at the end. */
QString downloadFolder();

} // namespace filepickers

} // namespace nox
