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

#ifndef DCPLUSPLUS_DCPP_PROFILE_IMPORT_H
#define DCPLUSPLUS_DCPP_PROFILE_IMPORT_H

#include <string>

#include <dcpp/core/header/typedefs.h>

namespace dcpp {

using std::string;

/** Copies the settings and data of a DC++ profile into the profile of this program.

The copy is the only thing that is done: nothing in the DC++ folders is changed or removed, and files that already
exist in the profile of this program are left alone unless asked otherwise. A DC++ profile in the folder of this
program (which was unpacked over a portable DC++) only gets the settings file under this program's name; from then on
the two share the other files. The settings file is copied as it is
(DCPlusPlus.xml becomes NoxDCPlusPlus.xml, with the root tag of DC++ still in it): SettingsManager notices the root
tag when it loads the file, brings the settings up to date, and writes them with its own root tag the next time it
saves. The CID in them is kept, which means that this program and DC++ must not be on the same hub at the same time. */
class ProfileImport {
public:
	/** A DC++ profile. DC++ keeps its settings in one folder and the data that can be rebuilt, such as logs, in
	another one; in the portable layout both are the same folder. Both end with a path separator. */
	struct Source {
		string config;
		string local;

		bool empty() const { return config.empty(); }
	};

	struct Options {
		/** Also copy the logs. They can be large, and the history in them is not needed to run. */
		bool logs = false;

		/** Replace the files that already exist in the profile of this program; each one replaced is kept next to it
		with .bak added to its name. Of the folders only the certificates are replaced: the others hold, for one, the themes
		and icons that came with this program. */
		bool overwrite = false;

		/** Also copy the themes, emoticon packages and icon packages. Not needed when the profile is in the folder of
		this program, where it finds them anyway. */
		bool packages = true;
	};

	struct Result {
		/** Names (relative to the profile) of what was copied; a folder counts once. */
		StringList copied;

		/** Names of what was not copied because the file exists in the profile of this program already. */
		StringList kept;

		/** Names of what could not be copied, each followed by the reason. */
		StringList failed;

		/** Names of what was not copied because DC++ has it open (the hash database), in which case DC++ has to be
		closed first. */
		StringList busy;

		/** The settings file is in the profile of this program, either copied now or already there. */
		bool settings = false;

		bool ok() const { return failed.empty(); }
	};

	/** Whether the two paths name one folder. */
	static bool sameFolder(const string& a, const string& b);

	/** Whether the folder holds the settings of DC++. */
	static bool isProfile(const string& folder);

	/** The profile a folder is part of: when the folder is the settings folder that DC++ makes in the profile of
	the user (and the folder for its other data exists too) the other data are in that second folder, in every other
	case (a portable DC++, or a copy of a folder) everything is in the folder itself. An empty Source is returned
	when the folder isn't a profile of DC++. */
	static Source describe(const string& folder);

	/** The profile DC++ makes in the profile of the user, or an empty Source when there is none. */
	static Source findDefault();

	/** Copy the profile into the given folders of this program (which are created when needed). */
	static Result import(const Source& source, const string& config, const string& local, const Options& options);
	static Result import(const Source& source, const string& config, const string& local);

	/** Whether DC++ holds the hash database of the profile open, which it does for as long as it runs. */
	static bool isRunning(const Source& source);

	/** Whether the profile of this program has settings of its own yet. */
	static bool hasSettings(const string& config);
};

} // namespace dcpp

#endif // !defined(DCPLUSPLUS_DCPP_PROFILE_IMPORT_H)
