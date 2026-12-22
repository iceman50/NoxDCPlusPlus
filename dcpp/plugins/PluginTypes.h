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

/** Small value types and rules of the plugin API that several parts share. */

#ifndef DCPLUSPLUS_DCPP_PLUGIN_TYPES_H
#define DCPLUSPLUS_DCPP_PLUGIN_TYPES_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#ifndef DCAPI2_HOST
# define DCAPI2_HOST 1   // the host calls the three functions of a plugin through pointers; it declares none of them
#endif
#include <dcpp/plugins/dcapi2.h>

namespace dcpp {

using std::string;
using std::vector;

/** A capability as the manifest names it. */
struct PluginCapabilityInfo {
	const char* name;
	uint64_t bit;
	const char* description;   // shown to the user when the plugin is installed
};

const PluginCapabilityInfo* pluginCapabilities(size_t& count) noexcept;
/** The bit of a manifest name; 0 if the name is not a capability. */
uint64_t pluginCapabilityBit(const string& name) noexcept;
/** The names of the capabilities in a mask, in table order. */
vector<string> pluginCapabilityNames(uint64_t mask);
/** Every capability the API defines. */
uint64_t pluginAllCapabilities() noexcept;

/** A setting a plugin declares in its manifest. The host shows these on the plugin's settings page. */
struct PluginSettingDecl {
	string key;
	string type;               // bool, int, string, choice, path or password
	string label;
	string help;
	string defaultValue;       // text; empty when the setting has no default
	bool hasDefault = false;
	bool hasRange = false;
	int64_t min = 0, max = 0;
	vector<std::pair<string, string>> choices;   // choice: value and label
};

/** Setting keys are 1 to 64 characters of a-z, 0-9, underscore, dot and hyphen. */
bool validPluginSettingKey(const string& key) noexcept;
/** A plugin UUID is written "{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}" in hexadecimal. */
bool validPluginUuid(const string& uuid) noexcept;
/** The UUID in its one canonical spelling (lower case); empty if it is not valid. */
string canonicalPluginUuid(const string& uuid);
/** Versions are one to four numbers separated by dots ("1.2.3"). */
bool validPluginVersion(const string& version) noexcept;
/** -1, 0 or 1 comparing two valid versions numerically (missing components count as zero). */
int comparePluginVersions(const string& a, const string& b) noexcept;
/** Text a setting or a log line may hold: valid UTF-8 without control characters (tab and line breaks allowed). */
bool validPluginText(const char* data, size_t length) noexcept;
/** Text that says what a plugin is (its name, author, description, the labels of its settings): valid like validPluginText, and
without the characters that change how other text is drawn or where a line ends (C1 controls, direction formatting such as U+202E,
line and paragraph separators). Text of one line has no tab, carriage return or line feed either. */
bool validPluginLabel(const char* data, size_t length, bool multiline = false) noexcept;
/** The address of a plugin's web page as the interfaces show it and follow it: http or https, a plain host name or address with an
optional port, and only the characters of a URL that cannot carry markup (no quotes, brackets, spaces or non-ASCII characters, and
no user name before the host, which is how an address is made to look like another one). At most 500 characters. */
bool validPluginWebsite(const string& url) noexcept;

/** Rename a file over another one that may exist, in one step. Throws Exception. */
void pluginReplaceFile(const string& from, const string& to);
/** Write a file so that a reader sees the old or the new content, never a mix: write beside it, then
replace. Throws Exception. */
void pluginWriteFileAtomically(const string& path, const string& content);
/** Rename a file that cannot be read out of the way ("name.bad-YYYYmmdd-HHMMSS"). Returns the new name, or
an empty string if there was nothing to move or it failed. */
string pluginMoveAside(const string& path) noexcept;

/** What a plugin ends up in. */
enum class PluginState : int {
	Stopped = 0,      // not running (disabled, or not started yet)
	Starting,
	Running,
	Stopping,
	Failed,           // could not be started; see the error
	Quarantined       // it crashed the client while starting or running; the user has to enable it again
};

} // namespace dcpp

#endif
