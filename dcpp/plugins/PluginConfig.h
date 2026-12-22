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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_CONFIG_H
#define DCPLUSPLUS_DCPP_PLUGIN_CONFIG_H

#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <dcpp/plugins/PluginTypes.h>

namespace dcpp {

using std::map;
using std::string;
using std::vector;

/** The settings of one plugin: a few typed values with validated keys, kept in one file of their own. Keys
are stored as attribute values, never as tag names, so no key can make the file unreadable. A file that
cannot be read is moved aside, not overwritten. A setting the manifest declares has a type, a default and a
range, which the store enforces. */
class PluginConfigStore {
public:
	static constexpr size_t MaxKeys = 256;
	static constexpr size_t MaxValueBytes = 64 * 1024;
	static constexpr size_t MaxTotalBytes = 1024 * 1024;

	PluginConfigStore(string file, vector<PluginSettingDecl> schema);

	void setSchema(vector<PluginSettingDecl> schema);
	/** Read the file. Never throws: a damaged file is moved aside and the store starts empty. */
	void load();
	/** What went wrong with the file the last time it was read, if anything. */
	string problem() const;

	dcapi2_status getString(const string& key, string& out) const;
	dcapi2_status getInt(const string& key, int64_t& out) const;
	dcapi2_status getBool(const string& key, int32_t& out) const;
	dcapi2_status setString(const string& key, const string& value);
	dcapi2_status setInt(const string& key, int64_t value);
	dcapi2_status setBool(const string& key, bool value);
	dcapi2_status remove(const string& key);

	/** For the settings page: the value as text (the stored value, else the default, else empty). */
	string textOf(const string& key) const;
	bool has(const string& key) const;
	/** For the settings page: set a declared setting from the text a person typed. Converts by the declared type. */
	dcapi2_status setFromText(const string& key, const string& text);

	bool dirty() const;
	/** Write the file if something changed. Returns false if writing failed. */
	bool flush() noexcept;
	size_t size() const;

private:
	enum class Kind : char { String = 's', Int = 'i', Bool = 'b' };
	struct Entry {
		Kind kind = Kind::String;
		string text;
		int64_t number = 0;
	};
	const PluginSettingDecl* declaration(const string& key) const;
	static Kind kindOf(const PluginSettingDecl& decl);
	dcapi2_status checkDeclared(const PluginSettingDecl* decl, Kind kind) const;
	dcapi2_status store(const string& key, Entry entry);
	bool defaultEntry(const PluginSettingDecl& decl, Entry& out) const;
	bool find(const string& key, Entry& out) const;
	string serialize() const;

	string file;
	mutable std::mutex mutex;
	vector<PluginSettingDecl> schema;
	map<string, Entry> values;
	size_t totalBytes = 0;
	bool isDirty = false;
	string lastProblem;
};

} // namespace dcpp

#endif
