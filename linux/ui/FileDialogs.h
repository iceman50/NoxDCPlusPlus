/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The dialogs that ask for a file or a folder. They give the path as the core has it: with the separators of the system.

#pragma once

#include "Paths.h"

#include <QFileDialog>

namespace nox {

namespace filedialogs {

/** Asks for a file to open; empty when none was chosen. */
inline QString openFile(QWidget* parent, const QString& title = QString(), const QString& start = QString(), const QString& filter = QString()) {
	return systemPath(QFileDialog::getOpenFileName(parent, title, start, filter));
}

/** Asks for the name to save under (and whether to replace a file that is there); empty when none was chosen. */
inline QString saveFile(QWidget* parent, const QString& title = QString(), const QString& start = QString(), const QString& filter = QString()) {
	return systemPath(QFileDialog::getSaveFileName(parent, title, start, filter));
}

/** Asks for a folder, which comes without a separator at its end; empty when none was chosen. */
inline QString folder(QWidget* parent, const QString& title = QString(), const QString& start = QString()) {
	return systemPath(QFileDialog::getExistingDirectory(parent, title, start));
}

} // namespace filedialogs

} // namespace nox
