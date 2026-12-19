/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// A self-test of the settings dialog (--smoke-settings FOLDER): opens the dialog, goes through every page, and
// writes a picture of each (FOLDER/qt-NN.png) and what the dialog shows as JSON (FOLDER/settings.json).

#pragma once

#include <QString>

class QWidget;

namespace nox {

/** Returns 0 when every page was made and shown. */
int runSettingsSmoke(QWidget* parent, const QString& folder);

}
