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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_MANAGER_H
#define DCPLUSPLUS_DCPP_PLUGIN_MANAGER_H

#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <dcpp/forward.h>
#include <dcpp/core/Singleton.h>
#include <dcpp/core/thread/CriticalSection.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/hub/ClientManagerListener.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/plugins/PluginEvents.h>
#include <dcpp/plugins/PluginIds.h>
#include <dcpp/plugins/PluginPackage.h>
#include <dcpp/plugins/PluginSession.h>
#include <dcpp/plugins/PluginUi.h>
#include <dcpp/queue/QueueManagerListener.h>
#include <dcpp/user/CID.h>
#include <dcpp/user/HintedUser.h>

namespace dcpp {

using std::function;
using std::map;
using std::string;
using std::unique_ptr;
using std::vector;

/** What the interfaces show about an installed plugin. */
struct PluginInfo {
	string uuid, name, version, description, author, website;
	string path, installDir, sha256, ui;
	uint64_t requested = 0, granted = 0;
	vector<PluginSettingDecl> settings;
	vector<string> httpHosts, dependencies;
	PluginState state = PluginState::Stopped;
	bool enabled = true;           // wanted at the next start
	bool restartPending = false;   // an update takes effect after a restart
	string error;                  // why it is not running
	uint64_t eventsDelivered = 0, eventsDropped = 0, deniedCalls = 0;
};

/** A plugin that lives inside the program, started through the same table a library gets: tests and
extensions of the program itself use it. */
struct InProcessPlugin {
	string uuid = "{00000000-0000-4000-8000-000000000001}";
	string name = "In-process plugin";
	string version = "1.0.0";
	uint64_t capabilities = 0;
	vector<string> httpHosts;
	function<dcapi2_status(dcapi2_session*, const dcapi2_host*)> start;
	function<void(dcapi2_session*)> stop;
};

/** What the interceptors decided about a protocol line or datagram. */
struct PluginNetVerdict {
	enum Action { Pass, Consume, Replace } action = Pass;
	string data;                   // Replace: the bytes to use instead
	bool consumed() const noexcept { return action == Consume; }
	bool replaced() const noexcept { return action == Replace; }
};

class PluginHostApi;

/** How long the host waits for plugin code that is running to return when something is taken away from it. */
inline std::chrono::steady_clock::time_point pluginWaitLimit() {
	return std::chrono::steady_clock::now() + std::chrono::seconds(5);
}

/** While one of these lives on a thread, interceptors are not called for what that thread sends: what a plugin
sends through the API does not go through the interceptors (its own or another plugin's). Observers still see it. */
class PluginSuppress {
public:
	PluginSuppress() noexcept;
	~PluginSuppress();
	PluginSuppress(const PluginSuppress&) = delete;
	PluginSuppress& operator=(const PluginSuppress&) = delete;
	static bool active() noexcept;
};

class PluginManager : public Singleton<PluginManager>, private TimerManagerListener,
	private ClientManagerListener, private QueueManagerListener
{
public:
	PluginManager();
	~PluginManager();

	// ---- start and end of the program -----------------------------------------------------------------

	/** Read the list of plugins and start the enabled ones. */
	void loadPlugins(function<void (const string&)> progress);
	/** Stop every plugin and save. */
	void unloadPlugins();

	// ---- the list of plugins, for the interfaces ----------------------------------------------------

	vector<string> getPluginList() const;            // UUIDs, in the order they are called
	PluginInfo getPlugin(const string& uuid) const;  // empty uuid in the result when unknown
	bool isRunning(const string& uuid) const;

	/** Read a package and tell what installing it would do. Runs no plugin code. Throws Exception. */
	PluginPackageInfo inspect(const string& packagePath);
	/** Install what inspect() returned, with the capabilities the user approved, and start it. Throws Exception.
	If the plugin cannot start, the installation is undone (an update goes back to the earlier version). */
	void install(const PluginPackageInfo& info, uint64_t approvedCapabilities);
	void enablePlugin(const string& uuid);           // throws Exception if it cannot start
	void disablePlugin(const string& uuid);          // stops it now
	void removePlugin(const string& uuid);           // stops it and deletes its files (its settings stay)
	void movePlugin(const string& uuid, int delta);

	/** The settings page: the value of a setting as text, and setting one from text. */
	string getSettingText(const string& uuid, const string& key) const;
	dcapi2_status setSettingText(const string& uuid, const string& key, const string& text);

	/** Start a plugin that is part of the program. Throws Exception. */
	dcapi2_session* startInProcess(const InProcessPlugin& plugin);
	void stopInProcess(dcapi2_session* session);

	// ---- the user interface ---------------------------------------------------------------------------

	void setUiHost(PluginUiHost* host);
	PluginUiHost* getUiHost() const { return uiHost.load(); }
	/** The interface is up (the main window exists). Plugins that subscribe to ui.ready get told, also later. */
	void uiReady();
	vector<PluginMenuItem> menuItems(int menu) const;
	/** The user chose a menu item. Runs the plugin's callback on the calling (interface) thread. */
	bool activateMenuItem(uint64_t id, uint64_t hub, uint64_t user);

	struct CommandInfo { string name, help, owner; };
	vector<CommandInfo> commandList() const;
	/** Chat commands: true if a plugin handled the line (which starts with a slash). */
	bool onChatCommand(Client* client, const string& line);
	bool onChatCommandPM(const HintedUser& user, const string& line);

	// ---- events from the program ------------------------------------------------------------------------
	// Each is cheap when nobody listens: one atomic load. Callbacks of plugins run only inside the interceptor
	// chains (chat, decorate, hubLine, peerLine, udp, pmOut). The caller holds no lock of the hubs and users for them;
	// but a line the program sends (hubLine and peerLine with out set) can be sent by code that holds the list of hubs
	// (ClientManager), so an interceptor of those must not wait for another thread.

	bool wants(int32_t event) const noexcept { return table.wants(event); }

	/** chat.in, chat.out, pm.in: interceptors may change the text or consume the message. True if consumed. */
	bool chat(int32_t event, const Client* hub, const OnlineUser* user, string& text, uint32_t flags = 0);
	/** pm.in or pm.out when the other user is known only by CID and hub (the caller holds no lock). True if consumed. */
	bool pm(int32_t event, const HintedUser& user, string& text, uint32_t flags = 0);
	/** Let interceptors of chat.decorate style a message (plain text of the tagger; the tagger is changed). */
	void decorate(Tagger& tagger, const OnlineUser* from, bool system = false);
	/** Lines to and from a hub. For NMDC the bytes are in the hub's charset. */
	PluginNetVerdict hubLine(Client& hub, bool out, const char* data, size_t length, bool binary = false);
	/** Lines to and from a peer. */
	PluginNetVerdict peerLine(UserConnection& connection, bool out, const char* data, size_t length);
	/** UDP datagrams. */
	PluginNetVerdict udp(bool out, const string& ip, const string& port, const string& data);
	void userOnline(OnlineUser* user);
	void userOffline(OnlineUser* user);

	// ---- looking things up by the IDs plugins use -------------------------------------------------------

	/** The ID plugins use for a user on a hub (assigned when first needed). */
	uint64_t userId(const OnlineUser& user);
	/** The same for an interface that knows a user by CID and hub address (0 if the user is not on that hub). */
	uint64_t userIdOf(const CID& cid, const string& hubUrl);
	static uint64_t hubId(const Client& hub) noexcept;
	static uint64_t peerId(const UserConnection& connection) noexcept;
	/** The user of an ID, as the CID and the URL of the hub; false if the user is gone. */
	bool findUser(uint64_t id, CID& cid, string& hubUrl) const { return resolveUser(id, cid, hubUrl); }

	static string hostVersion();
	/** Listen to the timers, hubs and queue (done by loadPlugins; tests that start in-process plugins call it too). */
	void attach();

	/** Whether a plugin may still be inside one of its callbacks, after the plugins were stopped (it did not return in time).
	Such code can call the manager, and return into the records of its plugin, at any moment: while this is true the manager
	must not be deleted. */
	bool stuck() const;

	/** Stop dispatching (the program is ending). Public so that tests can pretend. */
	std::atomic<bool> shutdown { false };

private:
	friend class PluginHostApi;

	struct CommandRecord {
		uint64_t id = 0;
		string name, help;
		dcapi2_session* session = nullptr;
		dcapi2_command_fn fn = nullptr;
		void* user = nullptr;
		std::atomic<int> running { 0 };      // calls of fn in progress
		std::atomic<bool> removed { false };
	};
	struct MenuRecord {
		PluginMenuItem item;
		dcapi2_session* session = nullptr;
		dcapi2_menu_fn fn = nullptr;
		void* user = nullptr;
		std::atomic<int> running { 0 };
		std::atomic<bool> removed { false };
	};
	struct UserKey { CID cid; string hub; };
	struct SessionSnapshot { vector<const dcapi2_session*> list; };

	// lifecycle (PluginManager.cpp)
	dcapi2_session* find(const string& uuid) const;
	/** A pointer a plugin passed in names a session of this manager (lock free; sessions are never freed). */
	bool valid(const dcapi2_session* session) const noexcept;
	void publishSnapshot();
	void startSession(dcapi2_session& session);
	void stopSession(dcapi2_session& session, const char* why);
	void revokeAll(dcapi2_session& session);
	void publishPending(dcapi2_session& session);
	/** Read the list of plugins. False if it could not be read in full (a record that is unusable, or the file itself). */
	bool loadRegistry();
	void saveRegistry();
	string markerPath(const dcapi2_session& session) const;
	void initPaths(dcapi2_session& session) const;
	void collectGarbage();
	void setError(dcapi2_session& session, const string& text);
	void addSession(unique_ptr<dcapi2_session> session);
	void retireSession(dcapi2_session& session);

	// the dispatcher (PluginDispatch.cpp)
	bool chatEvent(int32_t event, uint64_t hub, uint64_t user, const string& nick, string& text, uint32_t flags);
	PluginNetVerdict netEvent(int32_t event, dcapi2_net_event& base, const string& ip, const string& encoding,
		const char* data, size_t length, bool nmdc);
	void replayState(PluginSub& sub);
	void on(TimerManagerListener::Second, uint64_t ticks) noexcept override;
	void on(TimerManagerListener::Minute, uint64_t ticks) noexcept override;
	void on(ClientManagerListener::ClientConnected, Client* client) noexcept override;
	void on(ClientManagerListener::ClientDisconnected, Client* client) noexcept override;
	void on(QueueManagerListener::Added, QueueItem* item) noexcept override;
	void on(QueueManagerListener::Moved, QueueItem* item, const string& source) noexcept override;
	void on(QueueManagerListener::Removed, QueueItem* item) noexcept override;
	void on(QueueManagerListener::Finished, QueueItem* item, const string& dir, int64_t speed) noexcept override;
	void housekeeping(uint64_t tick);
	void notifyConfigChanged(dcapi2_session& session, const vector<string>& keys);

	// what plugins registered
	std::shared_ptr<CommandRecord> findCommand(const string& name) const;
	bool runCommand(const string& line, uint64_t hub, uint64_t user);
	/** Take a command or menu item away and wait, until the given time, for calls of it that are running. */
	void removeCommandRecord(const std::shared_ptr<CommandRecord>& record, std::chrono::steady_clock::time_point until);
	void removeMenuRecord(const std::shared_ptr<MenuRecord>& record, std::chrono::steady_clock::time_point until);
	bool resolveUser(uint64_t id, CID& cid, string& hub) const;
	void forgetUser(const OnlineUser& user);

	vector<unique_ptr<dcapi2_session>> sessions;     // in call order
	vector<unique_ptr<dcapi2_session>> retired;      // removed from the list; kept so late calls stay safe
	vector<unique_ptr<const SessionSnapshot>> snapshots;   // every snapshot ever published: a reader may still use an old one
	std::atomic<const SessionSnapshot*> snapshot { nullptr };
	vector<void*> mapped;                            // modules that stay loaded until the program ends
	mutable CriticalSection cs;
	std::atomic<bool> changing { false };
	std::atomic<PluginUiHost*> uiHost { nullptr };
	std::atomic<bool> uiIsReady { false };
	uint32_t uiNativeFlags = 0;
	PluginEventTable table;

	mutable std::mutex commandsMutex;
	std::map<string, std::shared_ptr<CommandRecord>> commands;
	mutable std::mutex menusMutex;
	std::map<uint64_t, std::shared_ptr<MenuRecord>> menus;
	mutable std::mutex usersMutex;
	std::unordered_map<uint64_t, UserKey> usersById;
	std::unordered_map<const OnlineUser*, uint64_t> usersByPointer;
	std::atomic<size_t> userIdCount { 0 };    // entries in the two maps, so that nothing is locked when there are none

	std::atomic<uint64_t> seconds { 0 };
	std::atomic<bool> listening { false };
	const uint64_t startedTick;
};

} // namespace dcpp

#endif // !defined(DCPLUSPLUS_DCPP_PLUGIN_MANAGER_H)
