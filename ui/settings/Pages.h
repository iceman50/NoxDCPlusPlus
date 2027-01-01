/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

namespace nox {

class SettingsDialog;

/** Add the pages of the dialog to its tree, in the order and under the titles of the older Windows dialog. */
void registerPages(SettingsDialog& dialog);

}
