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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_PACKAGE_H
#define DCPLUSPLUS_DCPP_PLUGIN_PACKAGE_H

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <dcpp/plugins/PluginTypes.h>

namespace dcpp {

using std::string;
using std::vector;

/** What a .dcext2 package says about itself and what the user is asked to approve. Reading a package runs
no code: it only parses the manifest and hashes the binary. */
struct PluginPackageInfo {
	string path;                  // the package file
	string manifest;              // the text of its info.xml
	string uuid, name, version, description, author, website;
	string ui;                    // none, optional or required
	uint64_t requested = 0;       // DCAPI2_CAP_* the manifest asks for
	vector<string> httpHosts;
	vector<string> dependencies;
	vector<PluginSettingDecl> settings;
	string binary;                // the plugin binary for this platform, as named in the package
	string sha256;                // of that binary (lower case hexadecimal)
	uint64_t binarySize = 0;
	vector<string> files;         // the other files that are installed with it
	// Filled in by the manager when it knows what is installed.
	bool updating = false;
	string installedVersion;

	struct Contents;              // the bytes read from the package: what the user approves is what gets installed
	std::shared_ptr<const Contents> contents;
};

/** The manifest and the package container of the .dcext2 format. */
class PluginPackage {
public:
	/** The platform this program runs on, as the manifest names it: pe-x64, pe-arm64, elf-x64 or elf-arm64. */
	static const char* hostPlatform() noexcept;

	/** Read and validate a package. Throws Exception with a reason fit to show to the user. */
	static PluginPackageInfo read(const string& path);
	/** Parse a manifest (info.xml) only. The binary and files are not looked at. Throws Exception. */
	static PluginPackageInfo parseManifest(const string& xml, const string& displayName);

	/** Write the package's files into an empty folder (every path is checked first). Throws Exception. */
	static void writeFiles(const PluginPackageInfo& info, const string& folder);

	static string sha256Hex(const void* data, size_t size);
	static string sha256FileHex(const string& path);
};

} // namespace dcpp

#endif
