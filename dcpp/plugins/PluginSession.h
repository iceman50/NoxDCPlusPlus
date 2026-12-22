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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_SESSION_H
#define DCPLUSPLUS_DCPP_PLUGIN_SESSION_H

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <dcpp/plugins/PluginConfig.h>
#include <dcpp/plugins/PluginEvents.h>
#include <dcpp/plugins/PluginTypes.h>

namespace dcpp {

/** A fixed window rate limit: at most `limit` calls in each window of `windowMs`. */
struct PluginRate {
	std::atomic<int64_t> start { 0 };
	std::atomic<uint32_t> count { 0 };
	bool allow(uint32_t limit, int64_t windowMs) noexcept {
		const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
		auto begin = start.load(std::memory_order_relaxed);
		if(now - begin >= windowMs) {
			start.store(now, std::memory_order_relaxed);
			count.store(0, std::memory_order_relaxed);
		}
		return count.fetch_add(1, std::memory_order_relaxed) < limit;
	}
};

/** A command a plugin registered with the host. */
struct PluginCommand {
	uint64_t id = 0;
	string name;
	string help;
	dcapi2_command_fn fn = nullptr;
	void* user = nullptr;
};

} // namespace dcpp

/** One installed plugin, and the state of it while it runs. This is what a plugin holds a pointer to
(as an opaque dcapi2_session*), which identifies it in every call. The record lives until the program ends,
whatever happens to the plugin, so a late call from a plugin thread never reaches freed memory. */
struct dcapi2_session {
	using string = std::string;

	dcapi2_session();
	~dcapi2_session();
	dcapi2_session(const dcapi2_session&) = delete;
	dcapi2_session& operator=(const dcapi2_session&) = delete;

	// ---- identity and the manifest (guarded by PluginManager's lock while the plugin is being installed) ----
	string uuid, name, version, description, author, website;
	string path;                       // the plugin binary, inside installDir
	string installDir, dataDir;        // both end with a path separator
	string sha256;                     // of the binary, as installed
	string ui = "optional";            // none, optional or required
	std::vector<string> httpHosts;
	std::vector<string> dependencies;
	std::vector<dcpp::PluginSettingDecl> settings;
	uint64_t requested = 0;            // capabilities the manifest asks for
	uint64_t granted = 0;              // capabilities the user approved
	bool enabled = true;               // wanted: start it when the program starts
	int order = 0;                     // position in the list; plugins are called in this order
	bool inProcess = false;            // started from inside the program (tests, built-in extensions), not from a file
	string lastError;                  // why it is not running (guarded by PluginManager's lock)
	std::atomic<bool> quarantined { false };       // it was running when the program died: turned off until enabled again
	std::atomic<bool> restartPending { false };    // an update waits for a restart (the old library is still mapped)
	std::atomic<bool> moduleMapped { false };      // the library is still loaded although the plugin is stopped

	// ---- what happens while it runs ----
	std::atomic<int> state { static_cast<int>(dcpp::PluginState::Stopped) };
	std::atomic<bool> stopping { false };
	std::atomic<int64_t> inflight { 0 };             // callbacks into the plugin that have not returned
	std::mutex idleMutex;
	std::condition_variable idleCv;
	void* module = nullptr;                          // the loaded library (HMODULE or dlopen handle)
	dcapi2_plugin_stop_fn stopFn = nullptr;
	std::function<void(dcapi2_session*)> inProcessStop;   // in-process plugins: what stopFn is for a library
	uint32_t pluginFlags = 0;                        // DCAPI2_PLUGIN_*
	std::atomic<uint64_t> startedAt { 0 };           // tick of start, for the crash marker
	std::atomic<bool> markerWritten { false };
	std::atomic<uint64_t> denied { 0 };              // calls refused for lack of a capability
	dcpp::PluginRate logRate, viewRate, notifyRate;  // limits of what a plugin may print, show and play
	dcpp::PluginRate sendRate, queueRate, hubRate;   // limits of what a plugin may send, add to the queue and open

	dcpp::PluginObserverQueue queue;
	std::unique_ptr<dcpp::PluginConfigStore> config;

	// Strings the plugin may keep a pointer to until it stops (host_info).
	string infoHostName, infoHostVersion, infoPlatform, infoLocale;

	// ---- what the plugin registered; all of it is revoked when it stops ----
	std::mutex ledger;
	std::vector<std::unique_ptr<dcpp::PluginSub>> subs;
	std::vector<std::unique_ptr<dcpp::PluginSub>> graveyard;   // unsubscribed while a call of it was running
	std::vector<dcpp::PluginCommand> commands;
	std::vector<uint64_t> menus, views, requests;
	std::vector<dcpp::PluginSub*> pending;           // subscribed while starting: published when start() returns

	bool running() const noexcept { return state.load(std::memory_order_acquire) == static_cast<int>(dcpp::PluginState::Running); }
	bool has(uint64_t capability) const noexcept { return (granted & capability) == capability; }
	dcpp::PluginState currentState() const noexcept { return static_cast<dcpp::PluginState>(state.load(std::memory_order_acquire)); }

	/** Called after a callback returns; wakes a stop that waits for the plugin to go quiet. */
	void noteIdle(bool reachedZero) noexcept {
		if(reachedZero && stopping.load(std::memory_order_relaxed)) {
			std::lock_guard<std::mutex> lock(idleMutex);
			idleCv.notify_all();
		}
	}
	/** Wait until no callback is running. */
	bool waitIdle(std::chrono::milliseconds timeout);
};

namespace dcpp {
using PluginSession = ::dcapi2_session;
}

#endif
