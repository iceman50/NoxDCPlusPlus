/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The character encodings an NMDC hub can be set to, named as the older Windows program names its code pages (the profile
// holds the name: "1251 (ANSI - Cyrillic)"); the core turns them into what iconv knows.

#pragma once

#include <QString>

class QComboBox;

namespace nox {

/** Fills a combo box with "Default" (the label) and the encodings, and chooses the one `current` names. */
void fillEncodings(QComboBox* box, const QString& defaultLabel, const QString& current);
/** The name the box has chosen: empty for the default. */
QString selectedEncoding(const QComboBox* box);

} // namespace nox
