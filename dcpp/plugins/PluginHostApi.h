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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_HOST_API_H
#define DCPLUSPLUS_DCPP_PLUGIN_HOST_API_H

#include <string>

#include <dcpp/plugins/dcapi2.h>

namespace dcpp {

class PluginManager;

/** The functions plugins call: the dcapi2_host table and the optional extension tables. Every function
validates the session pointer, the state of the plugin, its capabilities and each argument, and answers with a
DCAPI2_* status; none of them throws. */
class PluginHostApi {
public:
	static const dcapi2_host* table() noexcept;

private:
	/** Validate the session for a call: a session of this manager, starting or running, holding the capability. */
	static dcapi2_status enter(dcapi2_session* session, uint64_t capability, PluginManager*& manager, bool allowStarting = true) noexcept;

	// general
	static dcapi2_status hostInfo(dcapi2_session*, dcapi2_host_info*);
	static void log(dcapi2_session*, int32_t level, dcapi2_str text);
	static const void* extension(dcapi2_session*, const char* name, uint32_t minVersion);
	static dcapi2_status pluginRunning(dcapi2_session*, dcapi2_str uuid, int32_t* running);

	// events
	static dcapi2_status observe(dcapi2_session*, int32_t event, const dcapi2_observe_opts*, dcapi2_observer_fn, void* user, dcapi2_id* subscription);
	static dcapi2_status intercept(dcapi2_session*, int32_t event, dcapi2_intercept_fn, void* user, dcapi2_id* subscription);
	static dcapi2_status unsubscribe(dcapi2_session*, dcapi2_id subscription);
	static dcapi2_status subscribe(dcapi2_session*, int32_t event, bool interceptor, const dcapi2_observe_opts*,
		dcapi2_observer_fn, dcapi2_intercept_fn, void* user, dcapi2_id* subscription);

	// commands
	static dcapi2_status registerCommand(dcapi2_session*, dcapi2_str name, dcapi2_str help, dcapi2_command_fn, void* user, dcapi2_id* command);
	static dcapi2_status unregisterCommand(dcapi2_session*, dcapi2_id command);

	// settings
	static dcapi2_status cfgGetStr(dcapi2_session*, dcapi2_str key, char* buf, size_t cap, size_t* needed);
	static dcapi2_status cfgGetI64(dcapi2_session*, dcapi2_str key, int64_t* out);
	static dcapi2_status cfgGetBool(dcapi2_session*, dcapi2_str key, int32_t* out);
	static dcapi2_status cfgSetStr(dcapi2_session*, dcapi2_str key, dcapi2_str value);
	static dcapi2_status cfgSetI64(dcapi2_session*, dcapi2_str key, int64_t value);
	static dcapi2_status cfgSetBool(dcapi2_session*, dcapi2_str key, int32_t value);
	static dcapi2_status cfgRemove(dcapi2_session*, dcapi2_str key);

	// hubs and users
	static dcapi2_status hubList(dcapi2_session*, dcapi2_id* ids, size_t cap, size_t* count);
	static dcapi2_status hubFind(dcapi2_session*, dcapi2_str url, dcapi2_id* hub);
	static dcapi2_status hubInfo(dcapi2_session*, dcapi2_id hub, void* buf, size_t cap, size_t* needed);
	static dcapi2_status hubConnect(dcapi2_session*, dcapi2_str url, dcapi2_str nick, dcapi2_id* hub);
	static dcapi2_status hubClose(dcapi2_session*, dcapi2_id hub);
	static dcapi2_status hubSendRaw(dcapi2_session*, dcapi2_id hub, dcapi2_bytes line);
	static dcapi2_status hubEmulate(dcapi2_session*, dcapi2_id hub, dcapi2_bytes line);
	static dcapi2_status userFind(dcapi2_session*, dcapi2_str cid, dcapi2_str hubUrl, dcapi2_id* user);
	static dcapi2_status userInfo(dcapi2_session*, dcapi2_id user, void* buf, size_t cap, size_t* needed);

	// chat
	static dcapi2_status chatSend(dcapi2_session*, dcapi2_id hub, dcapi2_str text, uint32_t flags);
	static dcapi2_status chatLocal(dcapi2_session*, dcapi2_id hub, dcapi2_str text, int32_t kind);
	static dcapi2_status pmSend(dcapi2_session*, dcapi2_id user, dcapi2_str text, uint32_t flags);

	// peers and UDP
	static dcapi2_status peerInfo(dcapi2_session*, dcapi2_id peer, void* buf, size_t cap, size_t* needed);
	static dcapi2_status peerSend(dcapi2_session*, dcapi2_id peer, dcapi2_bytes line);
	static dcapi2_status peerClose(dcapi2_session*, dcapi2_id peer, int32_t graceless);
	static dcapi2_status udpSend(dcapi2_session*, dcapi2_str ip, uint32_t port, dcapi2_bytes data);

	// queue
	static dcapi2_status queueInfo(dcapi2_session*, dcapi2_str target, void* buf, size_t cap, size_t* needed);
	static dcapi2_status queueAddFile(dcapi2_session*, dcapi2_str tth, uint64_t size, dcapi2_str target);
	static dcapi2_status queueAddList(dcapi2_session*, dcapi2_id user, uint32_t flags);
	static dcapi2_status queueRemove(dcapi2_session*, dcapi2_str target);
	static dcapi2_status queueSetPriority(dcapi2_session*, dcapi2_str target, int32_t priority);
	static dcapi2_status queuePause(dcapi2_session*, dcapi2_str target, int32_t* paused);

	// statistics and HTTP
	static dcapi2_status coreStats(dcapi2_session*, dcapi2_core_stats* out);
	static dcapi2_status httpGet(dcapi2_session*, const dcapi2_http_request* request, dcapi2_id* id);
	static dcapi2_status httpCancel(dcapi2_session*, dcapi2_id id);

	// the dcapi2.ui extension
	static dcapi2_status menuAdd(dcapi2_session*, const dcapi2_menu_item* item, dcapi2_id* id);
	static dcapi2_status menuRemove(dcapi2_session*, dcapi2_id id);
	static dcapi2_status notify(dcapi2_session*, dcapi2_str title, dcapi2_str text);
	static dcapi2_status playSound(dcapi2_session*, dcapi2_str file);
	static dcapi2_status logOpen(dcapi2_session*, dcapi2_str title, dcapi2_id* view);
	static dcapi2_status logAppend(dcapi2_session*, dcapi2_id view, int32_t severity, dcapi2_str line);
	static dcapi2_status logClose(dcapi2_session*, dcapi2_id view);

	// the dcapi2.ui.win32 extension
	static void* mainWindow(dcapi2_session*);
	static dcapi2_status post(dcapi2_session*, void (*fn)(void*), void* user);
};

} // namespace dcpp

#endif
