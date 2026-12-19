/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a piece of selected text offers in the menu of a window (win32/util/LinkActions): searching for it.

#pragma once

#include <functional>

#include <QString>

class QMenu;

namespace nox {

/** `search(text, type, hub)`: starts a search (type is a SearchManager::TypeModes; `hub` is empty for all hubs). */
typedef std::function<void (const QString& text, int type, const QString& hub)> SearchFunction;

/** Adds "Search Hubs for ..." (or "Search this hub for ..." when `hub` is given) and, for a hash, "Search by TTH" to the
menu, after a separator. A magnet link as the text is searched by its name (or keywords) and its hash. Nothing is added for
an empty text. */
void addSearchMenu(QMenu* menu, const QString& selected, const QString& hub, const SearchFunction& search);

/** The link (an address that the program opens: a web page, a hub, a magnet link) at a place of a line of text, without the
punctuation of the sentence after it; empty when there is none. */
QString linkAt(const QString& line, int position);

/** Whether the text is a TTH (39 characters of base 32). */
bool looksLikeTth(const QString& text);

} // namespace nox
