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

// Bringing the settings of DC++ over (win32/main.cpp importProfile): offered at the first start, and on request with
// --import <folder> (File > Import DC++ settings closes the program and starts it again that way). It runs before
// anything reads or writes the profile.

#pragma once

#include <functional>

#include <QString>

namespace nox {

/** The questions and messages of the import, so that the self-test answers them. */
struct ImportPrompts {
	enum Answer { Yes, No, Cancel };
	/** A message with OK. */
	std::function<void (const QString& text, bool warning)> tell;
	/** A question with Yes and No (and Cancel). */
	std::function<Answer (const QString& text, bool withCancel, bool defaultNo)> ask;
	/** A warning with Retry and Cancel; true for Retry. */
	std::function<bool (const QString& text)> retry;

	/** Message boxes. */
	static ImportPrompts boxes();
};

struct ImportRequest {
	/** --import was given (with the folder that holds DCPlusPlus.xml). */
	bool requested = false;
	QString folder;
	/** --replace: replacing the settings that this program has was agreed to already. */
	bool replace = false;
};

/** Offers, or on request makes, the copy of a DC++ profile into the profile in `config` (and `local`). `program` is the
 * folder of this program, where a portable DC++ may have been unpacked. False: the user wants the program closed. */
bool importProfile(const ImportRequest& request, const QString& config, const QString& local, const QString& program,
	const ImportPrompts& prompts);

}
