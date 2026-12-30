/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The menu that Explorer has for a file or a folder: the own file list has it for what is in it, as in the program of win32/
// (win32/components/ShellMenu.cpp). It is one of Windows, not of Qt: other programs put their items into it and draw them.

#pragma once

#include <QString>
#include <QStringList>

class QMenu;
class QWidget;

namespace nox {

namespace shellmenu {

/** Adds the item "Shell menu" for files and folders of this computer, by their paths (a submenu with an item for each when there are
several); nothing for none. The menu opens at the pointer when it is chosen. */
void add(QMenu* menu, const QStringList& paths, QWidget* parent);

/** Opens the menu of a file or a folder at the pointer, and does what is chosen. False when there is no such file. */
bool show(const QString& path, QWidget* parent);

/** How many items that menu has, without showing it; -1 when there is no such file (for the self-test). */
int count(const QString& path);

} // namespace shellmenu

} // namespace nox
