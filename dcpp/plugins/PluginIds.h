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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_IDS_H
#define DCPLUSPLUS_DCPP_PLUGIN_IDS_H

#include <atomic>
#include <cstdint>

namespace dcpp {

/** The IDs the plugin API hands out (dcapi2_id): the kind in the top byte, a number that is never reused
below it. A stale ID therefore names nothing and cannot be mistaken for a newer object, and an ID of the
wrong kind is refused before anything is looked up. 0 is never issued. */
enum class PluginIdKind : uint8_t {
	None = 0,
	Subscription = 1,
	Hub,
	User,
	Peer,
	Command,
	Menu,
	Request,
	View
};

constexpr uint64_t makePluginId(PluginIdKind kind, uint64_t number) noexcept {
	return (static_cast<uint64_t>(kind) << 56) | (number & 0x00FFFFFFFFFFFFFFull);
}

constexpr PluginIdKind pluginIdKind(uint64_t id) noexcept {
	return static_cast<PluginIdKind>(id >> 56);
}

constexpr uint64_t pluginIdNumber(uint64_t id) noexcept {
	return id & 0x00FFFFFFFFFFFFFFull;
}

/** The next number, process wide. Starts at 1. */
inline uint64_t nextPluginObjectNumber() noexcept {
	static std::atomic<uint64_t> counter { 0 };
	return counter.fetch_add(1, std::memory_order_relaxed) + 1;
}

inline uint64_t newPluginId(PluginIdKind kind) noexcept {
	return makePluginId(kind, nextPluginObjectNumber());
}

} // namespace dcpp

#endif
