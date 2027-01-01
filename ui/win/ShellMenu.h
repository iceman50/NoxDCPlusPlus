/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The menu that Explorer has for a file or a folder, as a submenu of one of ours: for what is in the own file list, the finished
// files, the transfers and the System Log. Other programs put their items into it. Only the items are taken from Windows: the menu is
// one of Qt, so it has the colors of the program.

#pragma once

#include <QStringList>

class QMenu;
class QWidget;
struct IContextMenu;

namespace nox {

namespace shellmenu {

/** Adds the submenu "Shell menu" for a file or a folder of this computer, by its path ("Shell menus" with one for each when there are
several); nothing for none. Explorer is asked for the items when the submenu opens. */
void add(QMenu* menu, const QStringList& paths, QWidget* parent);

/** Puts the items of `source` into a menu that is empty. What is chosen is done once the menu is gone; `parent` has the windows that may
come then (the question whether to delete, for one). */
void fill(QMenu* menu, IContextMenu* source, QWidget* parent);

} // namespace shellmenu

} // namespace nox
