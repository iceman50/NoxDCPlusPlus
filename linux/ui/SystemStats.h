/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// What the chat reports (/stats, /netstat, /diskinfo, ...) are made of, read from this computer (win32/util/SystemStats):
// the system, the processor, the memory, the drives, the graphics adapters, the libraries, and the traffic of the
// program. The layout is the core's (StatsTemplate); this is where its values come from.

#pragma once

#include <dcpp/util/StatsTemplate.h>

#include <QString>

#include <cstdint>
#include <functional>
#include <string>

namespace nox {

namespace SystemStats {

/** Everything a report can show, read from the system right now. Contains no host, user, drive label or serial number;
 * network drives and the virtual ones (memory, containers, images) are left out. */
dcpp::StatsTemplate::Values collect();

/** One report ("stats", "netstat", "diskinfo", "diskfree", "uptime", "osinfo", "cinfo" or "libs"), laid out by the
 * user's StatsTemplates.txt where it has that section and by the built-in template (the BDC++ layout, or Markdown for
 * RTF0 when `rich`) otherwise. Does not send anything. */
dcpp::StatsTemplate::Result report(const std::string& name, bool rich);

/** BDC++'s way of writing a duration: up to three units, such as "1 week 2 days 3 hours". */
std::string formatDuration(uint64_t seconds, size_t levels = 3);

/** Opens the user's StatsTemplates.txt in their text editor, writing the built-in layouts to it first if it does not
 * exist. Throws dcpp::Exception. */
void openTemplateFile();

/** What opens a file in the user's editor (the desktop's way by default); the self-test puts its own in, so that no
 * program starts. Says whether it could. */
void setFileOpener(std::function<bool (const QString& path)> opener);

/** Replaces every layout with the built-in ones, keeping the previous file as StatsTemplates.txt.bak.
 * Throws dcpp::Exception. */
void resetTemplates();

/** The name of the graphics adapter with this PCI vendor and device number, from a list of PCI devices (pci.ids; by
 * default the system's), such as "NVIDIA GeForce RTX 3070"; a name made of the vendor and the number when the list has
 * no such device. */
std::string pciDeviceName(unsigned vendor, unsigned device, const std::string& idsPath = std::string());

}

}
