/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The menu of the speed limits (the Windows window's fillLimiterMenu): the status bar and the tray icon offer it.

#pragma once

class QMenu;
class QWidget;

namespace nox {

/** Fills a menu with the limit of the download (or upload) speed: the speeds near the one now, "Disabled", and
"Custom..." (asks for a number). `parent` is the window the question is asked in. */
void fillLimiterMenu(QMenu* menu, bool upload, QWidget* parent);

} // namespace nox
