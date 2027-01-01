/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The names of the functions and the lines of the source, out of the debug information of the program (NoxDCPlusPlus.pdb, which holds DWARF),
// for the log of a crash.

#pragma once

#include <cstdint>
#include <string>

struct Dwarf_Debug_s;

namespace nox {

class DebugNames {
public:
	/** Opens the file; nothing is known when that does not work, or when it is not one of these files. */
	explicit DebugNames(const std::wstring& path);
	DebugNames(const DebugNames&) = delete;
	DebugNames& operator=(const DebugNames&) = delete;
	~DebugNames();

	struct Place {
		/** "nox::MainWindow::closeNow()"; empty when it is not known. */
		std::string function;
		/** The function as the linker knows it: the one that `function` was put into, when the compiler did that, and with the names it is
		in when `function` has none. */
		std::string symbol;
		/** The file of the source; empty when it is not known. */
		std::string file;
		int line = -1;
		int column = -1;
	};
	/** What is at a place of the program, counted from where the program begins in memory. */
	Place find(uint64_t offset) const;

private:
	std::string symbolAt(uint64_t offset) const;

	int descriptor = -1;
	Dwarf_Debug_s* debug = nullptr;
	/** The address the program was linked for, which the addresses in the file are counted from. */
	uint64_t base = 0;
};

} // namespace nox
