/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The entry point of the Linux test program: the one in test/support plus what dcpp::startup() does for
// the program itself. Most tests build the pieces they need without it.

#include <csignal>
#include <cstdio>

#include "gtest.h"

int main(int argc, char** argv) {
	// A write to a closed connection must fail with EPIPE, as it does on Windows, not end the run.
	std::signal(SIGPIPE, SIG_IGN);
	std::printf("Running main() from linux/tests/gtest_main.cpp\n");
	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
