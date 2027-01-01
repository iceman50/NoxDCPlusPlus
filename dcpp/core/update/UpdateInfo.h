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

#ifndef DCPLUSPLUS_DCPP_UPDATE_INFO_H
#define DCPLUSPLUS_DCPP_UPDATE_INFO_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dcpp {

using std::string;
using std::vector;

/**
 * What version.xml says of the newest release of NoxDC++. The file is beside the packages of a release, and scripts/make-version-file.py
 * makes it. Its last line is a signature (Ed25519) of everything before it, made with a key that is not on the server the file comes
 * from: whoever gets hold of that server can't have the program install anything. Nothing of the file is looked at before the
 * signature is found to be good, and the packages are known by the SHA-256 that is in it.
 */
struct UpdateInfo {
	struct Package {
		/** "windows" or "linux". */
		string system;
		/** "portable" or "installer"; "deb", "rpm" or "arch". */
		string kind;
		/** https:// */
		string url;
		/** In lower case. */
		string sha256;
		int64_t size = 0;

		/** The last part of the address: letters, digits, and . _ + ~ - only, not beginning with a dot. */
		string fileName() const;
	};

	/** x.y.z */
	string version;
	/** 2026-12-31; may be empty. */
	string date;
	/** Where a person reads about it, https:// */
	string page;
	/** What is new, in plain text; may be empty. */
	string notes;
	vector<Package> packages;

	/** Null when there is none of this kind. */
	const Package* find(const string& system, const string& kind) const;

	/** @param publicKey what the signature has to be good for, in base 64
	 * @throw Exception when it is not good, or when something in the file is not as it should be */
	static UpdateInfo read(const string& text, const string& publicKey = PUBLIC_KEY);

	/** Whether a version comes after another one. False when one of them is no version (x.y.z). */
	static bool newer(const string& version, const string& than);

	/** The newest release's. */
	static const char* const ADDRESS;
	/** Its secret half is not in the sources. Programs that were made with another one don't take the files signed with this one, so it
	 * has to stay the same. */
	static const char* const PUBLIC_KEY;
	/** More than this is no version.xml. */
	static constexpr size_t MAX_SIZE = 256 * 1024;
	/** Nor is a package larger than this. */
	static constexpr int64_t MAX_PACKAGE_SIZE = 1024LL * 1024 * 1024;
};

} // namespace dcpp

#endif
