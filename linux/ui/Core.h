/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The core's headers, with what they leave to the program. Include this before any of them.

#pragma once

#ifdef _WIN32
// The core's headers want this one before the others of Windows.
#include <dcpp/core/header/w.h>
#endif

// (libintl.h gives snprintf another name for all that comes after it, so the standard library has to come first.)
#include <cstdio>

#include <libintl.h>

// Some core headers use _() and leave its meaning to the program. The windows have texts of their own (tr()), so
// the core's translations (domain libdcpp) are what the core's own texts show.
#ifndef _
#define _(String) dgettext("libdcpp", String)
#endif

#include <dcpp/core/header/compiler.h>
#include <dcpp/core/header/format.h>
