/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Text that came from outside - a hub, another user, a link, a file - where Qt guesses what it is given: a tool tip, a label or a
// message box takes a text with something like a tag in it for HTML, and opens the files on this computer that it names as images.
// (The chat does not guess: it makes its own HTML.) On Windows such an image can also be on another computer (\\server\share), which then
// gets the name and the hashed password of the user.

#pragma once

#include <QString>

namespace nox {

/** The text for a tool tip that shows it as it is, whatever is in it; a line that is too long for one is broken. Each tool tip with a text
 * from outside needs this (or toHtmlEscaped): watchTexts() does it only for the cells of the lists. */
QString plain(const QString& text);

/** From now on, in the whole program: a message box shows its text as it is, and so does a label, unless it was told that its text is HTML
 * (setTextFormat), and the tool tip of a cell of a list. That is what the list says of the cell or, when it says nothing, the text of the
 * cell, when there is no room for all of it. */
void watchTexts();

} // namespace nox
