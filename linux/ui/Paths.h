/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Paths as the core has them: with the separator of the system, and with one more at the end of a folder. Qt has '/' everywhere,
// on Windows as well, where a path of it is not equal to the one the core has for the same file.

#pragma once

#include <QDir>
#include <QString>

namespace nox {

/** A path that Qt gave, as the system writes it. */
inline QString systemPath(const QString& path) {
	return QDir::toNativeSeparators(path);
}

/** The same for a folder: with a separator at the end. Nothing stays nothing. */
inline QString systemFolder(const QString& folder) {
	auto path = QDir::toNativeSeparators(folder);
	if(!path.isEmpty() && !path.endsWith(QDir::separator())) {
		path += QDir::separator();
	}
	return path;
}

} // namespace nox
