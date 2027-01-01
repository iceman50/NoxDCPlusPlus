/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a crash leaves behind, as in the older Windows program: CrashLog.txt in the profile, with the version of the program, the
// system and the stack of the thread that crashed (File > Open crash log shows it). Then the system ends the program as it does
// without this, so that its own record of the crash (a core dump) is made as well.

#pragma once

#include <QString>

namespace nox {

namespace crashlog {

/** From now on a crash is written to this file (which is replaced then). For the main thread to call, once. */
void install(const QString& file);

/** The file. */
QString path();

} // namespace crashlog

} // namespace nox
