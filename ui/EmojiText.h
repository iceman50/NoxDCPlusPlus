/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the chat, the message box and the picker know of emoji: where one begins and ends in a text, and the font that has them.

#pragma once

#include <QFont>
#include <QString>

namespace nox {

/** The font of this computer that has the emoji: one with colors if there is one. Empty without any. */
const QString& emojiFamily();

/** `font` for a text that is nothing but emoji. Only the font of the emoji is used then: others have a part of them too, in black and
 * white, and an emoji of several characters comes apart when two fonts share it. */
QFont emojiFont(QFont font);

/** The end of the emoji that follow each other from `begin` on, joined or not. `begin` when there is none. */
qsizetype emojiRunEnd(const QString& text, qsizetype begin);

} // namespace nox
