/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// For the trial of the update (test/programs/update_trial.py).

#pragma once

#include <QString>

namespace nox {

class MainWindow;

/** Looks for a new version at this address, whose version file is good for this key, and takes it as the user does: with the buttons of its window. Without
 * an address it is the run that the update started. Both write what they see into the report, a line for each. */
void updateSmoke(MainWindow* window, const QString& address, const QString& key, const QString& report);

} // namespace nox
