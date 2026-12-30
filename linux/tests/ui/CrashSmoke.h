/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The part of the self-test that ends the program: a crash of a kind that is asked for (--smoke-crash). The test looks at how the program
// ends then, and at what its crash log has.

#pragma once

#include <QString>

namespace nox {

/** Crashes: "stack" (a function that calls itself without an end), "heap" (a block that is freed twice), "throw" (an exception that nobody
 * catches), "terminate" (one that leaves a function which must not let any out), "fatal" (an error of Qt), "abort", "nowhere" (a call of a
 * function that is not there), "divide" (by zero) or "callback" (in a function that Windows calls); with "-thread" after it, not in the
 * thread of the windows but in one like those of the core. */
void crashSmoke(const QString& kind);

} // namespace nox
