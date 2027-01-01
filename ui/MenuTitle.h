/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The title of a context menu, as the menus of the older Windows program have it: the first line, in bold, with the icon of what
// the menu is about. (QMenu::addSection() shows its text in some styles only, and never its icon in others.)

#pragma once

class QAction;
class QIcon;
class QMenu;
class QString;

namespace nox {

/** Puts a title over whatever the menu holds. It cannot be chosen, it does not make the menu wider than a menu should be
(a long one has an ellipsis in it), and the text of its action is the title. */
QAction* setMenuTitle(QMenu* menu, const QIcon& icon, const QString& text);

} // namespace nox
