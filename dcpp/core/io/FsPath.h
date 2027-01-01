/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// Paths between the core, which has them as UTF-8 in a std::string, and std::filesystem, which has a type of its own for UTF-8.

#ifndef DCPLUSPLUS_DCPP_FS_PATH_H
#define DCPLUSPLUS_DCPP_FS_PATH_H

#include <filesystem>
#include <string>

namespace dcpp {

/** A path of the core for std::filesystem. Throws (like the other way) when the text cannot be a path of this system. */
inline std::filesystem::path toFsPath(const std::string& utf8) {
	return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

/** A path of std::filesystem for the core. */
inline std::string fromFsPath(const std::filesystem::path& path) {
	const auto utf8 = path.u8string();
	return std::string(utf8.begin(), utf8.end());
}

} // namespace dcpp

#endif // DCPLUSPLUS_DCPP_FS_PATH_H
