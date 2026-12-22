/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a piece of selected text offers in the menu of a window (win32/util/LinkActions): searching for it; and what a click on
// an address that is not for this program does (opens it, or asks first).

#pragma once

#include <functional>

#include <QString>

class QMenu;
class QUrl;
class QWidget;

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

/** Whether an address may be opened without asking: it begins with one of the entries of `whitelist` (between semicolons;
the setting "Whitelisted URIs to open"), without regard to case. Empty entries allow nothing. */
bool openWithoutAsking(const QString& address, const QString& whitelist);

/** Opens an address that is not one of the program's own (a web page, a mail address, the scheme of another program) with the
desktop, as the Windows program does: one the whitelist lists is opened at once; any other with a scheme is opened when the user
says so after being warned what it can do; one without a scheme is left alone. Answers whether the address was dealt with. */
bool openExternal(QWidget* parent, const QUrl& url);

/** For the self-test: what opens an address instead of the desktop, and what asks the user instead of the dialog (a null
function puts the real one back). */
void setExternalOpener(std::function<void (const QUrl&)> opener);
void setExternalPrompt(std::function<bool (QWidget*, const QString&)> prompt);

} // namespace nox
