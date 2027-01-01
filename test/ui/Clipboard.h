/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the program copies, while other programs of the test use the same clipboard.

#pragma once

#include <QClipboard>
#include <QGuiApplication>
#include <QLockFile>
#include <QString>

namespace nox {

/** What an action puts on the clipboard. The programs on one desktop share it, and the parts of the test run at the same time: one of
 * them at a time copies something and looks at it. (NOX_SMOKE_TURNS is a folder that all of them can use; without it there are no
 * others.) */
template<typename Action>
QString copiedBy(Action&& action) {
	const auto folder = qEnvironmentVariable("NOX_SMOKE_TURNS");
	QLockFile turn(folder + QStringLiteral("/clipboard"));
	if(!folder.isEmpty()) {
		turn.tryLock(60000);
	}
	action();
	return QGuiApplication::clipboard()->text();
}

} // namespace nox
