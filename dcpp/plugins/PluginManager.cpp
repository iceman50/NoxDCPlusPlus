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

/** The plugin manager: the list of installed plugins, installing and removing them, and starting and
stopping them. What happens while they run is in PluginDispatch.cpp and PluginHostApi.cpp. */

#include "stdinc.h"
#include <dcpp/plugins/PluginManager.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <thread>

#include <dcpp/core/io/File.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/core/version.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/plugins/PluginHostApi.h>
#include <dcpp/plugins/PluginHttp.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/StringTokenizer.h>

#ifdef _WIN32
# define PLUGIN_LOAD_LIBRARY(filename) ::LoadLibraryExW(File::toNativePath(filename).c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)
# define PLUGIN_FREE_LIBRARY(lib) ::FreeLibrary(static_cast<HMODULE>(lib))
# define PLUGIN_GET_ADDRESS(lib, name) reinterpret_cast<void*>(::GetProcAddress(static_cast<HMODULE>(lib), name))
# define PLUGIN_GET_ERROR() Util::translateError(GetLastError())
#else
# include <dlfcn.h>
# define PLUGIN_LOAD_LIBRARY(filename) ::dlopen((filename).c_str(), RTLD_NOW | RTLD_LOCAL)
# define PLUGIN_FREE_LIBRARY(lib) ::dlclose(lib)
# define PLUGIN_GET_ADDRESS(lib, name) ::dlsym(lib, name)
# define PLUGIN_GET_ERROR() string(::dlerror() ? ::dlerror() : "unknown error")
#endif

namespace dcpp {

namespace fs = std::filesystem;

namespace {

/** Only one install, removal or start at a time. */
struct Changing {
	std::atomic<bool>& busy;
	explicit Changing(std::atomic<bool>& flag) : busy(flag) {
		if(busy.exchange(true)) throw Exception("Another plugin operation is in progress");
	}
	~Changing() { busy = false; }
};

void logPlugins(const string& text, LogMessage::Severity severity = LogMessage::SEV_INFO) {
	try {
		if(auto* log = LogManager::getInstance()) log->message(text, severity, _("Plugins"));
	} catch(...) { }
}

fs::path pathOf(const string& utf8) { return fs::u8path(utf8); }

string pluginsRoot() { return Util::getPath(Util::PATH_USER_LOCAL) + "Plugins2" PATH_SEPARATOR_STR; }

/** The hash of a binary as the registry keeps it: 64 hexadecimal digits in lower case. */
bool hashText(const string& text) {
	return text.size() == 64 && std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

/** The name of the folder of the files of a binary: the start of its hash, so that the same bytes land in the same place. */
string packageFolderName(const string& sha256) { return sha256.substr(0, 24); }

/** Where the files of a plugin are. Worked out from what identifies them, never read from a file: what is in the registry
cannot point the program at another folder (to run a binary from, or to delete), and a profile that moved keeps its plugins. */
string packageFolder(const string& uuid, const string& sha256) {
	return pluginsRoot() + uuid + PATH_SEPARATOR_STR + "pkg" PATH_SEPARATOR_STR + packageFolderName(sha256) + PATH_SEPARATOR_STR;
}

/** A name of a file, not a path: what the registry keeps of where the binary is in its folder. */
bool plainFileName(const string& name) {
	if(name.empty() || name.size() > 200 || name == "." || name == "..") return false;
	return std::none_of(name.begin(), name.end(), [](unsigned char c) { return c < 0x20 || c >= 0x7f || std::strchr("/\\:*?\"<>|", c); });
}

/** No folder of the files of a plugin may be a link, below the folder of the plugins: the files would end up somewhere else.
What is above that folder is the user's own (a profile on a linked or redirected folder works). `folder` starts with `root`. */
void requireNoLinks(const string& root, const string& folder) {
	if(folder.compare(0, root.size(), root) != 0) throw Exception("The plugin folder is outside the plugins folder");
	fs::path part = pathOf(root);
	for(const auto& element: pathOf(folder.substr(root.size()))) {
		if(element.empty() || element == ".") continue;
		if(element == "..") throw Exception("The plugin folder is not valid");
		part /= element;
		std::error_code error;
		const auto status = fs::symlink_status(part, error);
		if(error || !fs::exists(status)) break;        // nothing there yet: nothing to redirect
		if(fs::is_symlink(status)) throw Exception("The plugin folder is a link");
#ifdef _WIN32
		const auto attributes = GetFileAttributesW(part.c_str());
		if(attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) throw Exception("The plugin folder is a reparse point");
#endif
	}
}

template<class F> void bestEffort(F&& f) { try { f(); } catch(...) { } }

/** What identifies a plugin and its manifest: kept so that an update that fails can be undone. */
struct Record {
	string version, name, description, author, website, installDir, path, sha256, ui;
	vector<string> httpHosts, dependencies;
	vector<PluginSettingDecl> settings;
	uint64_t requested = 0, granted = 0;
	bool enabled = true;
};

Record capture(const dcapi2_session& s) {
	return { s.version, s.name, s.description, s.author, s.website, s.installDir, s.path, s.sha256, s.ui,
		s.httpHosts, s.dependencies, s.settings, s.requested, s.granted, s.enabled };
}

void apply(dcapi2_session& s, const Record& r) {
	s.version = r.version; s.name = r.name; s.description = r.description; s.author = r.author; s.website = r.website;
	s.installDir = r.installDir; s.path = r.path; s.sha256 = r.sha256; s.ui = r.ui;
	s.httpHosts = r.httpHosts; s.dependencies = r.dependencies; s.settings = r.settings;
	s.requested = r.requested; s.granted = r.granted; s.enabled = r.enabled;
}

} // namespace

PluginManager::PluginManager() : startedTick(GET_TICK()) { }

PluginManager::~PluginManager() {
	if(!shutdown.load()) bestEffort([&] { unloadPlugins(); });
}

bool PluginManager::stuck() const {
	Lock l(cs);
	const auto inside = [](const unique_ptr<dcapi2_session>& session) {
		return session->queue.stuck() || session->inflight.load() != 0;
	};
	return std::any_of(sessions.begin(), sessions.end(), inside) || std::any_of(retired.begin(), retired.end(), inside);
}

string PluginManager::hostVersion() {
	return versionString;
}

void PluginManager::attach() {
	if(listening.exchange(true)) return;
	if(auto* timers = TimerManager::getInstance()) timers->addListener(this);
	if(auto* clients = ClientManager::getInstance()) clients->addListener(this);
	if(auto* queue = QueueManager::getInstance()) queue->addListener(this);
}

// ---- the list of sessions --------------------------------------------------------------------------------

void PluginManager::publishSnapshot() {
	// cs is held by the caller.
	auto next = std::make_unique<SessionSnapshot>();
	for(const auto& session: sessions) next->list.push_back(session.get());
	for(const auto& session: retired) next->list.push_back(session.get());
	snapshot.store(next.get(), std::memory_order_release);
	snapshots.push_back(std::move(next));      // an old snapshot may still be in use by a reader: never freed
}

void PluginManager::addSession(unique_ptr<dcapi2_session> session) {
	Lock l(cs);
	session->order = static_cast<int>(sessions.size());
	sessions.push_back(std::move(session));
	publishSnapshot();
}

void PluginManager::retireSession(dcapi2_session& session) {
	Lock l(cs);
	auto it = std::find_if(sessions.begin(), sessions.end(), [&](const auto& s) { return s.get() == &session; });
	if(it == sessions.end()) return;
	retired.push_back(std::move(*it));       // late calls from the plugin's own threads must still find the object
	sessions.erase(it);
	int order = 0;
	for(auto& s: sessions) s->order = order++;
	publishSnapshot();
}

dcapi2_session* PluginManager::find(const string& uuid) const {
	Lock l(cs);
	for(const auto& session: sessions) if(session->uuid == uuid) return session.get();
	return nullptr;
}

bool PluginManager::valid(const dcapi2_session* session) const noexcept {
	if(!session) return false;
	const auto* current = snapshot.load(std::memory_order_acquire);
	if(!current) return false;
	return std::find(current->list.begin(), current->list.end(), session) != current->list.end();
}

void PluginManager::setError(dcapi2_session& session, const string& text) {
	Lock l(cs);
	session.lastError = text;
}

vector<string> PluginManager::getPluginList() const {
	Lock l(cs);
	vector<string> list;
	for(const auto& session: sessions) list.push_back(session->uuid);
	return list;
}

PluginInfo PluginManager::getPlugin(const string& uuid) const {
	Lock l(cs);
	PluginInfo info;
	for(const auto& session: sessions) {
		if(session->uuid != uuid) continue;
		info.uuid = session->uuid;
		info.name = session->name;
		info.version = session->version;
		info.description = session->description;
		info.author = session->author;
		info.website = session->website;
		info.path = session->path;
		info.installDir = session->installDir;
		info.sha256 = session->sha256;
		info.ui = session->ui;
		info.requested = session->requested;
		info.granted = session->granted;
		info.settings = session->settings;
		info.httpHosts = session->httpHosts;
		info.dependencies = session->dependencies;
		info.state = session->currentState();
		info.enabled = session->enabled;
		info.restartPending = session->restartPending.load();
		info.error = session->lastError;
		info.eventsDelivered = session->queue.totalDelivered();
		info.eventsDropped = session->queue.totalDropped();
		info.deniedCalls = session->denied.load();
		break;
	}
	return info;
}

bool PluginManager::isRunning(const string& uuid) const {
	if(shutdown) return false;
	auto* session = find(uuid);
	return session && session->running();
}

// ---- the registry file -----------------------------------------------------------------------------------

void PluginManager::initPaths(dcapi2_session& session) const {
	const auto root = pluginsRoot() + session.uuid + PATH_SEPARATOR_STR;
	session.dataDir = root + "data" PATH_SEPARATOR_STR;
	File::ensureDirectory(session.dataDir);
	session.config = std::make_unique<PluginConfigStore>(
		Util::getPath(Util::PATH_USER_CONFIG) + "PluginSettings" PATH_SEPARATOR_STR + session.uuid + ".xml", session.settings);
}

string PluginManager::markerPath(const dcapi2_session& session) const {
	return pluginsRoot() + session.uuid + PATH_SEPARATOR_STR + "loading.marker";
}

bool PluginManager::loadRegistry() {
	const auto file = Util::getPath(Util::PATH_USER_CONFIG) + "Plugins2.xml";
	vector<unique_ptr<dcapi2_session>> loaded;
	// Whether every record could be used. Only then is it known which folders no plugin points to.
	bool whole = true;
	try {
		if(File::getSize(file) < 0) return true;
		SimpleXML xml;
		if(!xml.fromXML(File(file, File::READ, File::OPEN).read())) {
			whole = false;
			Util::keepUnreadable(file, _("it ends too early"));
		}
		if(!xml.findChild("Plugins2")) throw Exception("Plugins2.xml has no Plugins2 element");
		xml.stepIn();
		while(xml.findChild("Plugin")) {
			auto session = std::make_unique<dcapi2_session>();
			session->uuid = canonicalPluginUuid(xml.getChildAttrib("Uuid"));
			session->name = xml.getChildAttrib("Name");
			session->version = xml.getChildAttrib("Version");
			session->author = xml.getChildAttrib("Author");
			session->description = xml.getChildAttrib("Description");
			session->website = xml.getChildAttrib("Website");
			const auto binary = xml.getChildAttrib("Binary");
			session->sha256 = xml.getChildAttrib("Sha256");
			session->ui = xml.getChildAttrib("Ui", "optional");
			session->enabled = xml.getBoolChildAttrib("Enabled");
			session->quarantined = xml.getBoolChildAttrib("Quarantined");
			StringTokenizer<string> granted(xml.getChildAttrib("Granted"), ' ');
			for(const auto& name: granted.getTokens())
				session->granted |= pluginCapabilityBit(name);
			// What the user reads about a plugin has to be what the checks of the manifest let through; the folder is where the hash
			// says it is.
			const bool complete = !session->uuid.empty() && validPluginVersion(session->version) && plainFileName(binary) &&
				hashText(session->sha256) && !session->name.empty() &&
				validPluginLabel(session->name.data(), session->name.size()) && validPluginLabel(session->author.data(), session->author.size()) &&
				validPluginLabel(session->description.data(), session->description.size(), true) &&
				(session->website.empty() || validPluginWebsite(session->website)) &&
				(session->ui == "none" || session->ui == "optional" || session->ui == "required");
			if(!complete) { whole = false; continue; }
			session->installDir = packageFolder(session->uuid, session->sha256);
			session->path = session->installDir + binary;
			if(std::any_of(loaded.begin(), loaded.end(), [&](const auto& other) { return other->uuid == session->uuid; })) { whole = false; continue; }
			loaded.push_back(std::move(session));
		}
		xml.stepOut();
	} catch(const Exception& e) {
		// Never write over a file that could not be read: keep it for the user and start with an empty list.
		const auto moved = pluginMoveAside(file);
		logPlugins("Plugins2.xml could not be read (" + e.getError() + ")" +
			(moved.empty() ? string() : "; it was kept as " + moved), LogMessage::SEV_ERROR);
		loaded.clear();
		whole = false;
	}
	for(auto& session: loaded) addSession(std::move(session));
	return whole;
}

void PluginManager::saveRegistry() {
	try {
		SimpleXML xml;
		xml.addTag("Plugins2");
		xml.addChildAttrib("Version", 1);
		xml.stepIn();
		{
			Lock l(cs);
			for(const auto& session: sessions) {
				if(session->inProcess) continue;
				xml.addTag("Plugin");
				xml.addChildAttrib("Uuid", session->uuid);
				xml.addChildAttrib("Name", session->name);
				xml.addChildAttrib("Version", session->version);
				xml.addChildAttrib("Author", session->author);
				xml.addChildAttrib("Description", session->description);
				xml.addChildAttrib("Website", session->website);
				xml.addChildAttrib("Binary", Util::getFileName(session->path));
				xml.addChildAttrib("Sha256", session->sha256);
				xml.addChildAttrib("Ui", session->ui);
				xml.addChildAttrib("Enabled", session->enabled);
				xml.addChildAttrib("Quarantined", session->quarantined.load());
				string granted;
				for(const auto& name: pluginCapabilityNames(session->granted)) granted += (granted.empty() ? "" : " ") + name;
				xml.addChildAttrib("Granted", granted);
			}
		}
		xml.stepOut();
		File::ensureDirectory(Util::getPath(Util::PATH_USER_CONFIG));
		pluginWriteFileAtomically(Util::getPath(Util::PATH_USER_CONFIG) + "Plugins2.xml", SimpleXML::utf8Header + xml.toXML());
	} catch(const Exception& e) {
		logPlugins("Plugins2.xml could not be saved: " + e.getError(), LogMessage::SEV_ERROR);
	}
}

/** Read the manifest copy in the install folder: what a plugin declares beyond what the registry keeps. */
static void loadManifestInto(dcapi2_session& session) {
	const auto info = PluginPackage::parseManifest(File(session.installDir + "manifest.xml", File::READ, File::OPEN).read(), session.name);
	if(info.uuid != session.uuid) throw Exception("The manifest copy belongs to another plugin");
	session.requested = info.requested;
	session.settings = info.settings;
	session.httpHosts = info.httpHosts;
	session.dependencies = info.dependencies;
	if(session.description.empty()) session.description = info.description;
	if(session.author.empty()) session.author = info.author;
	if(session.website.empty()) session.website = info.website;
	session.granted &= session.requested;      // never more than the manifest asks for
}

void PluginManager::collectGarbage() {
	// Package folders that no plugin points to any more: earlier versions, and plugins that were removed
	// while their library could not be unloaded. A folder is named for a plugin and a hash, so that is what is compared
	// (not paths, which differ in spelling): the folder a registered plugin uses is the one named for its binary.
	std::map<string, string> keep;     // UUID -> name of the folder
	{
		Lock l(cs);
		for(const auto& session: sessions) {
			if(!session->inProcess) keep[session->uuid] = packageFolderName(session->sha256);
		}
	}
	std::error_code error;
	for(const auto& entry: fs::directory_iterator(pathOf(pluginsRoot()), error)) {
		if(!entry.is_directory(error)) continue;
		const auto uuid = entry.path().filename().u8string();
		if(!validPluginUuid(uuid)) continue;             // not a folder of a plugin: not ours to clean
		const auto pkg = entry.path() / "pkg";
		if(!fs::is_directory(pkg, error)) continue;
		const auto wanted = keep.find(uuid);
		for(const auto& version: fs::directory_iterator(pkg, error)) {
			if(wanted != keep.end() && version.path().filename().u8string() == wanted->second) continue;
			std::error_code ignored;
			fs::remove_all(version.path(), ignored);
		}
	}
}

// ---- starting and ending the program ---------------------------------------------------------------------

void PluginManager::loadPlugins(function<void (const string&)> progress) {
	attach();
	// What nothing points to is deleted, so only when the whole list is known.
	if(loadRegistry()) collectGarbage();
	else logPlugins("Not every plugin of the list could be used, so no plugin files were cleaned up", LogMessage::SEV_WARNING);

	vector<dcapi2_session*> toStart;
	{
		Lock l(cs);
		for(auto& session: sessions) {
			try {
				loadManifestInto(*session);
				initPaths(*session);
				session->config->load();
			} catch(const Exception& e) {
				session->lastError = "The plugin's files are damaged: " + e.getError();
				session->state = static_cast<int>(PluginState::Failed);
				logPlugins(session->name + ": " + session->lastError, LogMessage::SEV_ERROR);
				continue;
			}
			if(File::getSize(markerPath(*session)) >= 0) {
				// The program ended while this plugin was loading or had just started.
				bestEffort([&] { File::deleteFile(markerPath(*session)); });
				session->enabled = false;
				session->quarantined = true;
				session->lastError = "The program ended while this plugin was loading, so it was turned off. "
					"Enable it again to retry.";
				session->state = static_cast<int>(PluginState::Quarantined);
				logPlugins(session->name + ": " + session->lastError, LogMessage::SEV_WARNING);
				continue;
			}
			if(session->enabled) toStart.push_back(session.get());
		}
	}
	saveRegistry();
	for(auto* session: toStart) {
		if(progress) progress(session->name);
		try { startSession(*session); }
		catch(const Exception&) { /* startSession has logged why */ }
		catch(const std::exception& e) { logPlugins(session->name + ": " + e.what(), LogMessage::SEV_ERROR); }
	}
}

void PluginManager::unloadPlugins() {
	if(shutdown.exchange(true)) return;
	if(listening.exchange(false)) {
		if(auto* timers = TimerManager::getInstance()) timers->removeListener(this);
		if(auto* clients = ClientManager::getInstance()) clients->removeListener(this);
		if(auto* queue = QueueManager::getInstance()) queue->removeListener(this);
	}
	PluginHttp::stop();

	vector<dcapi2_session*> all;
	{
		Lock l(cs);
		for(auto it = sessions.rbegin(); it != sessions.rend(); ++it) all.push_back(it->get());
	}
	for(auto* session: all) {
		const auto state = session->currentState();
		if(state == PluginState::Running || state == PluginState::Starting) stopSession(*session, "the program is ending");
		bestEffort([&] { if(session->config) session->config->flush(); });
		bestEffort([&] { File::deleteFile(markerPath(*session)); });
	}
	saveRegistry();
}

// ---- starting and stopping one plugin --------------------------------------------------------------------

void PluginManager::startSession(dcapi2_session& session) {
	if(shutdown) throw Exception("The plugin manager is ending");
	const auto current = session.currentState();
	if(current == PluginState::Running || current == PluginState::Starting) return;
	if(session.inProcess) throw Exception("Use startInProcess for in-process plugins");

	auto fail = [&](const string& why) {
		setError(session, why);
		session.state = static_cast<int>(PluginState::Failed);
		session.stopping = false;
		logPlugins(session.name + ": " + why, LogMessage::SEV_ERROR);
		throw Exception(why);
	};

	// Nothing is wrong: the old library is still mapped, so the new version starts with the next run.
	if(session.restartPending) throw Exception("Restart " APPNAME " to finish updating this plugin");
	if(session.queue.stuck() || session.inflight.load() != 0) fail("The plugin did not stop the last time; restart " APPNAME);
	{
		std::lock_guard<std::mutex> lock(session.ledger);
		session.graveyard.clear();           // nothing runs: the subscriptions of the last run can go
	}
	setError(session, string());

	// The binary must be what was approved when it was installed.
	string hash;
	try { hash = PluginPackage::sha256FileHex(session.path); }
	catch(const Exception& e) { fail("The plugin file cannot be read: " + e.getError()); }
	if(hash != session.sha256) fail("The plugin file changed since it was installed; install it again");

	for(const auto& dependency: session.dependencies) {
		if(!isRunning(dependency)) fail("It needs another plugin that is not running: " + dependency);
	}
	if(session.ui == "required" && !uiHost.load()) fail("It needs a user interface, which this program does not have");

	session.stopping = false;
	session.state = static_cast<int>(PluginState::Starting);
	// A marker that survives if the program dies while the plugin loads or is new.
	try {
		File::ensureDirectory(markerPath(session));
		File marker(markerPath(session), File::WRITE, File::CREATE | File::TRUNCATE);
		marker.write(string("loading\n"));
		marker.close();
		session.markerWritten = true;
	} catch(const Exception&) {
		session.markerWritten = false;
	}
	auto clearMarker = [&] {
		bestEffort([&] { File::deleteFile(markerPath(session)); });
		session.markerWritten = false;
	};

	void* module = PLUGIN_LOAD_LIBRARY(session.path);
	if(!module) {
		clearMarker();
		fail("The plugin cannot be loaded: " + PLUGIN_GET_ERROR());
	}
	// A module that ran its initializers stays mapped when it is rejected: it may have started threads.
	auto reject = [&](const string& why) {
		clearMarker();
		mapped.push_back(module);
		fail(why);
	};

	dcapi2_plugin_describe_fn describe = nullptr;
	dcapi2_plugin_start_fn start = nullptr;
	dcapi2_plugin_stop_fn stop = nullptr;
	void* const describeAddress = PLUGIN_GET_ADDRESS(module, "dcapi2_plugin_describe");
	void* const startAddress = PLUGIN_GET_ADDRESS(module, "dcapi2_plugin_start");
	void* const stopAddress = PLUGIN_GET_ADDRESS(module, "dcapi2_plugin_stop");
	static_assert(sizeof(describe) == sizeof(describeAddress), "function pointers are as large as data pointers here");
	memcpy(&describe, &describeAddress, sizeof(describe));
	memcpy(&start, &startAddress, sizeof(start));
	memcpy(&stop, &stopAddress, sizeof(stop));
	if(!describe || !start || !stop) reject("It is not a DCAPI2 plugin (the three dcapi2_plugin_ functions are missing)");

	dcapi2_plugin_desc desc {};
	desc.size = sizeof(desc);
	if(describe(&desc) != DCAPI2_OK) reject("The plugin could not describe itself");
	if(desc.api_major != DCAPI2_MAJOR || desc.api_minor > DCAPI2_MINOR) {
		reject("The plugin was built for DCAPI " + std::to_string(desc.api_major) + "." + std::to_string(desc.api_minor) +
			"; this program offers " + std::to_string(DCAPI2_MAJOR) + "." + std::to_string(DCAPI2_MINOR));
	}
	if(!desc.uuid || canonicalPluginUuid(desc.uuid) != session.uuid) reject("The binary is not the plugin the manifest names (the UUID differs)");
	if(!desc.version || session.version != desc.version) reject("The binary is not the version the manifest names");
	if(desc.capabilities & ~session.requested) reject("The binary asks for more capabilities than its manifest declares");

	session.module = module;
	session.stopFn = stop;
	session.pluginFlags = desc.flags;
	session.infoHostName = APPNAME;
	session.infoHostVersion = hostVersion();
	session.infoPlatform = PluginPackage::hostPlatform();
	session.infoLocale = Util::getIETFLang();
	session.startedAt = GET_TICK();
	session.queue.reopen();
	session.moduleMapped = false;

	logPlugins("Starting " + session.name + " " + session.version);
	const auto status = start(&session, PluginHostApi::table());
	if(status != DCAPI2_OK) {
		session.state = static_cast<int>(PluginState::Stopping);
		revokeAll(session);
		session.queue.close();
		session.queue.join(std::chrono::milliseconds(2000));
		clearMarker();
		mapped.push_back(module);
		session.module = nullptr;
		session.stopFn = nullptr;
		session.moduleMapped = false;
		fail("The plugin did not start (status " + std::to_string(status) + ")");
	}
	{
		std::lock_guard<std::mutex> lock(session.ledger);
		session.state = static_cast<int>(PluginState::Running);
	}
	publishPending(session);
	if(auto* host = uiHost.load()) host->pluginsChanged();
}

void PluginManager::stopSession(dcapi2_session& session, const char* why) {
	// Move to Stopping exactly once.
	for(;;) {
		int expected = session.state.load();
		const auto current = static_cast<PluginState>(expected);
		if(current != PluginState::Running && current != PluginState::Starting) return;
		if(session.state.compare_exchange_weak(expected, static_cast<int>(PluginState::Stopping))) break;
	}
	logPlugins("Stopping " + session.name + " (" + why + ")");
	session.stopping = true;
	revokeAll(session);          // no new callbacks from here on

	// Wait for the callbacks that are running. A plugin stopped from inside one of its own callbacks cannot wait
	// for itself; its library then stays loaded.
	const bool inside = session.queue.onDispatcherThread();
	bool quiet = true;
	if(!inside) {
		session.queue.close();
		quiet = session.waitIdle(std::chrono::milliseconds(5000));
		quiet = session.queue.join(quiet ? std::chrono::milliseconds(2000) : std::chrono::milliseconds(0)) && quiet;
	}
	if(!quiet) {
		logPlugins(session.name + " did not finish its callbacks; it stays loaded and is not asked to stop", LogMessage::SEV_ERROR);
		setError(session, "It did not finish its callbacks in time. Restart " APPNAME " before using it again.");
		session.moduleMapped = session.module != nullptr;
		session.state = static_cast<int>(PluginState::Failed);
		if(auto* host = uiHost.load()) host->pluginsChanged();
		return;
	}

	if(session.inProcessStop) {
		session.inProcessStop(&session);
	} else if(session.stopFn) {
		session.stopFn(&session);
	}
	bestEffort([&] { if(session.config) session.config->flush(); });
	bestEffort([&] { File::deleteFile(markerPath(session)); });
	session.markerWritten = false;

	if(session.module) {
		if(!inside && (session.pluginFlags & DCAPI2_PLUGIN_UNLOAD_SAFE)) {
			PLUGIN_FREE_LIBRARY(session.module);
			session.moduleMapped = false;
		} else {
			mapped.push_back(session.module);
			session.moduleMapped = true;
		}
	}
	session.module = nullptr;
	session.stopFn = nullptr;
	session.state = static_cast<int>(PluginState::Stopped);
	if(auto* host = uiHost.load()) host->pluginsChanged();
}

void PluginManager::revokeAll(dcapi2_session& session) {
	vector<unique_ptr<PluginSub>> subs;
	vector<uint64_t> menuIds, viewIds;
	vector<PluginCommand> owned;
	{
		std::lock_guard<std::mutex> lock(session.ledger);
		subs.swap(session.subs);
		session.pending.clear();
		menuIds.swap(session.menus);
		viewIds.swap(session.views);
		owned.swap(session.commands);
	}
	for(auto& sub: subs) table.remove(sub.get());
	// Not waiting for a callback that is running: the caller waits for all of them together, and not for ever.
	for(auto& sub: subs) if(!sub->interceptor) session.queue.removeSubscription(sub->id, false);
	{
		// Interceptor calls that are running hold pointers to these: keep them until the plugin is quiet.
		std::lock_guard<std::mutex> lock(session.ledger);
		for(auto& sub: subs) session.graveyard.push_back(std::move(sub));
	}
	const auto until = pluginWaitLimit();       // one limit for everything that is waited for here
	for(const auto& command: owned) {
		if(auto record = findCommand(command.name)) {
			if(record->id == command.id) removeCommandRecord(record, until);
		}
	}
	for(const auto id: menuIds) {
		std::shared_ptr<MenuRecord> record;
		{
			std::lock_guard<std::mutex> lock(menusMutex);
			const auto found = menus.find(id);
			if(found != menus.end()) record = found->second;
		}
		if(record) removeMenuRecord(record, until);
	}
	if(auto* host = uiHost.load()) {
		for(const auto id: viewIds) host->closeLog(id);
		if(!menuIds.empty()) host->pluginsChanged();
	}
	PluginHttp::cancelSession(&session);
}

void PluginManager::publishPending(dcapi2_session& session) {
	// Under the plugin's ledger, like every other change of its subscriptions: a stop that begins now finds them.
	std::lock_guard<std::mutex> lock(session.ledger);
	if(session.running()) {
		for(auto* sub: session.pending) {
			table.add(sub);
			replayState(*sub);
		}
	}
	session.pending.clear();
}

// ---- enable, disable, remove, move -----------------------------------------------------------------------

void PluginManager::enablePlugin(const string& uuid) {
	Changing change(changing);
	auto* session = find(uuid);
	if(!session) throw Exception("Unknown plugin");
	{
		Lock l(cs);
		session->enabled = true;
		session->quarantined = false;
	}
	saveRegistry();
	startSession(*session);
}

void PluginManager::disablePlugin(const string& uuid) {
	Changing change(changing);
	auto* session = find(uuid);
	if(!session) return;
	{
		Lock l(cs);
		session->enabled = false;
	}
	stopSession(*session, "turned off by the user");
	saveRegistry();
}

void PluginManager::movePlugin(const string& uuid, int delta) {
	Changing change(changing);
	{
		Lock l(cs);
		auto it = std::find_if(sessions.begin(), sessions.end(), [&](const auto& s) { return s->uuid == uuid; });
		if(it == sessions.end()) return;
		const auto index = static_cast<int64_t>(it - sessions.begin());
		const auto target = index + delta;
		if(target < 0 || target >= static_cast<int64_t>(sessions.size())) return;
		std::swap(*it, sessions[static_cast<size_t>(target)]);
		int order = 0;
		for(auto& session: sessions) session->order = order++;
	}
	saveRegistry();
}

void PluginManager::removePlugin(const string& uuid) {
	Changing change(changing);
	auto* session = find(uuid);
	if(!session) return;
	if(session->inProcess) throw Exception("This plugin is part of the program");
	stopSession(*session, "removed by the user");
	const auto dir = session->installDir;
	const bool stillMapped = session->moduleMapped.load();
	retireSession(*session);
	saveRegistry();
	// Only what is inside the folder of the plugins (the folder is worked out from the plugin, but a deletion is checked anyway).
	if(!stillMapped && !dir.empty() && dir.compare(0, pluginsRoot().size(), pluginsRoot()) == 0) {
		std::error_code ignored;
		fs::remove_all(pathOf(dir), ignored);
	}
	if(auto* host = uiHost.load()) host->pluginsChanged();
}

// ---- installing ------------------------------------------------------------------------------------------

PluginPackageInfo PluginManager::inspect(const string& packagePath) {
	if(shutdown) throw Exception("The plugin manager is ending");
	auto info = PluginPackage::read(packagePath);
	if(auto* session = find(info.uuid)) {
		info.installedVersion = session->version;
		const int order = comparePluginVersions(session->version, info.version);
		if(order > 0) {
			throw Exception(session->name + " " + session->version + " is installed, which is newer than " + info.version +
				". Remove it first to go back.");
		}
		if(order == 0 && session->sha256 == info.sha256) throw Exception(session->name + " " + session->version + " is already installed");
		info.updating = true;
	}
	return info;
}

void PluginManager::install(const PluginPackageInfo& info, uint64_t approved) {
	if(shutdown) throw Exception("The plugin manager is ending");
	Changing change(changing);
	if(!info.contents || !validPluginUuid(info.uuid) || !hashText(info.sha256)) throw Exception("The package was not read");
	const auto granted = approved & info.requested;

	auto* existing = find(info.uuid);
	bool wasRunning = false;
	if(existing) {
		const int order = comparePluginVersions(existing->version, info.version);
		if(order > 0 || (order == 0 && existing->sha256 == info.sha256)) throw Exception("This version is already installed");
		wasRunning = existing->running();
	}

	// The files go to a folder named for the hash of the binary: the same bytes land in the same place.
	const auto folder = packageFolder(info.uuid, info.sha256);
	try {
		requireNoLinks(pluginsRoot(), folder);
		const auto base = pathOf(folder);
		std::error_code ignored;
		fs::remove_all(base, ignored);       // a half-written earlier attempt
		fs::create_directories(base);
		PluginPackage::writeFiles(info, base.u8string());
		File manifest(base.u8string() + PATH_SEPARATOR_STR + "manifest.xml", File::WRITE, File::CREATE | File::TRUNCATE);
		manifest.write(info.manifest);
		manifest.close();
	} catch(const fs::filesystem_error& e) {
		throw Exception(e.what());
	}

	// The new files are in place beside the old ones (a folder of their own); only now does the old version stop,
	// so that a package that cannot be written leaves the plugin as it was.
	if(existing) stopSession(*existing, "being updated");

	Record previous;
	dcapi2_session* session = existing;
	if(!session) {
		auto created = std::make_unique<dcapi2_session>();
		session = created.get();
		session->uuid = info.uuid;
		addSession(std::move(created));
	} else {
		Lock l(cs);
		previous = capture(*session);
	}
	{
		Lock l(cs);
		Record next;
		next.name = info.name;
		next.version = info.version;
		next.description = info.description;
		next.author = info.author;
		next.website = info.website;
		next.installDir = folder;
		next.path = folder + Util::getFileName(info.binary, '/');
		next.sha256 = info.sha256;
		next.ui = info.ui;
		next.httpHosts = info.httpHosts;
		next.dependencies = info.dependencies;
		next.settings = info.settings;
		next.requested = info.requested;
		next.granted = granted;
		next.enabled = true;
		apply(*session, next);
		session->lastError.clear();
		session->quarantined = false;
		session->restartPending = false;
		session->state = static_cast<int>(PluginState::Stopped);
	}
	// What is done when the plugin cannot be started after all: put things back the way they were.
	const auto undo = [&] {
		std::error_code ignored;
		// (The files of the version that was there are in the same folder when the binary is the same.)
		if(!session->moduleMapped && !(existing && previous.installDir == folder)) fs::remove_all(pathOf(folder), ignored);
		if(existing) {
			{
				Lock l(cs);
				apply(*session, previous);
				session->state = static_cast<int>(PluginState::Stopped);
			}
			bestEffort([&] { initPaths(*session); session->config->load(); });
			saveRegistry();
			if(wasRunning) bestEffort([&] { startSession(*session); });
		} else {
			retireSession(*session);
			saveRegistry();
		}
	};

	try {
		initPaths(*session);
		session->config->load();
	} catch(const Exception& e) {
		undo();
		throw Exception("The plugin's folders cannot be created: " + e.getError());
	}
	saveRegistry();

	if(existing && existing->moduleMapped) {
		// The earlier version's library is still in memory: the new one starts with the next run.
		session->restartPending = true;
		logPlugins(session->name + " " + session->version + " is installed and starts after a restart");
		if(auto* host = uiHost.load()) host->pluginsChanged();
		return;
	}

	try {
		startSession(*session);
	} catch(const Exception&) {
		undo();
		throw;
	}
	if(existing && previous.installDir != folder && !previous.installDir.empty()) {
		std::error_code ignored;
		fs::remove_all(pathOf(previous.installDir), ignored);
	}
}

// ---- the settings page -----------------------------------------------------------------------------------

string PluginManager::getSettingText(const string& uuid, const string& key) const {
	auto* session = find(uuid);
	return session && session->config ? session->config->textOf(key) : string();
}

dcapi2_status PluginManager::setSettingText(const string& uuid, const string& key, const string& text) {
	auto* session = find(uuid);
	if(!session || !session->config) return DCAPI2_E_NOTFOUND;
	const auto status = session->config->setFromText(key, text);
	if(status == DCAPI2_OK) {
		session->config->flush();
		notifyConfigChanged(*session, vector<string> { key });
	}
	return status;
}

// ---- in-process plugins ----------------------------------------------------------------------------------

dcapi2_session* PluginManager::startInProcess(const InProcessPlugin& plugin) {
	if(shutdown) throw Exception("The plugin manager is ending");
	attach();
	auto created = std::make_unique<dcapi2_session>();
	auto* session = created.get();
	session->uuid = canonicalPluginUuid(plugin.uuid);
	if(session->uuid.empty()) throw Exception("Invalid UUID");
	session->name = plugin.name;
	session->version = plugin.version;
	session->requested = session->granted = plugin.capabilities;
	session->httpHosts = plugin.httpHosts;
	session->inProcess = true;
	session->infoHostName = APPNAME;
	session->infoHostVersion = hostVersion();
	session->infoPlatform = PluginPackage::hostPlatform();
	session->infoLocale = Util::getIETFLang();
	session->dataDir = pluginsRoot() + session->uuid + PATH_SEPARATOR_STR + "data" PATH_SEPARATOR_STR;
	session->installDir = session->dataDir;
	bestEffort([&] { File::ensureDirectory(session->dataDir); });
	session->config = std::make_unique<PluginConfigStore>(session->dataDir + "settings.xml", vector<PluginSettingDecl>());
	session->config->load();
	session->inProcessStop = plugin.stop;
	{
		Lock l(cs);
		if(std::any_of(sessions.begin(), sessions.end(), [&](const auto& s) { return s->uuid == session->uuid; }))
			throw Exception("A plugin with this UUID exists");
	}
	session->state = static_cast<int>(PluginState::Starting);
	addSession(std::move(created));
	dcapi2_status status = DCAPI2_E_FAIL;
	try { status = plugin.start ? plugin.start(session, PluginHostApi::table()) : DCAPI2_OK; }
	catch(...) { status = DCAPI2_E_FAIL; }
	if(status != DCAPI2_OK) {
		session->state = static_cast<int>(PluginState::Stopping);
		revokeAll(*session);
		session->state = static_cast<int>(PluginState::Failed);
		retireSession(*session);
		throw Exception("The in-process plugin did not start");
	}
	{
		std::lock_guard<std::mutex> lock(session->ledger);
		session->state = static_cast<int>(PluginState::Running);
	}
	publishPending(*session);
	return session;
}

void PluginManager::stopInProcess(dcapi2_session* session) {
	if(!valid(session)) return;
	stopSession(*session, "stopped by its owner");
	retireSession(*session);
}

} // namespace dcpp
