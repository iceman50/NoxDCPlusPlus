/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../Core.h"

#include "HostUtil.h"

#include <algorithm>
#include <cstring>

#include <dcpp/core/io/File.h>
#include <dcpp/hash/value/MerkleTree.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

namespace {

/** The name that both programs give their mutex (win32/main.cpp), which the hash of the profile folder follows. */
const char* const MutexName = "{NOXDCPLUSPLUS-F818801A-178D-46EC-9BFD-4078CFF4AA41}";

/** The whole path of a folder that may be given as a relative one. */
std::string fullPath(const std::string& folder) {
	const auto wide = dcpp::Text::toT(folder);
	std::wstring path(32768, L'\0');
	const auto length = ::GetFullPathNameW(wide.c_str(), static_cast<DWORD>(path.size()), &path[0], nullptr);
	if(!length || length >= path.size()) {
		return folder;
	}
	path.resize(length);
	return dcpp::Text::fromT(path);
}

/** The folder as it is on the disk: the letters as it was made with, and where a link leads. Empty when there is none yet. */
std::string finalPath(const std::string& folder) {
	const HANDLE handle = ::CreateFileW(dcpp::File::toNativePath(folder).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if(handle == INVALID_HANDLE_VALUE) {
		return std::string();
	}
	std::wstring path(32768, L'\0');
	const auto length = ::GetFinalPathNameByHandleW(handle, &path[0], static_cast<DWORD>(path.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
	::CloseHandle(handle);
	if(!length || length >= path.size()) {
		return std::string();
	}
	path.resize(length);
	if(path.compare(0, 8, L"\\\\?\\UNC\\") == 0) {
		path.replace(0, 8, L"\\\\");
	} else if(path.compare(0, 4, L"\\\\?\\") == 0) {
		path.erase(0, 4);
	}
	return dcpp::Text::fromT(path);
}

} // unnamed namespace

std::string withSlash(std::string path) {
	std::replace(path.begin(), path.end(), '/', '\\');
	if(!path.empty() && path.back() != '\\') {
		path += '\\';
	}
	return path;
}

std::string programFolder() {
	std::wstring path(32768, L'\0');
	const auto length = ::GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
	if(!length || length >= path.size()) {
		return std::string();
	}
	path.resize(length);
	return dcpp::Text::fromT(path.substr(0, path.rfind(L'\\') + 1));
}

bool isFolder(const std::string& path) {
	const auto attributes = ::GetFileAttributesW(dcpp::File::toNativePath(path).c_str());
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

std::vector<ProfileId> profileIds(const std::string& folder) {
	std::vector<ProfileId> result;
	for(const auto& path: { withSlash(folder), withSlash(fullPath(folder)), withSlash(finalPath(folder)) }) {
		if(path.empty()) {
			continue;
		}
		dcpp::TigerTree tree(dcpp::TigerTree::calcBlockSize(static_cast<int64_t>(path.size()), 1));
		tree.update(path.data(), path.size());
		tree.finalize();
		ProfileId id;
		id.mutex = dcpp::Text::toT(MutexName + tree.getRoot().toBase32());
		std::memcpy(&id.number, tree.getRoot().data, sizeof(id.number));
		if(std::none_of(result.begin(), result.end(), [&id](const ProfileId& other) { return other.mutex == id.mutex; })) {
			result.push_back(std::move(id));
		}
	}
	return result;
}

bool ProfileLock::take(const std::string& path, const char*) {
	const auto folder = path.substr(0, path.rfind('\\') + 1);
	for(const auto& id: profileIds(folder)) {
		const HANDLE mutex = ::CreateMutexW(nullptr, FALSE, id.mutex.c_str());
		// (A copy that runs as the administrator has one that this one may not even open.)
		const bool taken = ::GetLastError() == ERROR_ALREADY_EXISTS || !mutex;
		if(mutex) {
			mutexes.push_back(mutex);
		}
		if(taken) {
			release();
			return false;
		}
	}

	file = ::CreateFileW(dcpp::File::toNativePath(path).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
		OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if(file == INVALID_HANDLE_VALUE) {
		why = dcpp::Util::translateError(static_cast<int>(::GetLastError()));
		if(why.empty()) {
			why = path;
		}
		release();
		return false;
	}
	OVERLAPPED place = {};
	if(!::LockFileEx(file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &place)) {
		// A drive that knows no locks (some of the network) is used all the same: the mutex is what there is then.
		const auto error = ::GetLastError();
		if(error == ERROR_LOCK_VIOLATION || error == ERROR_IO_PENDING) {
			release();
			return false;
		}
	}
	return true;
}

void ProfileLock::release() {
	if(file != INVALID_HANDLE_VALUE) {
		::CloseHandle(file);
		file = INVALID_HANDLE_VALUE;
	}
	for(const auto mutex: mutexes) {
		::CloseHandle(mutex);
	}
	mutexes.clear();
}

} // namespace nox
