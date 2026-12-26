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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_LOGS_H
#define DCPLUSPLUS_DCPP_PLUGIN_LOGS_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dcpp {

using std::string;
using std::vector;

/** The logs that plugins have open, as an interface keeps them: what a log says does not depend on its tab, so the
user can close the tab and open it again while the plugin goes on writing. Not locked: the interface thread only. */
class PluginLogs {
public:
	struct Log {
		string owner;               // the plugin's UUID
		string ownerName;
		string title;
		std::deque<string> lines;   // as they are shown: with the time, and "Warning: " or "Error: "
		size_t bytes = 0;           // of all the lines
	};

	/** What is kept of each log; the oldest lines go first, and the newest one always stays. 0 is no limit. */
	PluginLogs(size_t maxLines, size_t maxBytes) : maxLines(maxLines), maxBytes(maxBytes) { }

	/** False if there is such a log. */
	bool open(uint64_t id, const string& owner, const string& ownerName, const string& title);
	/** Add a line (severity is DCAPI2_SEV_*). The line as it is shown (until the next call), or null if there is no such log. */
	const string* append(uint64_t id, int severity, const string& text);
	/** The plugin closed the log. False if there is no such log. */
	bool close(uint64_t id);
	void clear() { logs.clear(); }

	const Log* find(uint64_t id) const;
	/** The logs of a plugin (by UUID), in the order it opened them: ID and title. */
	vector<std::pair<uint64_t, string>> of(const string& owner) const;

private:
	std::map<uint64_t, Log> logs;   // the IDs grow
	const size_t maxLines, maxBytes;
};

} // namespace dcpp

#endif
