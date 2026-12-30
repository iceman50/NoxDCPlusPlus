/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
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

#ifndef DCPLUSPLUS_DCPP_DCPLUSPLUS_H
#define DCPLUSPLUS_DCPP_DCPLUSPLUS_H

#include <functional>
#include <string>

namespace dcpp {

using std::function;
using std::string;

/** Call this between Util::initialize() and startup(). Finds a file of the profile that is there but cannot be opened, and says why
in `reason`; empty when all is well. A program that starts all the same takes such a file for one that is missing: it goes on
without what the file has, and writes over it at the next save. A file that another program has open gets some milliseconds. */
string findUnreadable(string& reason, unsigned patience = 3000);

void startup();
// progressF reports cumulative loading progress (0..1), not a per-stage percentage.
void load(function<void (const string&)> stepF, function<void (float)> progressF);
void shutdown();

} // namespace dcpp

#endif // !defined(DC_PLUS_PLUS_H)
