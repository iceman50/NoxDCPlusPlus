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

// Where the files that come with the program are: Themes/, IconPacks/ and Emoticons/. An installation puts them in
// <prefix>/share/noxdcpp; the build tree has a copy there as well, so the program runs from it as it does when installed.

#pragma once

#include <string>

namespace nox {

/** The folder with the program's data files, with a slash at the end; empty if there is none. NOX_DATA_DIR overrides it. */
std::string dataFolder();

}
