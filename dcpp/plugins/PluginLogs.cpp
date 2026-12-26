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

#include "stdinc.h"
#include <dcpp/plugins/PluginLogs.h>

#include <dcpp/plugins/dcapi2.h>
#include <dcpp/util/Util.h>

namespace dcpp {

bool PluginLogs::open(uint64_t id, const string& owner, const string& ownerName, const string& title) {
	Log log;
	log.owner = owner;
	log.ownerName = ownerName;
	log.title = title;
	return logs.emplace(id, std::move(log)).second;
}

const string* PluginLogs::append(uint64_t id, int severity, const string& text) {
	const auto found = logs.find(id);
	if(found == logs.end()) return nullptr;
	auto& log = found->second;

	const char* level = "";
	switch(severity) {
	case DCAPI2_SEV_WARNING: level = "Warning: "; break;
	case DCAPI2_SEV_ERROR: level = "Error: "; break;
	default: break;
	}
	log.lines.push_back("[" + Util::getShortTimeString() + "] " + level + text);
	log.bytes += log.lines.back().size();

	while(log.lines.size() > 1 && ((maxLines && log.lines.size() > maxLines) || (maxBytes && log.bytes > maxBytes))) {
		log.bytes -= log.lines.front().size();
		log.lines.pop_front();
	}
	return &log.lines.back();
}

bool PluginLogs::close(uint64_t id) {
	return logs.erase(id) > 0;
}

const PluginLogs::Log* PluginLogs::find(uint64_t id) const {
	const auto found = logs.find(id);
	return found == logs.end() ? nullptr : &found->second;
}

vector<std::pair<uint64_t, string>> PluginLogs::of(const string& owner) const {
	vector<std::pair<uint64_t, string>> list;
	for(const auto& entry: logs) {
		if(entry.second.owner == owner) list.emplace_back(entry.first, entry.second.title);
	}
	return list;
}

} // namespace dcpp
