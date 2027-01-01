/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The help of the program: the pages of help/*.html, shown in a window of their own.

#pragma once

#include <QString>

class QWidget;

namespace nox {

/** Shows the help page that goes with an id of help/resource.h ("IDH_UCPAGE"); the first page if there is none with
 * that id. */
void showHelp(QWidget* parent, const QString& id);

}
