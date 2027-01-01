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

/** The functions of the dcapi2_host table. */

#include "stdinc.h"
#include <dcpp/plugins/PluginHostApi.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <thread>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/UserConnection.h>
#include <dcpp/core/io/FsPath.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hash/value/Encoder.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientListener.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/plugins/PluginHttp.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/PluginViews.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/util/Util.h>

namespace dcpp {

namespace {

constexpr size_t MaxSubscriptions = 128;
constexpr size_t MaxCommands = 64;
constexpr size_t MaxMenuItems = 32;
constexpr size_t MaxViews = 8;
constexpr size_t MaxText = 64 * 1024;          // chat text, raw lines
constexpr uint32_t SendsPerSecond = 100;       // chat, private messages, hub and peer lines, datagrams together
constexpr uint32_t QueueAddsPerTenSeconds = 100;   // files and file lists added to the download queue
constexpr uint32_t HubOpensPerTenSeconds = 20;     // hub windows opened
constexpr size_t MaxConfigValue = PluginConfigStore::MaxValueBytes;

namespace fs = std::filesystem;

/** Take a string of a plugin: the pointer is checked, the length limited, and (for text) the UTF-8 validated. */
dcapi2_status readStr(const dcapi2_str& in, size_t max, string& out, bool text = true) {
	if(in.len && !in.data) return DCAPI2_E_ARG;
	if(in.len > max) return DCAPI2_E_LIMIT;
	if(text && in.len && !validPluginText(in.data, in.len)) return DCAPI2_E_ARG;
	out.assign(in.data ? in.data : "", in.len);
	return DCAPI2_OK;
}

dcapi2_status readBytes(const dcapi2_bytes& in, size_t max, string& out) {
	if(in.len && !in.data) return DCAPI2_E_ARG;
	if(in.len > max) return DCAPI2_E_LIMIT;
	out.assign(reinterpret_cast<const char*>(in.data), in.len);
	return DCAPI2_OK;
}

string lower(string s) {
	for(auto& c: s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
	return s;
}

/** The hub of an ID, while the caller holds ClientManager's lock. */
Client* findHub(uint64_t id) {
	if(pluginIdKind(id) != PluginIdKind::Hub) return nullptr;
	for(auto* client: ClientManager::getInstance()->getClients()) if(client->pluginId == id) return client;
	return nullptr;
}

/** The user an ID names, while the caller holds ClientManager's lock. */
OnlineUser* findUser(PluginManager& manager, uint64_t id) {
	CID cid;
	string hub;
	if(!manager.findUser(id, cid, hub)) return nullptr;
	return ClientManager::getInstance()->findOnlineUserHint(cid, hub);
}

/** The path a plugin means by a queue target. The queue names an item by an absolute path, and a plugin cannot read where the
download folder is, so a path that is relative is taken to be inside the download folder. */
string queueTarget(const string& target) {
	if(target.empty() || target.size() > 1024) return target;
	try {
		const string folder = SETTING(DOWNLOAD_DIRECTORY);
		const auto given = toFsPath(target);
		if(folder.empty() || given.is_absolute() || given.has_root_name() || given.has_root_directory()) return target;
		return fromFsPath((toFsPath(folder) / given).make_preferred());
	} catch(...) {
		return target;
	}
}

/** A download target must be inside the download folder (or a subfolder), with no way out through .. or links. */
bool insideDownloadFolder(const string& target) {
	if(target.empty() || target.size() > 1024 || !validPluginText(target.data(), target.size())) return false;
	if(SETTING(DOWNLOAD_DIRECTORY).empty()) return false;
	try {
		auto root = fs::weakly_canonical(toFsPath(SETTING(DOWNLOAD_DIRECTORY)));
		if(!root.has_filename()) root = root.parent_path();      // the setting ends with a separator, which a folder not made yet keeps
		const auto path = fs::weakly_canonical(toFsPath(target));
		if(!path.is_absolute() || !path.has_filename() || path == root) return false;      // a file in the folder, not the folder
		auto it = path.begin();
		for(auto part = root.begin(); part != root.end(); ++part, ++it) {
			if(it == path.end() || *it != *part) return false;
		}
		return true;
	} catch(...) {
		return false;
	}
}

dcapi2_status status(bool ok) { return ok ? DCAPI2_OK : DCAPI2_E_FAIL; }

} // namespace

// ---- the table -------------------------------------------------------------------------------------------

const dcapi2_host* PluginHostApi::table() noexcept {
	static const dcapi2_host host = [] {
		dcapi2_host h {};
		h.size = sizeof(h);
		h.major = DCAPI2_MAJOR;
		h.minor = DCAPI2_MINOR;
		h.host_info = &PluginHostApi::hostInfo;
		h.log = &PluginHostApi::log;
		h.extension = &PluginHostApi::extension;
		h.plugin_running = &PluginHostApi::pluginRunning;
		h.observe = &PluginHostApi::observe;
		h.intercept = &PluginHostApi::intercept;
		h.unsubscribe = &PluginHostApi::unsubscribe;
		h.register_command = &PluginHostApi::registerCommand;
		h.unregister_command = &PluginHostApi::unregisterCommand;
		h.cfg_get_str = &PluginHostApi::cfgGetStr;
		h.cfg_get_i64 = &PluginHostApi::cfgGetI64;
		h.cfg_get_bool = &PluginHostApi::cfgGetBool;
		h.cfg_set_str = &PluginHostApi::cfgSetStr;
		h.cfg_set_i64 = &PluginHostApi::cfgSetI64;
		h.cfg_set_bool = &PluginHostApi::cfgSetBool;
		h.cfg_remove = &PluginHostApi::cfgRemove;
		h.hub_list = &PluginHostApi::hubList;
		h.hub_find = &PluginHostApi::hubFind;
		h.hub_info = &PluginHostApi::hubInfo;
		h.hub_connect = &PluginHostApi::hubConnect;
		h.hub_close = &PluginHostApi::hubClose;
		h.hub_send_raw = &PluginHostApi::hubSendRaw;
		h.hub_emulate = &PluginHostApi::hubEmulate;
		h.user_find = &PluginHostApi::userFind;
		h.user_info = &PluginHostApi::userInfo;
		h.chat_send = &PluginHostApi::chatSend;
		h.chat_local = &PluginHostApi::chatLocal;
		h.pm_send = &PluginHostApi::pmSend;
		h.peer_info = &PluginHostApi::peerInfo;
		h.peer_send = &PluginHostApi::peerSend;
		h.peer_close = &PluginHostApi::peerClose;
		h.udp_send = &PluginHostApi::udpSend;
		h.queue_info = &PluginHostApi::queueInfo;
		h.queue_add_file = &PluginHostApi::queueAddFile;
		h.queue_add_list = &PluginHostApi::queueAddList;
		h.queue_remove = &PluginHostApi::queueRemove;
		h.queue_set_priority = &PluginHostApi::queueSetPriority;
		h.queue_pause = &PluginHostApi::queuePause;
		h.core_stats = &PluginHostApi::coreStats;
		h.http_get = &PluginHostApi::httpGet;
		h.http_cancel = &PluginHostApi::httpCancel;
		return h;
	}();
	return &host;
}

dcapi2_status PluginHostApi::enter(dcapi2_session* session, uint64_t capability, PluginManager*& manager, bool allowStarting) noexcept {
	manager = PluginManager::getInstance();
	if(!manager || !session || !manager->valid(session)) return DCAPI2_E_ARG;
	const auto state = session->currentState();
	if(state != PluginState::Running && !(allowStarting && state == PluginState::Starting)) return DCAPI2_E_STATE;
	if(capability && !session->has(capability)) {
		session->denied.fetch_add(1, std::memory_order_relaxed);
		return DCAPI2_E_DENIED;
	}
	return DCAPI2_OK;
}

// ---- general ---------------------------------------------------------------------------------------------

dcapi2_status PluginHostApi::hostInfo(dcapi2_session* s, dcapi2_host_info* out) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, 0, manager)) return st;
		if(!out || out->size < 8) return DCAPI2_E_ARG;
		dcapi2_host_info info {};
		info.size = static_cast<uint32_t>(std::min<size_t>(out->size, sizeof(info)));
		info.flags = manager->getUiHost() ? DCAPI2_HOSTF_UI : DCAPI2_HOSTF_DAEMON;
		info.api_major = DCAPI2_MAJOR;
		info.api_minor = DCAPI2_MINOR;
		info.host_name = pluginStr(s->infoHostName);
		info.host_version = pluginStr(s->infoHostVersion);
		info.platform = pluginStr(s->infoPlatform);
		info.locale = pluginStr(s->infoLocale);
		info.install_dir = pluginStr(s->installDir);
		info.data_dir = pluginStr(s->dataDir);
		memcpy(out, &info, info.size);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

void PluginHostApi::log(dcapi2_session* s, int32_t level, dcapi2_str text) {
	try {
		PluginManager* manager;
		if(enter(s, 0, manager)) return;
		if(!s->logRate.allow(50, 1000)) return;
		string line;
		if(readStr(text, 4096, line)) return;
		LogMessage::Severity severity = LogMessage::SEV_INFO;
		switch(level) {
		case DCAPI2_LOG_DEBUG: severity = LogMessage::SEV_VERBOSE; break;
		case DCAPI2_LOG_WARNING: severity = LogMessage::SEV_WARNING; break;
		case DCAPI2_LOG_ERROR: severity = LogMessage::SEV_ERROR; break;
		default: break;
		}
		LogManager::getInstance()->message("[" + s->name + "] " + line, severity, _("Plugins"));
	} catch(...) { }
}

const void* PluginHostApi::extension(dcapi2_session* s, const char* name, uint32_t minVersion) {
	try {
		PluginManager* manager;
		if(enter(s, 0, manager) || !name) return nullptr;
		const string wanted(name);
		auto* ui = manager->getUiHost();
		if(wanted == DCAPI2_EXT_UI) {
			if(!ui || minVersion > 1) return nullptr;
			if(!s->has(DCAPI2_CAP_UI_MENU) && !s->has(DCAPI2_CAP_UI_VIEW) && !s->has(DCAPI2_CAP_UI_NOTIFY)) return nullptr;
			static const dcapi2_ui table = [] {
				dcapi2_ui t {};
				t.size = sizeof(t);
				t.version = 1;
				t.menu_add = &PluginHostApi::menuAdd;
				t.menu_remove = &PluginHostApi::menuRemove;
				t.notify = &PluginHostApi::notify;
				t.play_sound = &PluginHostApi::playSound;
				t.log_open = &PluginHostApi::logOpen;
				t.log_append = &PluginHostApi::logAppend;
				t.log_close = &PluginHostApi::logClose;
				return t;
			}();
			return &table;
		}
		if(wanted == DCAPI2_EXT_UI_WIN32) {
			if(!ui || minVersion > 1 || !(ui->nativeFlags() & DCAPI2_UIF_WIN32) || !s->has(DCAPI2_CAP_UI_NATIVE)) return nullptr;
			static const dcapi2_ui_win32 table = [] {
				dcapi2_ui_win32 t {};
				t.size = sizeof(t);
				t.version = 1;
				t.main_window = &PluginHostApi::mainWindow;
				t.post = &PluginHostApi::post;
				return t;
			}();
			return &table;
		}
		return nullptr;
	} catch(...) { return nullptr; }
}

dcapi2_status PluginHostApi::pluginRunning(dcapi2_session* s, dcapi2_str uuid, int32_t* running) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, 0, manager)) return st;
		string text;
		if(!running) return DCAPI2_E_ARG;
		if(const auto st = readStr(uuid, 64, text)) return st;
		const auto canonical = canonicalPluginUuid(text);
		if(canonical.empty()) return DCAPI2_E_ARG;
		*running = manager->isRunning(canonical) ? 1 : 0;
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- events ----------------------------------------------------------------------------------------------

dcapi2_status PluginHostApi::subscribe(dcapi2_session* s, int32_t event, bool interceptor, const dcapi2_observe_opts* opts,
	dcapi2_observer_fn observer, dcapi2_intercept_fn interceptFn, void* user, dcapi2_id* out)
{
	try {
		if(!out || (interceptor ? !interceptFn : !observer)) return DCAPI2_E_ARG;
		const auto* info = pluginEventInfo(event);
		if(!info || event == DCAPI2_EV_DROPPED) return DCAPI2_E_ARG;
		const uint64_t capability = interceptor ? info->interceptCapability : info->observeCapability;
		if(interceptor ? capability == 0 : info->interceptOnly) return DCAPI2_E_UNSUPPORTED;
		PluginManager* manager;
		if(const auto st = enter(s, capability, manager)) return st;

		uint32_t maxPayload = 0;
		if(!interceptor && opts && DCAPI2_HAS(opts, dcapi2_observe_opts, max_payload)) {
			maxPayload = std::min<uint32_t>(opts->max_payload, 1u << 20);
		}
		auto sub = std::make_unique<PluginSub>();
		sub->id = newPluginId(PluginIdKind::Subscription);
		sub->session = s;
		sub->event = event;
		sub->interceptor = interceptor;
		sub->observer = observer;
		sub->intercept = interceptFn;
		sub->user = user;
		sub->maxPayload = maxPayload;
		auto* raw = sub.get();
		const auto id = sub->id;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			const auto state = s->currentState();
			if(state != PluginState::Running && state != PluginState::Starting) return DCAPI2_E_STATE;
			if(s->subs.size() >= MaxSubscriptions) return DCAPI2_E_LIMIT;
			if(interceptor && manager->table.interceptorCount(event) >= PluginEventTable::MaxInterceptors) return DCAPI2_E_LIMIT;
			s->subs.push_back(std::move(sub));
			if(state == PluginState::Starting) {
				s->pending.push_back(raw);       // published when start() has returned successfully
			} else {
				manager->table.add(raw);
				manager->replayState(*raw);
			}
		}
		*out = id;
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::observe(dcapi2_session* s, int32_t event, const dcapi2_observe_opts* opts,
	dcapi2_observer_fn fn, void* user, dcapi2_id* subscription)
{
	return subscribe(s, event, false, opts, fn, nullptr, user, subscription);
}

dcapi2_status PluginHostApi::intercept(dcapi2_session* s, int32_t event, dcapi2_intercept_fn fn, void* user,
	dcapi2_id* subscription)
{
	return subscribe(s, event, true, nullptr, nullptr, fn, user, subscription);
}

dcapi2_status PluginHostApi::unsubscribe(dcapi2_session* s, dcapi2_id id) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, 0, manager)) return st;
		if(pluginIdKind(id) != PluginIdKind::Subscription) return DCAPI2_E_STALE;
		std::unique_ptr<PluginSub> sub;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			const auto found = std::find_if(s->subs.begin(), s->subs.end(), [&](const auto& other) { return other->id == id; });
			if(found == s->subs.end()) return DCAPI2_E_STALE;
			sub = std::move(*found);
			s->subs.erase(found);
			s->pending.erase(std::remove(s->pending.begin(), s->pending.end(), sub.get()), s->pending.end());
		}
		manager->table.remove(sub.get());
		if(sub->interceptor) {
			// Do not return while another thread is inside the callback: the plugin may free what it uses.
			const int own = pluginInsideIntercept(sub.get()) ? 1 : 0;
			const auto until = pluginWaitLimit();
			while(sub->running.load() > own && std::chrono::steady_clock::now() < until) std::this_thread::sleep_for(std::chrono::milliseconds(1));
			if(sub->running.load() > 0) {
				std::lock_guard<std::mutex> lock(s->ledger);
				s->graveyard.push_back(std::move(sub));    // a call of its own is still on the stack: free it later
			}
		} else {
			s->queue.removeSubscription(id);
		}
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- commands --------------------------------------------------------------------------------------------

dcapi2_status PluginHostApi::registerCommand(dcapi2_session* s, dcapi2_str name, dcapi2_str help, dcapi2_command_fn fn,
	void* user, dcapi2_id* out)
{
	try {
		PluginManager* manager;
		if(const auto st = enter(s, 0, manager)) return st;
		if(!fn || !out) return DCAPI2_E_ARG;
		string commandName, helpText;
		if(const auto st = readStr(name, 32, commandName)) return st;
		if(const auto st = readStr(help, 256, helpText)) return st;
		commandName = lower(commandName);
		if(commandName.empty()) return DCAPI2_E_ARG;
		for(const auto c: commandName) {
			if(!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return DCAPI2_E_ARG;
		}
		auto record = std::make_shared<PluginManager::CommandRecord>();
		record->id = newPluginId(PluginIdKind::Command);
		record->name = commandName;
		record->help = helpText;
		record->session = s;
		record->fn = fn;
		record->user = user;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			const auto state = s->currentState();
			if(state != PluginState::Running && state != PluginState::Starting) return DCAPI2_E_STATE;
			if(s->commands.size() >= MaxCommands) return DCAPI2_E_LIMIT;
			{
				std::lock_guard<std::mutex> commandsLock(manager->commandsMutex);
				if(manager->commands.count(commandName)) return DCAPI2_E_EXISTS;
				manager->commands.emplace(commandName, record);
			}
			s->commands.push_back({ record->id, commandName, helpText, fn, user });
		}
		*out = record->id;
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::unregisterCommand(dcapi2_session* s, dcapi2_id id) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, 0, manager)) return st;
		if(pluginIdKind(id) != PluginIdKind::Command) return DCAPI2_E_STALE;
		string name;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			const auto found = std::find_if(s->commands.begin(), s->commands.end(), [&](const auto& c) { return c.id == id; });
			if(found == s->commands.end()) return DCAPI2_E_STALE;
			name = found->name;
			s->commands.erase(found);
		}
		if(auto record = manager->findCommand(name)) {
			if(record->id == id) manager->removeCommandRecord(record, pluginWaitLimit());
		}
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- settings --------------------------------------------------------------------------------------------

namespace {
struct KeyCall {
	dcapi2_status result = DCAPI2_OK;
	PluginManager* manager = nullptr;
	string key;
	PluginConfigStore* config = nullptr;
};
}

#define DCAPI2_CFG_PROLOGUE \
	PluginManager* manager; \
	if(const auto st = enter(s, 0, manager)) return st; \
	string name; \
	if(const auto st = readStr(key, 64, name)) return st; \
	auto* config = s->config.get(); \
	if(!config) return DCAPI2_E_STATE;

dcapi2_status PluginHostApi::cfgGetStr(dcapi2_session* s, dcapi2_str key, char* buf, size_t cap, size_t* needed) {
	try {
		DCAPI2_CFG_PROLOGUE
		string value;
		if(const auto st = config->getString(name, value)) return st;
		if(needed) *needed = value.size() + 1;
		if(!buf || cap < value.size() + 1) return DCAPI2_E_BUFFER;
		memcpy(buf, value.data(), value.size());
		buf[value.size()] = 0;
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::cfgGetI64(dcapi2_session* s, dcapi2_str key, int64_t* out) {
	try {
		DCAPI2_CFG_PROLOGUE
		if(!out) return DCAPI2_E_ARG;
		return config->getInt(name, *out);
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::cfgGetBool(dcapi2_session* s, dcapi2_str key, int32_t* out) {
	try {
		DCAPI2_CFG_PROLOGUE
		if(!out) return DCAPI2_E_ARG;
		return config->getBool(name, *out);
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::cfgSetStr(dcapi2_session* s, dcapi2_str key, dcapi2_str value) {
	try {
		DCAPI2_CFG_PROLOGUE
		string text;
		if(const auto st = readStr(value, MaxConfigValue, text)) return st;
		return config->setString(name, text);
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::cfgSetI64(dcapi2_session* s, dcapi2_str key, int64_t value) {
	try {
		DCAPI2_CFG_PROLOGUE
		return config->setInt(name, value);
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::cfgSetBool(dcapi2_session* s, dcapi2_str key, int32_t value) {
	try {
		DCAPI2_CFG_PROLOGUE
		return config->setBool(name, value != 0);
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::cfgRemove(dcapi2_session* s, dcapi2_str key) {
	try {
		DCAPI2_CFG_PROLOGUE
		return config->remove(name);
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- hubs and users --------------------------------------------------------------------------------------

dcapi2_status PluginHostApi::hubList(dcapi2_session* s, dcapi2_id* ids, size_t cap, size_t* count) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_READ, manager)) return st;
		if(!count || (cap && !ids)) return DCAPI2_E_ARG;
		size_t total = 0;
		{
			auto lock = ClientManager::getInstance()->lock();
			for(auto* client: ClientManager::getInstance()->getClients()) {
				if(total < cap) ids[total] = client->pluginId;
				++total;
			}
		}
		*count = total;
		return total > cap ? DCAPI2_E_BUFFER : DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::hubFind(dcapi2_session* s, dcapi2_str url, dcapi2_id* hub) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_READ, manager)) return st;
		string wanted;
		if(!hub) return DCAPI2_E_ARG;
		if(const auto st = readStr(url, 512, wanted)) return st;
		auto lock = ClientManager::getInstance()->lock();
		for(auto* client: ClientManager::getInstance()->getClients()) {
			if(Util::stricmp(client->getHubUrl(), wanted) == 0) {
				*hub = client->pluginId;
				return DCAPI2_OK;
			}
		}
		return DCAPI2_E_NOTFOUND;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::hubInfo(dcapi2_session* s, dcapi2_id id, void* buf, size_t cap, size_t* needed) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_READ, manager)) return st;
		auto lock = ClientManager::getInstance()->lock();
		auto* client = findHub(id);
		if(!client) return DCAPI2_E_STALE;
		PluginHubView view(*client);
		return pluginFillBuffer(view, buf, cap, needed);
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::hubConnect(dcapi2_session* s, dcapi2_str url, dcapi2_str nick, dcapi2_id* hub) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_CONTROL, manager, false)) return st;
		string address, name;
		if(const auto st = readStr(url, 512, address)) return st;
		if(const auto st = readStr(nick, 128, name)) return st;
		static const char* const schemes[] = { "adc://", "adcs://", "dchub://", "nmdcs://", "nmdc://" };
		const auto lowered = lower(address);
		bool ok = false;
		for(const auto scheme: schemes) if(lowered.compare(0, strlen(scheme), scheme) == 0 && lowered.size() > strlen(scheme)) ok = true;
		if(!ok || address.find_first_of(" \t\r\n") != string::npos) return DCAPI2_E_ARG;
		auto* ui = manager->getUiHost();
		if(!ui) return DCAPI2_E_UNSUPPORTED;
		if(!s->hubRate.allow(HubOpensPerTenSeconds, 10000)) return DCAPI2_E_LIMIT;
		if(hub) *hub = 0;     // the hub is opened by the interface; it appears with hub.online
		return status(ui->connectHub(address, name));
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::hubClose(dcapi2_session* s, dcapi2_id id) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_CONTROL, manager, false)) return st;
		auto lock = ClientManager::getInstance()->lock();
		auto* client = findHub(id);
		if(!client) return DCAPI2_E_STALE;
		client->setAutoReconnect(false);
		client->disconnect(true);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::hubSendRaw(dcapi2_session* s, dcapi2_id id, dcapi2_bytes line) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_CONTROL, manager, false)) return st;
		string data;
		if(const auto st = readBytes(line, MaxText, data)) return st;
		auto lock = ClientManager::getInstance()->lock();
		auto* client = findHub(id);
		if(!client) return DCAPI2_E_STALE;
		const char separator = client->getSeparator();
		if(data.find(separator) != string::npos) return DCAPI2_E_ARG;      // one line only
		if(!client->isConnected()) return DCAPI2_E_STATE;
		if(!s->sendRate.allow(SendsPerSecond, 1000)) return DCAPI2_E_LIMIT;
		data.push_back(separator);
		PluginSuppress suppress;
		client->send(data.data(), data.size());
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::hubEmulate(dcapi2_session* s, dcapi2_id id, dcapi2_bytes line) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_CONTROL, manager, false)) return st;
		string text;
		// Bytes, as the hub sends them: an NMDC line is in the hub's encoding and holds control characters (the flag of a $MyINFO).
		if(const auto st = readBytes(line, MaxText, text)) return st;
		if(text.empty()) return DCAPI2_E_ARG;
		auto lock = ClientManager::getInstance()->lock();
		auto* client = findHub(id);
		if(!client) return DCAPI2_E_STALE;
		if(text.find(client->getSeparator()) != string::npos) return DCAPI2_E_ARG;      // one line only, as a hub sends them
		if(!client->isConnected()) return DCAPI2_E_STATE;
		if(!s->sendRate.allow(SendsPerSecond, 1000)) return DCAPI2_E_LIMIT;
		// The line is handled on the hub's own thread, as one from the hub is: the state of the hub object is for that
		// thread alone. What the program sends in answer is not offered to interceptors, as for any send of a plugin.
		client->callAsync([client, text = std::move(text)] {
			if(!client->isConnected()) return;
			PluginSuppress suppress;
			client->emulateCommand(text);
		});
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::userFind(dcapi2_session* s, dcapi2_str cidText, dcapi2_str hubUrl, dcapi2_id* user) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_READ, manager)) return st;
		string cidString, hub;
		if(!user) return DCAPI2_E_ARG;
		if(const auto st = readStr(cidText, 64, cidString)) return st;
		if(const auto st = readStr(hubUrl, 512, hub)) return st;
		if(cidString.size() != 39 || !Encoder::isBase32(cidString.c_str())) return DCAPI2_E_ARG;
		const CID cid(cidString);
		auto lock = ClientManager::getInstance()->lock();
		auto* online = hub.empty() ? ClientManager::getInstance()->findOnlineUser(cid, hub) :
			ClientManager::getInstance()->findOnlineUserHint(cid, hub);
		if(!online) return DCAPI2_E_NOTFOUND;
		*user = manager->userId(*online);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::userInfo(dcapi2_session* s, dcapi2_id id, void* buf, size_t cap, size_t* needed) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HUB_READ, manager)) return st;
		auto lock = ClientManager::getInstance()->lock();
		auto* online = findUser(*manager, id);
		if(!online) return DCAPI2_E_STALE;
		PluginUserView view(*online, id, online->getClient().pluginId);
		return pluginFillBuffer(view, buf, cap, needed);
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- chat ------------------------------------------------------------------------------------------------

dcapi2_status PluginHostApi::chatSend(dcapi2_session* s, dcapi2_id id, dcapi2_str text, uint32_t flags) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_CHAT_WRITE, manager, false)) return st;
		if((flags & ~DCAPI2_CHAT_FLAG_THIRD_PERSON) != 0) return DCAPI2_E_ARG;      // the other bits are reserved
		string message;
		if(const auto st = readStr(text, MaxText, message)) return st;
		if(message.empty()) return DCAPI2_E_ARG;
		auto lock = ClientManager::getInstance()->lock();
		auto* client = findHub(id);
		if(!client) return DCAPI2_E_STALE;
		if(!client->isConnected()) return DCAPI2_E_STATE;
		if(!s->sendRate.allow(SendsPerSecond, 1000)) return DCAPI2_E_LIMIT;
		PluginSuppress suppress;
		return status(client->hubMessage(message, (flags & DCAPI2_CHAT_FLAG_THIRD_PERSON) != 0));
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::chatLocal(dcapi2_session* s, dcapi2_id id, dcapi2_str text, int32_t kind) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_CHAT_WRITE, manager, false)) return st;
		string message;
		if(const auto st = readStr(text, MaxText, message)) return st;
		if(kind != DCAPI2_LOCAL_CLIENT && kind != DCAPI2_LOCAL_STATUS && kind != DCAPI2_LOCAL_SYSTEM) return DCAPI2_E_ARG;
		auto lock = ClientManager::getInstance()->lock();
		auto* client = findHub(id);
		if(!client) return DCAPI2_E_STALE;
		const int type = kind == DCAPI2_LOCAL_STATUS ? ClientListener::LINE_STATUS :
			kind == DCAPI2_LOCAL_SYSTEM ? ClientListener::LINE_SYSTEM : ClientListener::LINE_GENERAL;
		client->fire(ClientListener::ClientLine(), client, message, type);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::pmSend(dcapi2_session* s, dcapi2_id id, dcapi2_str text, uint32_t flags) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_CHAT_WRITE, manager, false)) return st;
		if((flags & ~DCAPI2_CHAT_FLAG_THIRD_PERSON) != 0) return DCAPI2_E_ARG;      // the other bits are reserved
		string message;
		if(const auto st = readStr(text, MaxText, message)) return st;
		if(message.empty()) return DCAPI2_E_ARG;
		HintedUser target;
		{
			auto lock = ClientManager::getInstance()->lock();
			auto* online = findUser(*manager, id);
			if(!online) return DCAPI2_E_STALE;
			target = HintedUser(online->getUser(), online->getClient().getHubUrl());
		}
		if(!s->sendRate.allow(SendsPerSecond, 1000)) return DCAPI2_E_LIMIT;
		PluginSuppress suppress;
		return status(ClientManager::getInstance()->privateMessage(target, message,
			(flags & DCAPI2_CHAT_FLAG_THIRD_PERSON) != 0));
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- peers and UDP ---------------------------------------------------------------------------------------

dcapi2_status PluginHostApi::peerInfo(dcapi2_session* s, dcapi2_id id, void* buf, size_t cap, size_t* needed) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_NET_TAP, manager)) return st;
		if(pluginIdKind(id) != PluginIdKind::Peer) return DCAPI2_E_STALE;
		// Look the user up first, without holding both locks at once.
		HintedUser who;
		const bool found = ConnectionManager::getInstance()->withConnection(id, [&](UserConnection& c) { who = c.getHintedUser(); });
		if(!found) return DCAPI2_E_STALE;
		uint64_t userValue = 0;
		if(who.user) {
			auto lock = ClientManager::getInstance()->lock();
			if(auto* online = ClientManager::getInstance()->findOnlineUserHint(who.user->getCID(), who.hint)) userValue = manager->userId(*online);
		}
		dcapi2_status result = DCAPI2_E_STALE;
		ConnectionManager::getInstance()->withConnection(id, [&](UserConnection& c) {
			PluginPeerView view(c, userValue);
			result = pluginFillBuffer(view, buf, cap, needed);
		});
		return result;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::peerSend(dcapi2_session* s, dcapi2_id id, dcapi2_bytes line) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_NET_INTERCEPT, manager, false)) return st;
		if(pluginIdKind(id) != PluginIdKind::Peer) return DCAPI2_E_STALE;
		string data;
		if(const auto st = readBytes(line, MaxText, data)) return st;
		dcapi2_status result = DCAPI2_E_STALE;
		ConnectionManager::getInstance()->withConnection(id, [&](UserConnection& c) {
			// Private Send has its own, authenticated channel: no raw lines on it, and none of its records on another.
			if(c.isSet(UserConnection::FLAG_PRIVATE_TRANSFER) || data.compare(0, 4, "CPFT") == 0) { result = DCAPI2_E_DENIED; return; }
			const bool nmdc = c.isSet(UserConnection::FLAG_NMDC);
			if(data.find(nmdc ? '|' : '\n') != string::npos) { result = DCAPI2_E_ARG; return; }      // one line only
			if(nmdc) {
				data.push_back('|');
			} else {
				try { AdcCommand parsed(data); } catch(const ParseException&) { result = DCAPI2_E_ARG; return; }
			}
			if(!s->sendRate.allow(SendsPerSecond, 1000)) { result = DCAPI2_E_LIMIT; return; }
			PluginSuppress suppress;
			// An ADC command that does not fit the state of the connection is not sent: say so.
			result = c.sendRaw(data) ? DCAPI2_OK : DCAPI2_E_STATE;
		});
		return result;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::peerClose(dcapi2_session* s, dcapi2_id id, int32_t graceless) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_NET_INTERCEPT, manager, false)) return st;
		if(pluginIdKind(id) != PluginIdKind::Peer) return DCAPI2_E_STALE;
		const bool found = ConnectionManager::getInstance()->withConnection(id, [&](UserConnection& c) { c.disconnect(graceless != 0); });
		return found ? DCAPI2_OK : DCAPI2_E_STALE;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::udpSend(dcapi2_session* s, dcapi2_str ip, uint32_t port, dcapi2_bytes data) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_NET_UDP_SEND, manager, false)) return st;
		string address, payload;
		if(const auto st = readStr(ip, 64, address)) return st;
		if(const auto st = readBytes(data, 64 * 1024, payload)) return st;
		if(payload.empty() || port == 0 || port > 65535) return DCAPI2_E_ARG;
		// Public addresses only: a plugin cannot be used to probe the local network.
		if(!Util::isSafePeerEndpoint(address, std::to_string(port), string(), false)) return DCAPI2_E_ARG;
		if(!s->sendRate.allow(SendsPerSecond, 1000)) return DCAPI2_E_LIMIT;
		PluginSuppress suppress;
		ClientManager::getInstance()->sendUDP(address, std::to_string(port), payload, string());
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- queue -----------------------------------------------------------------------------------------------

dcapi2_status PluginHostApi::queueInfo(dcapi2_session* s, dcapi2_str target, void* buf, size_t cap, size_t* needed) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_QUEUE_READ, manager)) return st;
		string path;
		if(const auto st = readStr(target, 1024, path)) return st;
		path = queueTarget(path);
		dcapi2_status result = DCAPI2_E_NOTFOUND;
		QueueManager::getInstance()->lockedOperation([&](const QueueItem::StringMap& queue) {
			auto key = path;
			const auto found = queue.find(&key);
			if(found == queue.end()) return;
			PluginQueueView view(*found->second);
			result = pluginFillBuffer(view, buf, cap, needed);
		});
		return result;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::queueAddFile(dcapi2_session* s, dcapi2_str tth, uint64_t size, dcapi2_str target) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_QUEUE_WRITE, manager, false)) return st;
		string root, path;
		if(const auto st = readStr(tth, 64, root)) return st;
		if(const auto st = readStr(target, 1024, path)) return st;
		path = queueTarget(path);
		if(root.size() != 39 || !Encoder::isBase32(root.c_str()) || size > static_cast<uint64_t>(INT64_MAX)) return DCAPI2_E_ARG;
		if(!insideDownloadFolder(path)) return DCAPI2_E_ARG;
		if(!s->queueRate.allow(QueueAddsPerTenSeconds, 10000)) return DCAPI2_E_LIMIT;
		try {
			QueueManager::getInstance()->addMagnet(path, static_cast<int64_t>(size), TTHValue(root));
		} catch(const Exception&) {
			return DCAPI2_E_FAIL;
		}
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::queueAddList(dcapi2_session* s, dcapi2_id id, uint32_t flags) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_QUEUE_WRITE, manager, false)) return st;
		if(flags != 0) return DCAPI2_E_ARG;      // reserved
		HintedUser target;
		{
			auto lock = ClientManager::getInstance()->lock();
			auto* online = findUser(*manager, id);
			if(!online) return DCAPI2_E_STALE;
			target = HintedUser(online->getUser(), online->getClient().getHubUrl());
		}
		if(!s->queueRate.allow(QueueAddsPerTenSeconds, 10000)) return DCAPI2_E_LIMIT;
		try {
			QueueManager::getInstance()->addList(target, 0);
		} catch(const Exception&) {
			return DCAPI2_E_FAIL;
		}
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

namespace {
const int NotQueued = -2;
/** The priority of the queue item with this target, or NotQueued. */
int queuedPriority(const string& path) {
	int priority = NotQueued;
	QueueManager::getInstance()->lockedOperation([&](const QueueItem::StringMap& queue) {
		auto key = path;
		const auto found = queue.find(&key);
		if(found != queue.end()) priority = static_cast<int>(found->second->getPriority());
	});
	return priority;
}
}

dcapi2_status PluginHostApi::queueRemove(dcapi2_session* s, dcapi2_str target) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_QUEUE_WRITE, manager, false)) return st;
		string path;
		if(const auto st = readStr(target, 1024, path)) return st;
		path = queueTarget(path);
		if(queuedPriority(path) == NotQueued) return DCAPI2_E_NOTFOUND;
		QueueManager::getInstance()->remove(path);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::queueSetPriority(dcapi2_session* s, dcapi2_str target, int32_t priority) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_QUEUE_WRITE, manager, false)) return st;
		string path;
		if(const auto st = readStr(target, 1024, path)) return st;
		path = queueTarget(path);
		if(priority < QueueItem::PAUSED || priority > QueueItem::HIGHEST) return DCAPI2_E_ARG;
		if(queuedPriority(path) == NotQueued) return DCAPI2_E_NOTFOUND;
		QueueManager::getInstance()->setPriority(path, static_cast<QueueItem::Priority>(priority));
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::queuePause(dcapi2_session* s, dcapi2_str target, int32_t* paused) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_QUEUE_WRITE, manager, false)) return st;
		string path;
		if(const auto st = readStr(target, 1024, path)) return st;
		path = queueTarget(path);
		if(!paused) return DCAPI2_E_ARG;
		const int current = queuedPriority(path);
		if(current == NotQueued) return DCAPI2_E_NOTFOUND;
		// In: 1 pauses; 0 lets a paused item run again (at normal priority, as the Queue window does) and leaves
		// one that is not paused alone. Out: whether it is paused now.
		if(*paused != 0) {
			if(current != QueueItem::PAUSED) QueueManager::getInstance()->setPriority(path, QueueItem::PAUSED);
		} else if(current == QueueItem::PAUSED) {
			QueueManager::getInstance()->setPriority(path, QueueItem::NORMAL);
		}
		*paused = queuedPriority(path) == QueueItem::PAUSED ? 1 : 0;
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- statistics and HTTP ---------------------------------------------------------------------------------

dcapi2_status PluginHostApi::coreStats(dcapi2_session* s, dcapi2_core_stats* out) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_CORE_STATS, manager)) return st;
		if(!out || out->size < 8) return DCAPI2_E_ARG;
		dcapi2_core_stats stats {};
		stats.size = static_cast<uint32_t>(std::min<size_t>(out->size, sizeof(stats)));
		stats.uptime_s = (GET_TICK() - manager->startedTick) / 1000;
		stats.share_bytes = static_cast<uint64_t>(std::max<int64_t>(0, ShareManager::getInstance()->getShareSize()));
		stats.share_files = ShareManager::getInstance()->getSharedFiles();
		stats.total_downloaded = static_cast<uint64_t>(std::max<int64_t>(0, SETTING(TOTAL_DOWNLOAD)));
		stats.total_uploaded = static_cast<uint64_t>(std::max<int64_t>(0, SETTING(TOTAL_UPLOAD)));
		stats.download_speed = static_cast<uint64_t>(std::max<int64_t>(0, DownloadManager::getInstance()->getRunningAverage()));
		stats.upload_speed = static_cast<uint64_t>(std::max<int64_t>(0, UploadManager::getInstance()->getRunningAverage()));
		{
			auto lock = ClientManager::getInstance()->lock();
			for(auto* client: ClientManager::getInstance()->getClients()) {
				if(!client->isConnected()) continue;
				++stats.hubs;
				if(client->isOp()) ++stats.hubs_op;
			}
		}
		stats.downloads_running = static_cast<uint32_t>(DownloadManager::getInstance()->getDownloadCount());
		stats.uploads_running = static_cast<uint32_t>(UploadManager::getInstance()->getUploadCount());
		stats.upload_slots_total = static_cast<uint32_t>(std::max(0, SETTING(SLOTS)));
		stats.upload_slots_used = static_cast<uint32_t>(std::max(0, SETTING(SLOTS) - UploadManager::getInstance()->getFreeSlots()));
		size_t items = 0;
		QueueManager::getInstance()->lockedOperation([&](const QueueItem::StringMap& queue) { items = queue.size(); });
		stats.queue_items = static_cast<uint32_t>(std::min<size_t>(items, UINT32_MAX));
		memcpy(out, &stats, stats.size);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::httpGet(dcapi2_session* s, const dcapi2_http_request* request, dcapi2_id* id) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HTTP, manager, false)) return st;
		if(!request || !id || request->size < offsetof(dcapi2_http_request, user) + sizeof(void*) || !request->done) return DCAPI2_E_ARG;
		PluginHttp::Request r;
		if(const auto st = readStr(request->url, 2048, r.url, false)) return st;
		string name;
		if(const auto st = readStr(request->save_path, 128, name, false)) return st;
		if(!name.empty()) {
			if(!PluginHttp::validSaveName(name)) return DCAPI2_E_ARG;
			r.savePath = s->dataDir + name;
		}
		r.session = s;
		r.id = newPluginId(PluginIdKind::Request);
		r.maxBytes = request->max_bytes;
		r.hosts = s->httpHosts;
		r.done = request->done;
		r.user = request->user;
		const auto requestId = r.id;
		if(const auto st = PluginHttp::submit(std::move(r))) return st;
		*id = requestId;
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::httpCancel(dcapi2_session* s, dcapi2_id id) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_HTTP, manager)) return st;
		if(pluginIdKind(id) != PluginIdKind::Request) return DCAPI2_E_STALE;
		const auto result = PluginHttp::cancel(s, id);
		return result == DCAPI2_E_NOTFOUND ? DCAPI2_E_STALE : result;
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- the dcapi2.ui extension -----------------------------------------------------------------------------

dcapi2_status PluginHostApi::menuAdd(dcapi2_session* s, const dcapi2_menu_item* item, dcapi2_id* out) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_UI_MENU, manager)) return st;
		auto* ui = manager->getUiHost();
		if(!ui) return DCAPI2_E_UNSUPPORTED;
		if(!item || !out || item->size < offsetof(dcapi2_menu_item, user) + sizeof(void*) || !item->fn) return DCAPI2_E_ARG;
		if(item->menu < DCAPI2_MENU_PLUGINS || item->menu > DCAPI2_MENU_USER) return DCAPI2_E_ARG;
		string label, icon;
		if(const auto st = readStr(item->label, 64, label)) return st;
		if(label.empty() || label.find_first_of("\r\n\t") != string::npos) return DCAPI2_E_ARG;
		if(const auto st = readStr(item->icon, 128, icon)) return st;
		if(!icon.empty() && !PluginHttp::validSaveName(icon)) return DCAPI2_E_ARG;     // a file name in the install folder

		auto record = std::make_shared<PluginManager::MenuRecord>();
		record->item.id = newPluginId(PluginIdKind::Menu);
		record->item.owner = s->uuid;
		record->item.ownerName = s->name;
		record->item.menu = item->menu;
		record->item.label = label;
		record->item.icon = icon.empty() ? string() : s->installDir + icon;
		record->session = s;
		record->fn = item->fn;
		record->user = item->user;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			const auto state = s->currentState();
			if(state != PluginState::Running && state != PluginState::Starting) return DCAPI2_E_STATE;
			if(s->menus.size() >= MaxMenuItems) return DCAPI2_E_LIMIT;
			{
				std::lock_guard<std::mutex> menusLock(manager->menusMutex);
				manager->menus.emplace(record->item.id, record);
			}
			s->menus.push_back(record->item.id);
		}
		*out = record->item.id;
		ui->pluginsChanged();
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::menuRemove(dcapi2_session* s, dcapi2_id id) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, 0, manager)) return st;
		if(pluginIdKind(id) != PluginIdKind::Menu) return DCAPI2_E_STALE;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			const auto found = std::find(s->menus.begin(), s->menus.end(), id);
			if(found == s->menus.end()) return DCAPI2_E_STALE;
			s->menus.erase(found);
		}
		std::shared_ptr<PluginManager::MenuRecord> record;
		{
			std::lock_guard<std::mutex> lock(manager->menusMutex);
			const auto found = manager->menus.find(id);
			if(found != manager->menus.end()) record = found->second;
		}
		if(record) manager->removeMenuRecord(record, pluginWaitLimit());
		if(auto* ui = manager->getUiHost()) ui->pluginsChanged();
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::notify(dcapi2_session* s, dcapi2_str title, dcapi2_str text) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_UI_NOTIFY, manager, false)) return st;
		auto* ui = manager->getUiHost();
		if(!ui) return DCAPI2_E_UNSUPPORTED;
		string heading, body;
		if(const auto st = readStr(title, 128, heading)) return st;
		if(const auto st = readStr(text, 512, body)) return st;
		if(!s->notifyRate.allow(5, 10000)) return DCAPI2_E_LIMIT;
		ui->notify(s->name + (heading.empty() ? string() : ": " + heading), body);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::playSound(dcapi2_session* s, dcapi2_str file) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_UI_NOTIFY, manager, false)) return st;
		auto* ui = manager->getUiHost();
		if(!ui) return DCAPI2_E_UNSUPPORTED;
		string name;
		if(const auto st = readStr(file, 128, name)) return st;
		if(!PluginHttp::validSaveName(name)) return DCAPI2_E_ARG;      // a file name in the install or data folder
		if(!s->notifyRate.allow(5, 10000)) return DCAPI2_E_LIMIT;
		string path = s->installDir + name;
		if(File::getSize(path) < 0) path = s->dataDir + name;
		if(File::getSize(path) < 0) return DCAPI2_E_NOTFOUND;
		ui->playSound(path);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::logOpen(dcapi2_session* s, dcapi2_str title, dcapi2_id* view) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_UI_VIEW, manager, false)) return st;
		auto* ui = manager->getUiHost();
		if(!ui) return DCAPI2_E_UNSUPPORTED;
		string name;
		if(!view) return DCAPI2_E_ARG;
		if(const auto st = readStr(title, 64, name)) return st;
		if(name.empty()) return DCAPI2_E_ARG;
		const auto id = newPluginId(PluginIdKind::View);
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			if(s->currentState() != PluginState::Running) return DCAPI2_E_STATE;
			if(s->views.size() >= MaxViews) return DCAPI2_E_LIMIT;
			s->views.push_back(id);
		}
		ui->openLog(id, s->uuid, s->name, name);
		*view = id;
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::logAppend(dcapi2_session* s, dcapi2_id view, int32_t severity, dcapi2_str line) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_UI_VIEW, manager, false)) return st;
		auto* ui = manager->getUiHost();
		if(!ui) return DCAPI2_E_UNSUPPORTED;
		if(pluginIdKind(view) != PluginIdKind::View) return DCAPI2_E_STALE;
		string text;
		if(const auto st = readStr(line, 4096, text)) return st;
		if(severity < DCAPI2_SEV_INFO || severity > DCAPI2_SEV_ERROR) return DCAPI2_E_ARG;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			if(std::find(s->views.begin(), s->views.end(), view) == s->views.end()) return DCAPI2_E_STALE;
		}
		if(!s->viewRate.allow(500, 1000)) return DCAPI2_E_LIMIT;
		ui->appendLog(view, severity, text);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

dcapi2_status PluginHostApi::logClose(dcapi2_session* s, dcapi2_id view) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, 0, manager)) return st;
		if(pluginIdKind(view) != PluginIdKind::View) return DCAPI2_E_STALE;
		{
			std::lock_guard<std::mutex> lock(s->ledger);
			const auto found = std::find(s->views.begin(), s->views.end(), view);
			if(found == s->views.end()) return DCAPI2_E_STALE;
			s->views.erase(found);
		}
		if(auto* ui = manager->getUiHost()) ui->closeLog(view);
		return DCAPI2_OK;
	} catch(...) { return DCAPI2_E_FAIL; }
}

// ---- the dcapi2.ui.win32 extension -----------------------------------------------------------------------

void* PluginHostApi::mainWindow(dcapi2_session* s) {
	try {
		PluginManager* manager;
		if(enter(s, DCAPI2_CAP_UI_NATIVE, manager)) return nullptr;
		auto* ui = manager->getUiHost();
		return ui ? ui->nativeMainWindow() : nullptr;
	} catch(...) { return nullptr; }
}

dcapi2_status PluginHostApi::post(dcapi2_session* s, void (*fn)(void*), void* user) {
	try {
		PluginManager* manager;
		if(const auto st = enter(s, DCAPI2_CAP_UI_NATIVE, manager, false)) return st;
		auto* ui = manager->getUiHost();
		if(!ui) return DCAPI2_E_UNSUPPORTED;
		if(!fn) return DCAPI2_E_ARG;
		const bool posted = ui->post([s, fn, user] {
			// On the interface thread, later: only if the plugin still runs (the call is counted so that a stop waits).
			s->inflight.fetch_add(1, std::memory_order_seq_cst);
			if(s->running()) {
				try { fn(user); } catch(...) { }
			}
			s->noteIdle(s->inflight.fetch_sub(1, std::memory_order_seq_cst) == 1);
		});
		return posted ? DCAPI2_OK : DCAPI2_E_STATE;
	} catch(...) { return DCAPI2_E_FAIL; }
}

} // namespace dcpp
