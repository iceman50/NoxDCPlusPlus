/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The slash commands of the chats, those the hub windows and the private chats share (win32/ChatCommands.cpp): /me,
// /refresh, /slots, /search, /away and the rest. What a command does to the window it was typed in (/clear, /close,
// /log) is done by the window; this does what only needs the core.

#pragma once

#include <QString>

namespace nox {

struct CommandResult {
	/** The line was a command this knows. */
	bool handled = false;
	/** What to say in the chat (the command's result: a report, /me's text, the advertisement), empty for nothing. */
	QString message;
	/** What to tell the user (not sent): a status line. */
	QString status;
	/** The message is a /me. */
	bool thirdPerson = false;
	/** The message is Markdown, to be sent as RTF0 (/stats rtf): the window checks that the hub or the user takes it. */
	bool richText = false;
	/** /search was typed with this text; the main window opens the search. */
	QString search;
	/** /lock was typed and a lock password is set: the main window locks the client. */
	bool lock = false;
	/** /about:config was typed: the main window shows the window that exists once with this id ("AboutConfig"). */
	QString frame;
};

namespace ChatCommands {

/** `line` starts with a slash. `hubUrl` is the hub the chat is in (for /search). */
CommandResult check(const QString& line, const QString& hubUrl);

/** What /help says: every command with its description, or only the commands. */
QString descriptiveCommands();
QString briefCommands();
/** The end of what /help says: a section with the commands of the plugins that run, each with its plugin and its help text, or
 * only the commands. Empty when there are none. */
QString pluginCommands(bool brief);

/** Splits a line "/cmd params" into "cmd" and "params". */
void split(const QString& line, QString& command, QString& parameter);

} // namespace ChatCommands

} // namespace nox
