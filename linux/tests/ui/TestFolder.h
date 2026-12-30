/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// A temporary folder for a test.

#pragma once

#include <QDir>
#include <QTemporaryDir>
#include <QThread>

namespace nox {

/** Windows deletes no file that somebody still reads (the program, which hashes it, or a scanner for viruses), so it can take a moment until the
folder is gone. */
class TestFolder : public QTemporaryDir {
public:
	~TestFolder() {
		for(int i = 0; isValid() && i < 40 && !QDir(path()).removeRecursively(); ++i) {
			QThread::msleep(50);
		}
	}
};

} // namespace nox
