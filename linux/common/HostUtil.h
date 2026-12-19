/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the Linux programs that host the core (the daemon and the Qt interface) do the same way: where the
// program is, the profile folder's name and the lock that keeps two programs from using one profile.

#pragma once

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nox {

inline std::string withSlash(std::string path) {
	if(!path.empty() && path.back() != '/') {
		path += '/';
	}
	return path;
}

/** The folder the running program is in, with a slash at the end; empty if the system doesn't say. */
inline std::string programFolder() {
	char buffer[4096];
	const auto length = ::readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
	if(length <= 0) {
		return std::string();
	}
	std::string path(buffer, static_cast<size_t>(length));
	return path.substr(0, path.rfind('/') + 1);
}

inline bool isFolder(const std::string& path) {
	struct stat info;
	return ::stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

/** One program at a time uses a profile. The daemon and the Qt interface take the same file, so that they keep
each other out as well as their own second copies. */
class ProfileLock {
public:
	ProfileLock() = default;
	ProfileLock(const ProfileLock&) = delete;
	ProfileLock& operator=(const ProfileLock&) = delete;
	~ProfileLock() {
		if(fd >= 0) {
			::close(fd);
		}
	}
	/** False when another copy has it (couldNotOpen() tells whether that is why). */
	bool take(const std::string& path, const char* program) {
		fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
		if(fd < 0) {
			std::fprintf(stderr, "%s: cannot open %s: %s\n", program, path.c_str(), std::strerror(errno));
			failed = true;
			return false;
		}
		if(::flock(fd, LOCK_EX | LOCK_NB) != 0) {
			return false;
		}
		const auto line = std::to_string(::getpid()) + "\n";
		if(::ftruncate(fd, 0) == 0 && ::write(fd, line.data(), line.size()) < 0) {
			// The pid is only for people to read.
		}
		return true;
	}
	bool couldNotOpen() const { return failed; }

private:
	int fd = -1;
	bool failed = false;
};

} // namespace nox
