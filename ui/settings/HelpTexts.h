/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The help of the settings' fields: the texts of help/*.html that have a cshelp="IDH_..." id, as the Windows
// dialog shows them. The table is made at build time by cmake/gen-help.py.

#pragma once

#include <QString>

namespace nox {

struct HelpText {
	const char* id;
	const char* html;
};

extern const HelpText helpTexts[];
extern const int helpTextCount;

/** The help of a field as rich text; empty when the id has none. */
QString helpText(const QString& id);

/** The same for a tool tip, which would otherwise guess whether the text is rich text (and show a "&gt;" in it as it is written). */
QString helpTip(const QString& id);

}
