/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// NoxDC++ and the desktop of the user: the start with the session, and the links and files the desktop opens with NoxDC++. It
// is what the older Windows program writes to the registry; here it is files of the user, where freedesktop.org has them: the
// autostart folder, mimeapps.list and, for a program that is not installed, the entry of the program in the menu.
// And what is different for the windows of a program on Wayland.

#pragma once

#include <QString>

namespace nox::desktop {

/** An argument of the "Exec" line of an entry, quoted as the specification of the entries wants it (each backslash that
quoting puts in is itself written with two). */
QString quoted(const QString& argument);
/** The first word of an "Exec" line: the program, without the quoting. */
QString programOf(const QString& exec);

/** What the desktop can open with the program: the addresses of hubs, magnet links, the packages of plugins. */
enum class Kind { Hubs, Magnets, Plugins };

/** This program, with the profile in use, starts with the session of the user. */
bool startsWithSession();
/** Switches the start with the session. Returns what went wrong, or nothing. */
QString setStartsWithSession(bool on);

/** The desktop opens this kind with this program, whoever arranged it. */
bool opens(Kind kind);
/** Makes the program the one for this kind, or gives that up. Returns what went wrong, or nothing. */
QString setOpens(Kind kind, bool on);
/** Brings the entries that an older version left up to date, which the start of the program does. Windows: the older interface
registered itself with a command line in which a link can bring options of its own; when this program has taken its place, under the
same name, they get the line that this program uses. Linux: the program was called nox-qt once; the entries of the user that name it
get the new name when it is gone from the folder of this program. Returns what the user should know, or nothing. */
QString updateEntries();

/** Whether the windows are on Wayland, where the desktop does not say that it minimized a window or brought one back, and lets a
window take the front only when it was given a token for that. */
bool onWayland();
/** For the self-test: pretends that they are (1) or are not (0), or goes back to what is so (-1). */
void pretendWayland(int state);
/** The token that the desktop gave with a click (on a notification, or on a link that another copy was started for): the window
that asks for the front next gets it. Does nothing but on Wayland. */
void setActivationToken(const QString& token);
bool hasActivationToken();
void forgetActivationToken();
/** What to know, on Wayland, of the options for a window that is minimized; nothing elsewhere. */
QString minimizeNote();

} // namespace nox::desktop
