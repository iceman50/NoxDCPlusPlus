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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_CATALOG_H
#define DCPLUSPLUS_DCPP_PLUGIN_CATALOG_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <dcpp/core/update/RemoteFile.h>

namespace dcpp {

using std::string;
using std::vector;

struct PluginPackageInfo;

/**
 * A list of plugins that can be downloaded: plugins.xml, which sdk/dcapi2/tools/make-plugin-list.py makes. The list of NoxDC++ itself ends with a
 * signature (Ed25519), made with a key that is not on the server; anyone can have a list without one. What a list says is a preview: the user decides
 * on what the package itself says (PluginPackage), once it was downloaded and is the one that the list names.
 */
struct PluginCatalog {
	struct Plugin : RemoteFile {
		/** As canonicalPluginUuid() writes it. */
		string uuid;
		string name, version, author, description;
		/** http:// or https://, or empty. */
		string website;
		/** The version of the plugin API that it needs, x.y. */
		string apiVersion;
		/** DCAPI2_CAP_* */
		uint64_t capabilities = 0;
		/** The systems that it is for, as PluginPackage::hostPlatform() names them, or ones that this program does not know. */
		vector<string> platforms;
		/** This program has the plugin API that it needs. */
		bool apiOffered = false;

		bool forThisSystem() const;
		/** @throw Exception when the package that was downloaded is not the plugin that the list describes, or asks for more than it says */
		void check(const PluginPackageInfo& package) const;
	};

	string name;
	/** 2026-12-31; may be empty. */
	string date;
	/** http:// or https://, or empty. */
	string website;
	vector<Plugin> plugins;
	/** How many there are that something is wrong with: they are not in `plugins`. */
	size_t refused = 0;
	/** It has the signature of NoxDC++. */
	bool official = false;

	/** @param mustBeOfficial nothing is taken that does not have the signature of NoxDC++
	 * @param publicKey what the signature has to be good for, in base 64
	 * @throw Exception when this is no list, or not one that may be used */
	static PluginCatalog read(const string& text, bool mustBeOfficial, const string& publicKey = PUBLIC_KEY);

	/** The list of NoxDC++. */
	static const char* const ADDRESS;
	/** Its secret half is not in the sources. Programs that were made with another one don't take the lists signed with this one, so it has to stay
	 * the same. */
	static const char* const PUBLIC_KEY;
	/** More than this is no list. */
	static constexpr size_t MAX_SIZE = 2 * 1024 * 1024;
	static constexpr size_t MAX_PLUGINS = 2000;
	static constexpr int64_t MAX_PACKAGE_SIZE = 128LL * 1024 * 1024;
};

} // namespace dcpp

#endif
