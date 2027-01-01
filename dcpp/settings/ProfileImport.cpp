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
#include <dcpp/settings/ProfileImport.h>

#include <dcpp/core/io/File.h>
#include <dcpp/core/io/FsPath.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

#ifndef _WIN32
#include <dirent.h>
#include <filesystem>
#include <sys/stat.h>
#endif

namespace dcpp {

namespace {

const string sourceSettings = "DCPlusPlus.xml";
const string ownSettings = "NoxDCPlusPlus.xml";

struct Item {
	const char* from; // name in the DC++ profile
	const char* to; // name in this profile
	bool local; // in the folder for the data that can be rebuilt (the same folder in the portable layout)
	bool directory;
	bool database; // an SQLite file; DC++ must have it closed
	bool logs; // only with the logs option
	bool package; // only with the packages option
};

// The settings come first: when anything else goes wrong, they are the part that matters.
const Item items[] = {
	{ "DCPlusPlus.xml", "NoxDCPlusPlus.xml", false, false, false, false, false },
	{ "Favorites.xml", "Favorites.xml", false, false, false, false, false },
	{ "Queue.xml", "Queue.xml", false, false, false, false, false },
	{ "ADLSearch.xml", "ADLSearch.xml", false, false, false, false, false },
	{ "StatsTemplates.txt", "StatsTemplates.txt", false, false, false, false, false },
	{ "Notepad.txt", "Notepad.txt", false, false, false, false, false },
	{ "Certificates", "Certificates", false, true, false, false, false },
	{ "Themes", "Themes", false, true, false, false, true },
	{ "Emoticons", "Emoticons", false, true, false, false, true },
	{ "IconPacks", "IconPacks", false, true, false, false, true },
	{ "HashStore.sqlite3", "HashStore.sqlite3", false, false, true, false, false },
	{ "Users.xml", "Users.xml", true, false, false, false, false },
	{ "BBS", "BBS", true, true, false, false, false },
	{ "Logs", "Logs", true, true, false, true, false },
};

// What is not copied: the file lists and hub lists of others, the share cache and the incomplete downloads (all
// rebuilt or fetched again when they are needed), the files that came with the program itself, and the plugins:
// DC++ plugins are made for an interface that this program does not have (see docs/dcapi2-migration.md), so the
// list of them and their files are of no use here.

string withSeparator(string path) {
	if(!path.empty() && path.back() != '\\' && path.back() != '/') {
		path += PATH_SEPARATOR;
	}
	return path;
}

// DC++ holds its hash database open while it runs; a copy made then could be torn between the file and its journal.
bool isInUse(const string& path) {
#ifdef _WIN32
	const auto h = ::CreateFileW(File::toNativePath(path).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if(h == INVALID_HANDLE_VALUE) {
		const auto error = ::GetLastError();
		return error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION;
	}
	::CloseHandle(h);
#else
	// Whether any process has the file open. The ones this user may look at are the ones that can matter
	// here: the program that owns the profile runs as that user.
	struct stat target;
	if(::stat(Text::fromUtf8(path).c_str(), &target) != 0) {
		return false;
	}
	DIR* processes = ::opendir("/proc");
	if(!processes) {
		return false;
	}
	bool found = false;
	while(!found) {
		const dirent* process = ::readdir(processes);
		if(!process) {
			break;
		}
		if(process->d_name[0] < '0' || process->d_name[0] > '9') {
			continue;
		}
		const string descriptors = string("/proc/") + process->d_name + "/fd";
		DIR* dir = ::opendir(descriptors.c_str());
		if(!dir) {
			continue;
		}
		while(const dirent* descriptor = ::readdir(dir)) {
			if(descriptor->d_name[0] == '.') {
				continue;
			}
			// stat() follows the link to what the descriptor is open on.
			struct stat open;
			if(::stat((descriptors + "/" + descriptor->d_name).c_str(), &open) == 0 &&
				open.st_dev == target.st_dev && open.st_ino == target.st_ino)
			{
				found = true;
				break;
			}
		}
		::closedir(dir);
	}
	::closedir(processes);
	return found;
#endif
	return false;
}

enum class Outcome { Copied, Kept, Absent, Failed };

Outcome copyFile(const string& from, const string& to, bool overwrite, string& error) {
	if(File::getSize(from) == -1) {
		return Outcome::Absent;
	}
	const bool replacing = File::getSize(to) != -1;
	if(replacing && !overwrite) {
		return Outcome::Kept;
	}
	try {
		File::ensureDirectory(to);
		if(replacing) {
			File::copyFile(to, to + ".bak");
		}
		File::copyFile(from, to);
	} catch(const FileException& e) {
		error = e.getError();
		return Outcome::Failed;
	}
	return Outcome::Copied;
}

struct Counts {
	size_t copied = 0;
	size_t kept = 0;
	StringList failed;
};

// Only adds what is missing, unless overwrite replaces what is there; see Options::overwrite.
void copyDirectory(const string& from, const string& to, bool overwrite, Counts& counts) {
	for(const auto& entry: File::findFiles(from, "*")) {
		const auto name = entry.substr(from.size());
		if(name == "." + string(1, PATH_SEPARATOR) || name == ".." + string(1, PATH_SEPARATOR)) {
			continue;
		}
		if(!name.empty() && name.back() == PATH_SEPARATOR) {
			copyDirectory(entry, to + name, overwrite, counts);
			continue;
		}
		string error;
		switch(copyFile(entry, to + name, overwrite, error)) {
		case Outcome::Copied: ++counts.copied; break;
		case Outcome::Kept: ++counts.kept; break;
		case Outcome::Failed: counts.failed.push_back(to + name + ": " + error); break;
		case Outcome::Absent: break;
		}
	}
}

} // namespace

bool ProfileImport::sameFolder(const string& a, const string& b) {
#ifdef _WIN32
	if(Util::stricmp(withSeparator(a), withSeparator(b)) == 0) {
		return true;
	}
	// One of them may go through "." or a link; the file system knows which folder each one is.
	const auto identify = [](const string& folder, BY_HANDLE_FILE_INFORMATION& info) {
		const auto h = ::CreateFileW(File::toNativePath(folder).c_str(), 0,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
		if(h == INVALID_HANDLE_VALUE) {
			return false;
		}
		const bool known = ::GetFileInformationByHandle(h, &info) != FALSE;
		::CloseHandle(h);
		return known;
	};
	BY_HANDLE_FILE_INFORMATION x, y;
	return identify(a, x) && identify(b, y) && x.dwVolumeSerialNumber == y.dwVolumeSerialNumber &&
		x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
#else
	// File names differ in case here, so "Nox" and "nox" are two folders; the file system says whether
	// two names reach the same one (a "." in the way, a link). Windows folds a ".." into the name before
	// it asks, so a folder that is not there can be passed through ("missing/../dcpp"); the same is
	// tried here. "Same" is the safe answer: such a folder is only added to, never copied over itself.
	if(withSeparator(a) == withSeparator(b)) {
		return true;
	}
	const auto x = toFsPath(a), y = toFsPath(b);
	std::error_code error;
	if(std::filesystem::equivalent(x, y, error) && !error) {
		return true;
	}
	error.clear();
	return std::filesystem::equivalent(x.lexically_normal(), y.lexically_normal(), error) && !error;
#endif
}

bool ProfileImport::isProfile(const string& folder) {
	return !folder.empty() && File::getSize(withSeparator(folder) + sourceSettings) != -1;
}

ProfileImport::Source ProfileImport::describe(const string& folder) {
	if(!isProfile(folder)) {
		return Source();
	}

	Source source { withSeparator(folder), withSeparator(folder) };

	const auto roaming = Util::getLegacyProfilePath(false);
	const auto local = Util::getLegacyProfilePath(true);
	if(!roaming.empty() && !local.empty() && sameFolder(roaming, source.config) && File::isDirectory(local)) {
		source.local = local;
	}

	return source;
}

ProfileImport::Source ProfileImport::findDefault() {
	const auto folder = Util::getLegacyProfilePath(false);
	return folder.empty() ? Source() : describe(folder);
}

bool ProfileImport::isRunning(const Source& source) {
	return !source.empty() && isInUse(withSeparator(source.config) + "HashStore.sqlite3");
}

bool ProfileImport::hasSettings(const string& config) {
	return File::getSize(withSeparator(config) + ownSettings) != -1;
}

ProfileImport::Result ProfileImport::import(const Source& source, const string& config, const string& local) {
	return import(source, config, local, Options());
}

ProfileImport::Result ProfileImport::import(const Source& source, const string& config, const string& local,
	const Options& options)
{
	Result result;

	if(source.empty() || !isProfile(source.config)) {
		result.failed.push_back(sourceSettings + ": " + "not found");
		return result;
	}

	const auto destConfig = withSeparator(config);
	const auto destLocal = withSeparator(local);
	const auto sourceConfig = withSeparator(source.config);
	const auto sourceLocal = withSeparator(source.local.empty() ? source.config : source.local);

	File::ensureDirectory(destConfig);
	File::ensureDirectory(destLocal);

	// The profile can be in the folder of this program. What has the same name in both is then there already, and
	// copying it onto itself could destroy it.
	const bool configInPlace = sameFolder(sourceConfig, destConfig);
	const bool localInPlace = sameFolder(sourceLocal, destLocal);

	for(const auto& item: items) {
		if((item.logs && !options.logs) || (item.package && !options.packages)) {
			continue;
		}
		if((item.local ? localInPlace : configInPlace) && string(item.from) == item.to) {
			continue;
		}

		const auto from = (item.local ? sourceLocal : sourceConfig) + item.from;
		const auto to = (item.local ? destLocal : destConfig) + item.to;
		const string name = item.to;

		if(item.directory) {
			if(!File::isDirectory(from)) {
				continue;
			}
			Counts counts;
			// The certificate goes with the settings; a copy of the themes or plugins here may be newer than that of DC++.
			copyDirectory(withSeparator(from), withSeparator(to), options.overwrite && name == "Certificates", counts);
			for(const auto& failure: counts.failed) {
				result.failed.push_back(failure);
			}
			if(counts.copied) {
				result.copied.push_back(name);
			} else if(counts.kept) {
				result.kept.push_back(name);
			}
			continue;
		}

		if(item.database) {
			// The write-ahead log goes along with the database; the index next to it is rebuilt when it is opened.
			if(File::getSize(from) == -1) {
				continue;
			}
			if(!options.overwrite && File::getSize(to) != -1) {
				result.kept.push_back(name);
				continue;
			}
			if(isInUse(from)) {
				result.busy.push_back(name);
				continue;
			}
			string error;
			const auto outcome = copyFile(from, to, options.overwrite, error);
			if(outcome == Outcome::Failed) {
				result.failed.push_back(name + ": " + error);
				continue;
			}
			// A journal left over from the database that was here would be replayed into the one copied over it.
			File::deleteFile(to + "-wal");
			File::deleteFile(to + "-shm");
			const auto log = copyFile(from + "-wal", to + "-wal", true, error);
			if(log == Outcome::Failed) {
				// A database without its log is not the database that DC++ had; do not leave half of one behind.
				File::deleteFile(to);
				result.failed.push_back(name + "-wal: " + error);
				continue;
			}
			result.copied.push_back(name);
			continue;
		}

		string error;
		switch(copyFile(from, to, options.overwrite, error)) {
		case Outcome::Copied: result.copied.push_back(name); break;
		case Outcome::Kept: result.kept.push_back(name); break;
		case Outcome::Failed: result.failed.push_back(name + ": " + error); break;
		case Outcome::Absent: break;
		}
	}

	result.settings = hasSettings(destConfig);
	return result;
}

} // namespace dcpp
