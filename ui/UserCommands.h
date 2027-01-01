/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The commands that hubs and users define for the menus (the older Windows program's AspectUserCommand and UserCommands):
// the items they add to a menu, the box that asks for the %[line:...] values, and the sending. For .cpp files only: it
// uses core types.

#pragma once

#include <functional>

#include <QHash>
#include <QString>
#include <QStringList>

#include <dcpp/hub/user_command/UserCommand.h>

class QMenu;
class QWidget;

namespace nox {

/** What the user typed or chose for the %[line:...] places of a command (the key is "line:" and the name). */
typedef QHash<QString, QString> LineParams;

/** Asks for the values a command has places for (a text box each, or a list when the name has the form
"caption/selected/value1/value2"), with what was typed the last time as the start. False when the user canceled; true
without a question when the command has no such place. */
bool askLineParams(QWidget* parent, const dcpp::UserCommand& command, LineParams& params);

/** Adds the commands that the hubs give for a kind of window (dcpp::UserCommand::CONTEXT_*) to a menu: a separator,
then each command as an item, in sub-menus for names with levels. `hubs` are the addresses of the hubs the menu is about.
`run` is called when an item is chosen, once the values are asked for (what a window typed is kept for its next
command). `parent` is the window the question is asked in. */
void addUserCommands(QMenu* menu, int context, const QStringList& hubs, QWidget* parent,
	const std::function<void (const dcpp::UserCommand&, const LineParams&)>& run);

/** The values a command about a file or folder can use: fileFN (the path), fileSI (the size in bytes), fileSIshort,
fileTR (the hash, "NONE" for a folder), fileMN (the magnet link of a file), type ("File" or "Directory"), and the old
names of them (file, filesize, filesizeshort, tth). */
QHash<QString, QString> fileCommandParams(bool isFile, const QString& path, qint64 size, const QString& tth, const QString& magnet);

/** Sends a command about a user, through the hub the user is seen in. `extra` holds more values for the command's text
(fileFN and so on). Nothing is sent when the user is not online in that hub. */
void sendUserCommand(const QString& cid, const QString& hub, const dcpp::UserCommand& command, const LineParams& params,
	const QHash<QString, QString>& extra = QHash<QString, QString>());

} // namespace nox
