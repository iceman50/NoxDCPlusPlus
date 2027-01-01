/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The entry point of the test programs. Most tests build the pieces of the core they need without dcpp::startup().

#include <csignal>
#include <cstdio>

#include "gtest.h"

int main(int argc, char** argv) {
#ifndef _WIN32
	// A write to a closed connection must fail with EPIPE, as it does on Windows, not end the run. (dcpp::startup() does the same.)
	std::signal(SIGPIPE, SIG_IGN);
#endif
	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
