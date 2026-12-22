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

#include "stdinc.h"
#include <dcpp/plugins/PluginSession.h>

dcapi2_session::dcapi2_session() : queue(this) { }

dcapi2_session::~dcapi2_session() = default;

bool dcapi2_session::waitIdle(std::chrono::milliseconds timeout) {
	const auto deadline = std::chrono::steady_clock::now() + timeout;
	std::unique_lock<std::mutex> lock(idleMutex);
	// Poll as well as wait: the wake-up only comes while the stop flag is already set.
	while(inflight.load(std::memory_order_acquire) != 0) {
		const auto now = std::chrono::steady_clock::now();
		if(now >= deadline) return false;
		idleCv.wait_for(lock, std::min<std::chrono::steady_clock::duration>(deadline - now, std::chrono::milliseconds(10)));
	}
	return true;
}
