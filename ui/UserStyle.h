/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// How the rules of the user matching (favorite users, operators, the user's own) show a user: their fonts, which are
// kept in the profile in the form of the older Windows program's font settings, and the two rules every profile has.

#pragma once

#include <QFont>
#include <QString>

class QTextCharFormat;

namespace nox {

/** The font a font setting of the older Windows program says ("Face,height,weight,italic,charset", then the effects such as
underline and strike-out). A face this system lacks falls back to the default one. Remembered, so that a list may ask
for it once per row. */
QFont fontOfSetting(const QString& text);

/** The size of a font in points, also when it was given in pixels (as some desktops do for the font of all programs). */
qreal pointSize(const QFont& font);

/** What a font setting asks for that a QFont does not have: subscript and superscript, and a baseline offset. (The capitals,
the spacing and the lines are in the font itself; outline and shadow have no counterpart in a Qt document, and are only kept.) */
void applyFontEffects(QTextCharFormat& format, const QString& setting);

/** The font as a setting, in the same form. */
QString settingOfFont(const QFont& font);

/** Makes the rules for the favorite users and the operators when the profile has not got them, as the older Windows program
does at start (the favorites in bold and redder than the text, the operators bluer). Needs the core to be loaded and
the application to exist (for the colors and the font). */
void ensureUserMatching();

} // namespace nox
