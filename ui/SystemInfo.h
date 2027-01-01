/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the chat reports (SystemStats) and the about window say of this computer and of the running program. Every system has its own
// way to ask for it: SystemInfo.cpp is the one of Linux, win/SystemInfo.cpp the one of Windows.

#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <QString>

namespace nox {

namespace SystemInfo {

/** The name of a device without control characters, runs of spaces and padding. */
inline std::string tidy(const std::string& value) {
	std::string result;
	bool space = true;
	for(const char c: value) {
		if(static_cast<unsigned char>(c) <= ' ') {
			if(!space) result += ' ';
			space = true;
		} else {
			result += c;
			space = false;
		}
	}
	if(!result.empty() && result.back() == ' ') result.pop_back();
	return result;
}

struct Cpu {
	std::string name = "Unknown CPU";
	std::string clock = "Unknown";
	/** 0 when it is not known. */
	unsigned cores = 0;
	unsigned threads = 0;
};

struct Gpu {
	std::string name;
	std::string memory;
};

struct Drive {
	std::string path;
	uint64_t free = 0, total = 0;
	bool removable = false;
	/** It has a path. One without (a recovery partition) counts for the space there is, but is not listed. */
	bool mounted = true;
};

struct Memory {
	/** 0 when it is not known. */
	uint64_t total = 0;
	uint64_t available = 0;
};

/** What this program uses. A number that is not known is 0, the processor time then less than 0. */
struct Usage {
	/** What of it is in memory now, and the most that ever was. */
	uint64_t memory = 0;
	uint64_t peakMemory = 0;
	unsigned threads = 0;
	double cpuSeconds = -1;
};

/** The system with its version: "Debian GNU/Linux 13 (trixie) 64-bit (kernel ...)", "Windows 11 Version 24H2 Pro 64-bit (build ...)". */
std::string name();
Cpu cpu();
std::vector<Gpu> gpus();
Memory memory();
Usage usage();
/** Every local drive. Network drives, optical ones and those without a medium are left out: asking them can take long. */
std::vector<Drive> drives();
/** Since when the system and this program have been running; less than 0 when it is not known. */
double systemSeconds();
double programSeconds();
/** What the program was built with. */
std::string compiler();

/** The lines of the about window on the system, and on the process: a name and a value. */
typedef std::vector<std::pair<QString, QString>> Lines;
Lines aboutSystem();
Lines aboutProcess();

#ifndef _WIN32
/** The name of the graphics adapter with this PCI vendor and device number, from a list of PCI devices (pci.ids; by
 * default the system's), such as "NVIDIA GeForce RTX 3070"; a name made of the vendor and the number when the list has
 * no such device. */
std::string pciDeviceName(unsigned vendor, unsigned device, const std::string& idsPath = std::string());
#endif

} // namespace SystemInfo

} // namespace nox
