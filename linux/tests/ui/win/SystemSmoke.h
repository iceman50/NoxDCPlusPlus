/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The part of the self-test that is about Windows: its registry, what it tells of the session, what other programs send, and the names
// in the log of a crash.

#pragma once

#include <functional>

#include <QString>

namespace nox {

class MainWindow;

/** Makes the checks. `check` takes the name of one, whether it holds, and what to say when it does not; `wait` handles events until
something is so, or for as many milliseconds. */
void runSystemSmoke(MainWindow* window, const std::function<void (const QString&, bool, const QString&)>& check,
	const std::function<bool (const std::function<bool ()>&, int)>& wait);

} // namespace nox
