/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the interface needs of Windows around the core: where the program is, how two programs find out that they have the same
// profile, and the lock that keeps the second one from using it. (For Linux: ../../common/HostUtil.h.)

#pragma once

#include <string>
#include <vector>

#include <dcpp/core/header/w.h>

namespace nox {

/** A folder as the core has them: with backslashes, and one at the end. */
std::string withSlash(std::string path);

/** The folder the running program is in, with a backslash at the end. */
std::string programFolder();

bool isFolder(const std::string& path);

/** What stands for a profile folder between two programs of this name, this one and the one of win32/: the name of a mutex, which the
program that uses the folder holds, and the number that a window of that program answers to. */
struct ProfileId {
	std::wstring mutex;
	DWORD number = 0;
};

/** The one of a folder. There can be more than one when the folder can be written in more than one way: as it is given (which is
what the program of win32/ goes by), and as it is on the disk. */
std::vector<ProfileId> profileIds(const std::string& folder);

/** One program at a time uses a profile. The mutex keeps out the programs of this session, the one of win32/ as well; the locked
file those of other sessions, and of other computers when the profile is on a network drive. */
class ProfileLock {
public:
	ProfileLock() = default;
	ProfileLock(const ProfileLock&) = delete;
	ProfileLock& operator=(const ProfileLock&) = delete;
	~ProfileLock() { release(); }

	/** `path` is the file to lock, in the folder of the profile. False when another copy has it (couldNotOpen() tells whether that
	is why). */
	bool take(const std::string& path, const char* program);
	bool couldNotOpen() const { return !why.empty(); }
	/** Why the file could not be opened, in the words of Windows. */
	const std::string& reason() const { return why; }

private:
	void release();

	std::vector<HANDLE> mutexes;
	HANDLE file = INVALID_HANDLE_VALUE;
	std::string why;
};

} // namespace nox
