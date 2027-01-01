// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
//
// The DCAPI2 host: the layout of the C structs that cross the boundary, what a plugin may call, how events reach
// observers and interceptors, and the limits that keep a plugin from hurting the program. The plugins here are
// in-process (PluginProbe): they get the same host table a plugin library gets.

#include "testbase.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <functional>
#include <future>
#include <mutex>
#include <thread>

#include <dcpp/core/io/File.h>
#include <dcpp/core/io/FsPath.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/plugins/PluginHttp.h>
#include <dcpp/plugins/PluginLogs.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/PluginSession.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include "pluginprobe.h"
#include "pluginui.h"

using namespace dcpp;
namespace fs = std::filesystem;

// ---- the layout of what crosses the boundary: a change here breaks every plugin ---------------------------------

static_assert(sizeof(void*) == 8, "DCAPI2 is for 64-bit targets");
static_assert(sizeof(dcapi2_str) == 16 && offsetof(dcapi2_str, len) == 8, "dcapi2_str");
static_assert(sizeof(dcapi2_bytes) == 16 && offsetof(dcapi2_bytes, len) == 8, "dcapi2_bytes");

static_assert(sizeof(dcapi2_chat_event) == 56 && offsetof(dcapi2_chat_event, flags) == 4 &&
	offsetof(dcapi2_chat_event, hub) == 8 && offsetof(dcapi2_chat_event, user) == 16 &&
	offsetof(dcapi2_chat_event, nick) == 24 && offsetof(dcapi2_chat_event, text) == 40, "dcapi2_chat_event");
static_assert(sizeof(dcapi2_decorate_event) == 56 && offsetof(dcapi2_decorate_event, text) == 40, "dcapi2_decorate_event");
static_assert(sizeof(dcapi2_net_event) == 96 && offsetof(dcapi2_net_event, flags) == 4 &&
	offsetof(dcapi2_net_event, channel) == 8 && offsetof(dcapi2_net_event, protocol) == 12 &&
	offsetof(dcapi2_net_event, hub) == 16 && offsetof(dcapi2_net_event, peer) == 24 &&
	offsetof(dcapi2_net_event, port) == 32 && offsetof(dcapi2_net_event, original_len) == 40 &&
	offsetof(dcapi2_net_event, ip) == 48 && offsetof(dcapi2_net_event, encoding) == 64 &&
	offsetof(dcapi2_net_event, payload) == 80, "dcapi2_net_event");
static_assert(sizeof(dcapi2_hub_info) == 96 && offsetof(dcapi2_hub_info, id) == 8 &&
	offsetof(dcapi2_hub_info, protocol) == 16 && offsetof(dcapi2_hub_info, users) == 24 &&
	offsetof(dcapi2_hub_info, url) == 32 && offsetof(dcapi2_hub_info, nick) == 80, "dcapi2_hub_info");
static_assert(sizeof(dcapi2_user_info) == 96 && offsetof(dcapi2_user_info, id) == 8 &&
	offsetof(dcapi2_user_info, hub) == 16 && offsetof(dcapi2_user_info, sid) == 28 &&
	offsetof(dcapi2_user_info, nick) == 32 && offsetof(dcapi2_user_info, ip) == 80, "dcapi2_user_info");
static_assert(sizeof(dcapi2_peer_info) == 48 && offsetof(dcapi2_peer_info, user) == 16 &&
	offsetof(dcapi2_peer_info, ip) == 32, "dcapi2_peer_info");
static_assert(sizeof(dcapi2_queue_info) == 96 && offsetof(dcapi2_queue_info, file_size) == 8 &&
	offsetof(dcapi2_queue_info, priority) == 24 && offsetof(dcapi2_queue_info, target) == 32 &&
	offsetof(dcapi2_queue_info, source) == 80, "dcapi2_queue_info");
static_assert(sizeof(dcapi2_timer_event) == 24 && offsetof(dcapi2_timer_event, utc) == 16, "dcapi2_timer_event");
static_assert(sizeof(dcapi2_ui_event) == 8, "dcapi2_ui_event");
static_assert(sizeof(dcapi2_config_event) == 24 && offsetof(dcapi2_config_event, key) == 8, "dcapi2_config_event");
static_assert(sizeof(dcapi2_dropped_event) == 24 && offsetof(dcapi2_dropped_event, total) == 16, "dcapi2_dropped_event");
static_assert(sizeof(dcapi2_intercept_ctx) == 48 && offsetof(dcapi2_intercept_ctx, set_text) == 8 &&
	offsetof(dcapi2_intercept_ctx, replace_range) == 40, "dcapi2_intercept_ctx");
static_assert(sizeof(dcapi2_observe_opts) == 16 && offsetof(dcapi2_observe_opts, max_payload) == 8, "dcapi2_observe_opts");
static_assert(sizeof(dcapi2_command_ctx) == 56 && offsetof(dcapi2_command_ctx, name) == 24 &&
	offsetof(dcapi2_command_ctx, args) == 40, "dcapi2_command_ctx");
static_assert(sizeof(dcapi2_host_info) == 112 && offsetof(dcapi2_host_info, host_name) == 16 &&
	offsetof(dcapi2_host_info, data_dir) == 96, "dcapi2_host_info");
static_assert(sizeof(dcapi2_core_stats) == 96 && offsetof(dcapi2_core_stats, uptime_s) == 8 &&
	offsetof(dcapi2_core_stats, hubs) == 64 && offsetof(dcapi2_core_stats, reserved2) == 92, "dcapi2_core_stats");
static_assert(sizeof(dcapi2_http_result) == 56 && offsetof(dcapi2_http_result, total) == 16 &&
	offsetof(dcapi2_http_result, message) == 24 && offsetof(dcapi2_http_result, body) == 40, "dcapi2_http_result");
static_assert(sizeof(dcapi2_http_request) == 64 && offsetof(dcapi2_http_request, url) == 8 &&
	offsetof(dcapi2_http_request, max_bytes) == 40 && offsetof(dcapi2_http_request, done) == 48 &&
	offsetof(dcapi2_http_request, user) == 56, "dcapi2_http_request");
static_assert(sizeof(dcapi2_menu_ctx) == 32 && offsetof(dcapi2_menu_ctx, item) == 8, "dcapi2_menu_ctx");
static_assert(sizeof(dcapi2_menu_item) == 56 && offsetof(dcapi2_menu_item, label) == 8 &&
	offsetof(dcapi2_menu_item, fn) == 40 && offsetof(dcapi2_menu_item, user) == 48, "dcapi2_menu_item");
static_assert(sizeof(dcapi2_ui) == 64 && offsetof(dcapi2_ui, menu_add) == 8, "dcapi2_ui");
static_assert(sizeof(dcapi2_ui_win32) == 24 && offsetof(dcapi2_ui_win32, main_window) == 8, "dcapi2_ui_win32");
static_assert(sizeof(dcapi2_plugin_desc) == 48 && offsetof(dcapi2_plugin_desc, capabilities) == 16 &&
	offsetof(dcapi2_plugin_desc, uuid) == 24 && offsetof(dcapi2_plugin_desc, version) == 40, "dcapi2_plugin_desc");
static_assert(sizeof(dcapi2_host) == 16 + 41 * 8 && offsetof(dcapi2_host, host_info) == 16, "dcapi2_host");

static_assert(DCAPI2_MAJOR == 2 && DCAPI2_MINOR == 0, "the API version");
static_assert(DCAPI2_OK == 0 && DCAPI2_E_FAIL == -1 && DCAPI2_E_ARG == -2 && DCAPI2_E_DENIED == -3 &&
	DCAPI2_E_STALE == -4 && DCAPI2_E_BUFFER == -5 && DCAPI2_E_LIMIT == -6 && DCAPI2_E_NOTFOUND == -7 &&
	DCAPI2_E_UNSUPPORTED == -8 && DCAPI2_E_STATE == -9 && DCAPI2_E_EXISTS == -10 && DCAPI2_E_TYPE == -11,
	"status codes");
static_assert(DCAPI2_EV_CHAT_IN == 1 && DCAPI2_EV_PM_OUT == 4 && DCAPI2_EV_CHAT_DECORATE == 5 &&
	DCAPI2_EV_NET_HUB_IN == 6 && DCAPI2_EV_NET_UDP_OUT == 11 && DCAPI2_EV_HUB_ONLINE == 12 &&
	DCAPI2_EV_USER_OFFLINE == 15 && DCAPI2_EV_QUEUE_ADDED == 16 && DCAPI2_EV_QUEUE_FINISHED == 19 &&
	DCAPI2_EV_TIMER_SECOND == 20 && DCAPI2_EV_UI_READY == 22 && DCAPI2_EV_CONFIG_CHANGED == 23 &&
	DCAPI2_EV_DROPPED == 24 && DCAPI2_EV_COUNT == 25, "event numbers");
static_assert(DCAPI2_CAP_CHAT_READ == 1ull && DCAPI2_CAP_NET_TAP == 8ull && DCAPI2_CAP_HTTP == (1ull << 11) &&
	DCAPI2_CAP_UI_NATIVE == (1ull << 16), "capability bits");

namespace {

string textOf(const dcapi2_str& s) { return string(s.data ? s.data : "", s.len); }
string textOf(const dcapi2_bytes& b) { return string(reinterpret_cast<const char*>(b.data), b.len); }
dcapi2_str str(const string& s) { return PluginProbe::str(s); }
dcapi2_str str(const char* s) { return PluginProbe::str(s); }
dcapi2_bytes bytes(const string& s) { return PluginProbe::bytes(s); }

string uuidOf(size_t n) {
	char buffer[64];
	snprintf(buffer, sizeof(buffer), "{7a1d9d7e-6a3e-4c6f-9d63-2f2a1c1f%04x}", static_cast<unsigned>(n));
	return buffer;
}

/** What an observer of chat events saw. */
struct ChatSeen {
	struct Item { int32_t event; uint32_t flags; uint64_t hub, user; string nick, text; std::thread::id thread; };
	std::mutex mutex;
	std::condition_variable changed;
	vector<Item> items;

	static void observe(dcapi2_session*, void* user, int32_t event, const void* payload) {
		auto* self = static_cast<ChatSeen*>(user);
		const auto* ev = static_cast<const dcapi2_chat_event*>(payload);
		std::lock_guard<std::mutex> lock(self->mutex);
		self->items.push_back({ event, ev->flags, ev->hub, ev->user, textOf(ev->nick), textOf(ev->text), std::this_thread::get_id() });
		self->changed.notify_all();
	}
	bool wait(size_t count, std::chrono::milliseconds timeout = std::chrono::seconds(10)) {
		std::unique_lock<std::mutex> lock(mutex);
		return changed.wait_for(lock, timeout, [&] { return items.size() >= count; });
	}
	vector<Item> copy() {
		std::lock_guard<std::mutex> lock(mutex);
		return items;
	}
};

/** What an observer of network events saw. */
struct NetSeen {
	struct Item { int32_t event; uint32_t flags; int32_t channel, protocol; uint32_t port; uint64_t originalLength; string ip, encoding, payload; };
	std::mutex mutex;
	std::condition_variable changed;
	vector<Item> items;

	static void observe(dcapi2_session*, void* user, int32_t event, const void* payload) {
		auto* self = static_cast<NetSeen*>(user);
		const auto* ev = static_cast<const dcapi2_net_event*>(payload);
		std::lock_guard<std::mutex> lock(self->mutex);
		self->items.push_back({ event, ev->flags, ev->channel, ev->protocol, ev->port, ev->original_len, textOf(ev->ip),
			textOf(ev->encoding), textOf(ev->payload) });
		self->changed.notify_all();
	}
	bool wait(size_t count, std::chrono::milliseconds timeout = std::chrono::seconds(10)) {
		std::unique_lock<std::mutex> lock(mutex);
		return changed.wait_for(lock, timeout, [&] { return items.size() >= count; });
	}
	vector<Item> copy() {
		std::lock_guard<std::mutex> lock(mutex);
		return items;
	}
};

/** An interceptor that does what the test says and counts its calls. */
template<class Event>
struct Interceptor {
	std::atomic<int> calls { 0 };
	std::function<int32_t(const Event&, dcapi2_intercept_ctx*)> decide;

	static int32_t call(dcapi2_session*, void* user, int32_t, const void* payload, dcapi2_intercept_ctx* ctx) {
		auto* self = static_cast<Interceptor*>(user);
		++self->calls;
		return self->decide ? self->decide(*static_cast<const Event*>(payload), ctx) : DCAPI2_PASS;
	}
};
using ChatInterceptor = Interceptor<dcapi2_chat_event>;
using NetInterceptor = Interceptor<dcapi2_net_event>;
using DecorateInterceptor = Interceptor<dcapi2_decorate_event>;

class Dcapi2Test : public testing::Test {
protected:
	void SetUp() override {
		directory = fs::temp_directory_path() / ("dcapi2-api-" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		fs::create_directories(directory);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = fromFsPath(directory) + "/";
		paths[Util::PATH_NOTEPAD] = fromFsPath(directory) + "/Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		LogManager::newInstance();
		TimerManager::newInstance();
		SearchManager::newInstance();
		ClientManager::newInstance();
		QueueManager::newInstance();
		PluginManager::newInstance();
		manager = PluginManager::getInstance();
	}

	void TearDown() override {
		probes.clear();                       // each probe stops its plugin
		manager->setUiHost(nullptr);
		PluginManager::deleteInstance();
		QueueManager::deleteInstance();
		ClientManager::deleteInstance();
		SearchManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		std::error_code ignored;
		fs::remove_all(directory, ignored);
	}

	/** Start a plugin with these capabilities; the probe lives until the end of the test. */
	PluginProbe& start(uint64_t capabilities,
		std::function<dcapi2_status(dcapi2_session*, const dcapi2_host*)> onStart = nullptr,
		std::vector<string> httpHosts = {})
	{
		probes.push_back(std::make_unique<PluginProbe>(capabilities, uuidOf(probes.size() + 1), std::move(httpHosts)));
		probes.back()->start(std::move(onStart));
		return *probes.back();
	}

	dcapi2_id observe(PluginProbe& probe, int32_t event, dcapi2_observer_fn fn, void* user, const dcapi2_observe_opts* opts = nullptr) {
		dcapi2_id id = 0;
		EXPECT_EQ(DCAPI2_OK, probe.host->observe(probe.session, event, opts, fn, user, &id));
		return id;
	}
	dcapi2_id intercept(PluginProbe& probe, int32_t event, dcapi2_intercept_fn fn, void* user) {
		dcapi2_id id = 0;
		EXPECT_EQ(DCAPI2_OK, probe.host->intercept(probe.session, event, fn, user, &id));
		return id;
	}

	PluginInfo info(PluginProbe& probe) { return manager->getPlugin(probe.uuid); }

	fs::path directory;
	PluginManager* manager = nullptr;
	vector<std::unique_ptr<PluginProbe>> probes;
	FakeUi ui;
};

} // namespace

// ---- names, numbers and tables -----------------------------------------------------------------------------------

TEST(Dcapi2Tables, CapabilityNamesMatchTheBitsOfTheHeader) {
	size_t count = 0;
	const auto* table = pluginCapabilities(count);
	ASSERT_EQ(17u, count);
	uint64_t all = 0;
	std::set<string> names;
	for(size_t i = 0; i < count; ++i) {
		EXPECT_EQ(1ull << i, table[i].bit) << table[i].name;
		EXPECT_TRUE(names.insert(table[i].name).second) << "name used twice: " << table[i].name;
		EXPECT_EQ(table[i].bit, pluginCapabilityBit(table[i].name));
		EXPECT_NE(string(), string(table[i].description));
		all |= table[i].bit;
	}
	EXPECT_EQ(all, pluginAllCapabilities());
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ, pluginCapabilityBit("chat.read"));
	EXPECT_EQ(DCAPI2_CAP_NET_TAP_CREDENTIALS, pluginCapabilityBit("net.tap.credentials"));
	EXPECT_EQ(DCAPI2_CAP_UI_NATIVE, pluginCapabilityBit("ui.native"));
	EXPECT_EQ(0u, pluginCapabilityBit("chat.READ"));
	EXPECT_EQ(0u, pluginCapabilityBit(""));
	EXPECT_EQ(0u, pluginCapabilityBit("filesystem"));
	const auto list = pluginCapabilityNames(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_HTTP);
	ASSERT_EQ(2u, list.size());
	EXPECT_EQ("chat.read", list[0]);
	EXPECT_EQ("http", list[1]);
}

TEST(Dcapi2Tables, EveryEventHasANameAndTheRightCapability) {
	for(int32_t event = 1; event < DCAPI2_EV_COUNT; ++event) {
		const auto* info = pluginEventInfo(event);
		ASSERT_NE(nullptr, info) << event;
		EXPECT_NE(string(), string(info->name)) << event;
	}
	EXPECT_EQ(nullptr, pluginEventInfo(0));
	EXPECT_EQ(nullptr, pluginEventInfo(DCAPI2_EV_COUNT));
	EXPECT_EQ(nullptr, pluginEventInfo(-1));
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ, pluginEventInfo(DCAPI2_EV_CHAT_IN)->observeCapability);
	EXPECT_EQ(DCAPI2_CAP_CHAT_INTERCEPT, pluginEventInfo(DCAPI2_EV_CHAT_IN)->interceptCapability);
	EXPECT_EQ(DCAPI2_CAP_NET_TAP, pluginEventInfo(DCAPI2_EV_NET_HUB_IN)->observeCapability);
	EXPECT_EQ(DCAPI2_CAP_NET_INTERCEPT, pluginEventInfo(DCAPI2_EV_NET_UDP_OUT)->interceptCapability);
	EXPECT_EQ(0u, pluginEventInfo(DCAPI2_EV_HUB_ONLINE)->interceptCapability);
	EXPECT_EQ(DCAPI2_CAP_QUEUE_READ, pluginEventInfo(DCAPI2_EV_QUEUE_FINISHED)->observeCapability);
	EXPECT_EQ(0u, pluginEventInfo(DCAPI2_EV_TIMER_SECOND)->observeCapability);
	EXPECT_TRUE(pluginEventInfo(DCAPI2_EV_CHAT_DECORATE)->interceptOnly);
}

TEST(Dcapi2Tables, SettingKeysUuidsAndVersionsFollowTheirRules) {
	for(const string& key: std::vector<string> { "a", "a1", "a_b", "a.b", "a-b", "0", string(64, 'x') }) EXPECT_TRUE(validPluginSettingKey(key)) << key;
	for(const string& key: std::vector<string> { "", "A", "a b", "a/b", "a\\b", "a:b", "a\n", string(65, 'x'), string("a\0b", 3), "\xc3\xa4" })
		EXPECT_FALSE(validPluginSettingKey(key)) << key;

	EXPECT_TRUE(validPluginUuid("{15503cbe-b840-4ab8-bc95-2ebf2646afe7}"));
	EXPECT_TRUE(validPluginUuid("{15503CBE-B840-4AB8-BC95-2EBF2646AFE7}"));
	EXPECT_EQ("{15503cbe-b840-4ab8-bc95-2ebf2646afe7}", canonicalPluginUuid("{15503CBE-B840-4AB8-BC95-2EBF2646AFE7}"));
	for(const string uuid: { "", "15503cbe-b840-4ab8-bc95-2ebf2646afe7", "{15503cbe-b840-4ab8-bc95-2ebf2646afe}",
		"{15503cbe-b840-4ab8-bc95-2ebf2646afe7}x", "{15503cbe-b840-4ab8-bc95-2ebf2646afeg}", "{../../escape}", "another-id" }) {
		EXPECT_FALSE(validPluginUuid(uuid)) << uuid;
		EXPECT_EQ("", canonicalPluginUuid(uuid)) << uuid;
	}

	for(const string version: { "1", "1.2", "1.2.3", "1.2.3.4", "0.0.1", "10.20.30" }) EXPECT_TRUE(validPluginVersion(version)) << version;
	for(const string version: { "", "1.", ".1", "1..2", "1.2.3.4.5", "a", "1.a", "-1", "1e5", "0,5", " 1", "1 ", "99999999999" })
		EXPECT_FALSE(validPluginVersion(version)) << version;
	EXPECT_EQ(0, comparePluginVersions("1.0", "1.0.0"));
	EXPECT_EQ(-1, comparePluginVersions("1.9", "1.10"));
	EXPECT_EQ(1, comparePluginVersions("2", "1.99.99"));
	EXPECT_EQ(-1, comparePluginVersions("1.0.0", "1.0.0.1"));

	EXPECT_TRUE(validPluginText("plain text", 10));
	EXPECT_TRUE(validPluginText("tab\tand\nnewline\r\n", 16));
	EXPECT_TRUE(validPluginText("\xc3\xa4\xe2\x82\xac", 5));
	EXPECT_FALSE(validPluginText("\xff", 1));
	EXPECT_FALSE(validPluginText("\xc3", 1));                         // cut in the middle of a character
	EXPECT_FALSE(validPluginText("\xc0\xaf", 2));                     // overlong encoding
	EXPECT_FALSE(validPluginText("\xed\xa0\x80", 3));                 // a surrogate
	EXPECT_FALSE(validPluginText("a\x01" "b", 3));
	EXPECT_FALSE(validPluginText("a\0b", 3));
}

TEST(Dcapi2Tables, WhatTheUserReadsHasNoControlOrDirectionCharacters) {
	const auto label = [](const string& text, bool multiline = false) { return validPluginLabel(text.data(), text.size(), multiline); };
	EXPECT_TRUE(label("A plain name"));
	EXPECT_TRUE(label("Caf\xc3\xa9 \xe2\x82\xac \xe6\x97\xa5\xe6\x9c\xac")) << "more than ASCII is text";
	EXPECT_TRUE(label("a\xc2\xa0" "b")) << "a no-break space is a space";
	EXPECT_TRUE(label("a\xc2\xa1" "b"));
	EXPECT_TRUE(label("a\xe2\x80\xa7" "b"));
	EXPECT_TRUE(label("a\xe2\x80\xaf" "b"));
	EXPECT_TRUE(label("a\xe2\x81\xa5" "b"));
	EXPECT_TRUE(label(string()));
	// Nothing that ends a line, hides text or turns it around: what a dialog shows has to be what the plugin is called.
	for(const string text: { "two\nlines", "a\tb", "a\rb", "a\x01" "b", "a\x7f" "b", "\xc2\x80", "\xc2\x85", "\xc2\x9f",
		"\xe2\x80\xa8", "\xe2\x80\xa9", "\xe2\x80\xaa", "\xe2\x80\xab", "\xe2\x80\xac", "\xe2\x80\xad", "\xe2\x80\xae",
		"\xe2\x81\xa6", "\xe2\x81\xa7", "\xe2\x81\xa8", "\xe2\x81\xa9", "\xff", "\xc3", "\xed\xa0\x80" })
		EXPECT_FALSE(label(text)) << text;
	EXPECT_FALSE(label(string("a\0b", 3)));
	// A description may have lines and tabs, and nothing else of that kind.
	EXPECT_TRUE(label("two\nlines\r\nand\ttabs", true));
	for(const string text: { "a\x01" "b", "a\x7f" "b", "\xc2\x85", "\xe2\x80\xa8", "\xe2\x80\xae", "\xe2\x81\xa9" })
		EXPECT_FALSE(label(text, true)) << text;
	EXPECT_FALSE(label(string("a\0b", 3), true));
}

TEST(Dcapi2Tables, AWebsiteIsAnAddressThatCannotBreakOutOfMarkup) {
	for(const string url: { "https://example.com", "http://example.com/", "HTTPS://Example.COM:8443/a/b?c=d&e=f#g",
		"https://github.com/iceman50/NoxDCPlusPlus", "http://192.0.2.1:80/x", "https://a.b-c.example/p(1)%20q", "https://example.com/a_b~c",
		"https://example.com?q=1", "https://example.com#top", "https://example.com:1/" })
		EXPECT_TRUE(validPluginWebsite(url)) << url;
	for(const string url: { "", "example.com", "ftp://example.com/", "javascript:alert(1)", "data:text/html,x", "https://", "https:///path",
		"http:/example.com", "https:example.com", "https://user@example.com/", "https://user:secret@example.com/",
		"https://example.com\"onmouseover=\"x", "https://example.com/\"><b>", "https://example.com/<a>", "https://example.com/a b",
		"https://example.com/a'b", "https://example.com/a\\b", "https://example.com/{x}", "https://example.com/a|b",
		"https://example.com/a^b", "https://example.com/a`b", "https://exa mple.com", "https://.example.com", "https://example.com./",
		"https://-example.com/", "https://example.com:/", "https://example.com:123456/", "https://example.com:12a/", "https://[::1]/",
		"https://ex\xc3\xa4" "mple.com/", "https://example.com/\xc3\xa4", " https://example.com", "https://example.com ",
		"https://example.com/\n", "https://example.com/\t", "https://example.com/\x01" })
		EXPECT_FALSE(validPluginWebsite(url)) << url;
	EXPECT_FALSE(validPluginWebsite(string("https://example.com/a\0b", 23))) << "a NUL is not a character of an address";
	EXPECT_TRUE(validPluginWebsite("https://example.com/" + string(480, 'a'))) << "500 characters";
	EXPECT_FALSE(validPluginWebsite("https://example.com/" + string(481, 'a'))) << "501 characters";
}

TEST(Dcapi2Tables, ARateLimitAllowsItsNumberInEachWindow) {
	PluginRate rate;
	for(int i = 0; i < 5; ++i) EXPECT_TRUE(rate.allow(5, 500)) << i;
	EXPECT_FALSE(rate.allow(5, 500));
	EXPECT_FALSE(rate.allow(5, 500));
	std::this_thread::sleep_for(std::chrono::milliseconds(600));
	for(int i = 0; i < 5; ++i) EXPECT_TRUE(rate.allow(5, 500)) << "a new window: " << i;
	EXPECT_FALSE(rate.allow(5, 500));
}

TEST(Dcapi2Tables, IdsCarryTheirKindAndAreNeverReused) {
	std::set<uint64_t> seen;
	for(int i = 0; i < 1000; ++i) {
		const auto id = newPluginId(PluginIdKind::Subscription);
		EXPECT_EQ(PluginIdKind::Subscription, pluginIdKind(id));
		EXPECT_TRUE(seen.insert(id).second);
	}
	EXPECT_EQ(PluginIdKind::Hub, pluginIdKind(newPluginId(PluginIdKind::Hub)));
	EXPECT_EQ(PluginIdKind::Peer, pluginIdKind(newPluginId(PluginIdKind::Peer)));
	EXPECT_EQ(PluginIdKind::View, pluginIdKind(newPluginId(PluginIdKind::View)));
	EXPECT_NE(PluginIdKind::Hub, pluginIdKind(0));
	EXPECT_NE(PluginIdKind::Hub, pluginIdKind(~0ull));
}

// ---- the host table -----------------------------------------------------------------------------------------------

TEST_F(Dcapi2Test, HostTableIsCompleteAndSizedForThisVersion) {
	auto& probe = start(0);
	const auto* host = probe.host;
	ASSERT_NE(nullptr, host);
	EXPECT_EQ(sizeof(dcapi2_host), host->size);
	EXPECT_EQ(DCAPI2_MAJOR, host->major);
	EXPECT_EQ(DCAPI2_MINOR, host->minor);
	const char* base = reinterpret_cast<const char*>(host) + offsetof(dcapi2_host, host_info);
	const size_t count = (sizeof(dcapi2_host) - offsetof(dcapi2_host, host_info)) / sizeof(void*);
	EXPECT_EQ(41u, count);
	for(size_t i = 0; i < count; ++i) {
		const void* slot;
		memcpy(&slot, base + i * sizeof(void*), sizeof(slot));
		EXPECT_NE(nullptr, slot) << "function " << i << " of the table is missing";
	}
	EXPECT_EQ(host, probe.host);
	EXPECT_TRUE(DCAPI2_HAS(host, dcapi2_host, http_cancel));
}

TEST_F(Dcapi2Test, HostInfoDescribesTheHostAndHonorsTheSizeOfTheCaller) {
	auto& probe = start(0);
	dcapi2_host_info info {};
	info.size = sizeof(info);
	ASSERT_EQ(DCAPI2_OK, probe.host->host_info(probe.session, &info));
	EXPECT_EQ(sizeof(info), info.size);
	EXPECT_EQ(DCAPI2_MAJOR, info.api_major);
	EXPECT_EQ(DCAPI2_MINOR, info.api_minor);
	EXPECT_EQ(PluginManager::hostVersion(), textOf(info.host_version));
	EXPECT_NE("", textOf(info.host_name));
	EXPECT_EQ(string(PluginPackage::hostPlatform()), textOf(info.platform));
	EXPECT_NE("", textOf(info.locale));
	EXPECT_NE(string::npos, textOf(info.data_dir).find(probe.uuid));
	EXPECT_TRUE(fs::is_directory(toFsPath(textOf(info.data_dir))));
	const auto last = textOf(info.data_dir).back();
	EXPECT_TRUE(last == '/' || last == '\\');
	EXPECT_EQ(string::npos, textOf(info.host_name).find('\0'));
	// There is no interface in this program: it says so.
	EXPECT_TRUE(info.flags & DCAPI2_HOSTF_DAEMON);
	EXPECT_FALSE(info.flags & DCAPI2_HOSTF_UI);
	manager->setUiHost(&ui);
	ASSERT_EQ(DCAPI2_OK, probe.host->host_info(probe.session, &info));
	EXPECT_TRUE(info.flags & DCAPI2_HOSTF_UI);

	// A caller built with a smaller struct gets only what that size covers.
	dcapi2_host_info small {};
	small.size = 16;
	small.api_minor = 77;
	ASSERT_EQ(DCAPI2_OK, probe.host->host_info(probe.session, &small));
	EXPECT_EQ(16u, small.size);
	EXPECT_EQ(DCAPI2_MAJOR, small.api_major);
	EXPECT_EQ(nullptr, small.host_name.data);
	small.size = 4;
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->host_info(probe.session, &small));
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->host_info(probe.session, nullptr));
}

// plugin_running needs no capability: another plugin is found by its UUID, in either spelling.
TEST_F(Dcapi2Test, PluginRunningTellsWhetherAnotherPluginRuns) {
	auto& first = start(0);
	auto& second = start(0);
	int32_t running = 7;
	EXPECT_EQ(DCAPI2_OK, first.host->plugin_running(first.session, str(second.uuid), &running));
	EXPECT_EQ(1, running);
	EXPECT_EQ(DCAPI2_OK, first.host->plugin_running(first.session, str(first.uuid), &running));
	EXPECT_EQ(1, running) << "itself, too";
	string upper = second.uuid;
	for(auto& c: upper) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
	EXPECT_EQ(DCAPI2_OK, first.host->plugin_running(first.session, str(upper), &running));
	EXPECT_EQ(1, running) << "a UUID is the same in capitals";
	EXPECT_EQ(DCAPI2_OK, first.host->plugin_running(first.session, str("{00000000-0000-4000-8000-000000000000}"), &running));
	EXPECT_EQ(0, running) << "a plugin that is not installed does not run";

	const auto secondId = second.uuid;
	second.stop();
	EXPECT_EQ(DCAPI2_OK, first.host->plugin_running(first.session, str(secondId), &running));
	EXPECT_EQ(0, running) << "a plugin that stopped does not run";

	EXPECT_EQ(DCAPI2_E_ARG, first.host->plugin_running(first.session, str("not a uuid"), &running));
	EXPECT_EQ(DCAPI2_E_ARG, first.host->plugin_running(first.session, str(""), &running));
	EXPECT_EQ(DCAPI2_E_LIMIT, first.host->plugin_running(first.session, str(string(65, 'a')), &running)) << "too long to be one";
	EXPECT_EQ(DCAPI2_E_ARG, first.host->plugin_running(first.session, str(first.uuid), nullptr));
	EXPECT_EQ(DCAPI2_E_ARG, first.host->plugin_running(nullptr, str(first.uuid), &running));
}

TEST_F(Dcapi2Test, SessionPointersAreChecked) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	dcapi2_host_info info {};
	info.size = sizeof(info);
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->host_info(nullptr, &info));
	int somethingElse = 0;
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->host_info(reinterpret_cast<dcapi2_session*>(&somethingElse), &info));
	dcapi2_id id = 0;
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->observe(reinterpret_cast<dcapi2_session*>(&somethingElse), DCAPI2_EV_CHAT_IN, nullptr,
		&ChatSeen::observe, nullptr, &id));

	// A plugin thread that outlives its plugin gets an error, not a crash.
	const auto* host = probe.host;
	auto* session = probe.session;
	probe.stop();
	EXPECT_EQ(DCAPI2_E_STATE, host->host_info(session, &info));
	EXPECT_EQ(DCAPI2_E_STATE, host->observe(session, DCAPI2_EV_CHAT_IN, nullptr, &ChatSeen::observe, nullptr, &id));
	EXPECT_EQ(DCAPI2_E_STATE, host->cfg_set_i64(session, str("key"), 1));
	EXPECT_EQ(DCAPI2_E_STATE, host->chat_send(session, 1, str("hello"), 0));
}

TEST_F(Dcapi2Test, EveryCallIsCheckedAgainstTheCapabilitiesTheUserGranted) {
	auto& probe = start(0);
	const auto* host = probe.host;
	auto* session = probe.session;
	dcapi2_id id = 0;
	size_t needed = 0, count = 0;
	char buffer[256];
	int32_t flag = 0;
	dcapi2_core_stats stats {};
	stats.size = sizeof(stats);
	dcapi2_http_request request {};
	request.size = sizeof(request);
	request.url = str("https://example.test/");
	request.done = [](dcapi2_session*, void*, dcapi2_id, const dcapi2_http_result*) { };

	uint64_t denied = 0;
	const auto refused = [&](dcapi2_status status, const char* what) {
		EXPECT_EQ(DCAPI2_E_DENIED, status) << what;
		++denied;
		EXPECT_EQ(denied, info(probe).deniedCalls) << what;
	};
	refused(host->observe(session, DCAPI2_EV_CHAT_IN, nullptr, &ChatSeen::observe, nullptr, &id), "observe chat");
	refused(host->observe(session, DCAPI2_EV_NET_HUB_IN, nullptr, &NetSeen::observe, nullptr, &id), "observe net");
	refused(host->observe(session, DCAPI2_EV_HUB_ONLINE, nullptr, &ChatSeen::observe, nullptr, &id), "observe hubs");
	refused(host->observe(session, DCAPI2_EV_QUEUE_ADDED, nullptr, &ChatSeen::observe, nullptr, &id), "observe queue");
	refused(host->intercept(session, DCAPI2_EV_CHAT_OUT, &ChatInterceptor::call, nullptr, &id), "intercept chat");
	refused(host->intercept(session, DCAPI2_EV_CHAT_DECORATE, &DecorateInterceptor::call, nullptr, &id), "decorate");
	refused(host->intercept(session, DCAPI2_EV_NET_PEER_OUT, &NetInterceptor::call, nullptr, &id), "intercept net");
	refused(host->hub_list(session, &id, 1, &count), "hub_list");
	refused(host->hub_find(session, str("adc://example.test"), &id), "hub_find");
	refused(host->hub_info(session, 1, buffer, sizeof(buffer), &needed), "hub_info");
	refused(host->hub_connect(session, str("adc://example.test"), str("nick"), &id), "hub_connect");
	refused(host->hub_close(session, 1), "hub_close");
	refused(host->hub_send_raw(session, 1, bytes("HSUP ADBASE")), "hub_send_raw");
	refused(host->hub_emulate(session, 1, bytes("HSUP ADBASE")), "hub_emulate");
	refused(host->user_find(session, str("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"), str(""), &id), "user_find");
	refused(host->user_info(session, 1, buffer, sizeof(buffer), &needed), "user_info");
	refused(host->chat_send(session, 1, str("hi"), 0), "chat_send");
	refused(host->chat_local(session, 1, str("hi"), DCAPI2_LOCAL_CLIENT), "chat_local");
	refused(host->pm_send(session, 1, str("hi"), 0), "pm_send");
	refused(host->peer_info(session, 1, buffer, sizeof(buffer), &needed), "peer_info");
	refused(host->peer_send(session, 1, bytes("CSUP ADBASE")), "peer_send");
	refused(host->peer_close(session, 1, 0), "peer_close");
	refused(host->udp_send(session, str("203.0.113.9"), 412, bytes("URES")), "udp_send");
	refused(host->queue_info(session, str("/x"), buffer, sizeof(buffer), &needed), "queue_info");
	refused(host->queue_add_file(session, str("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"), 10, str("/x")), "queue_add_file");
	refused(host->queue_add_list(session, 1, 0), "queue_add_list");
	refused(host->queue_remove(session, str("/x")), "queue_remove");
	refused(host->queue_set_priority(session, str("/x"), 3), "queue_set_priority");
	refused(host->queue_pause(session, str("/x"), &flag), "queue_pause");
	refused(host->core_stats(session, &stats), "core_stats");
	refused(host->http_get(session, &request, &id), "http_get");
	EXPECT_EQ(nullptr, host->extension(session, DCAPI2_EXT_UI, 1));

	// What needs no capability works.
	EXPECT_EQ(DCAPI2_OK, host->observe(session, DCAPI2_EV_TIMER_SECOND, nullptr, &ChatSeen::observe, nullptr, &id));
	EXPECT_EQ(DCAPI2_OK, host->observe(session, DCAPI2_EV_CONFIG_CHANGED, nullptr, &ChatSeen::observe, nullptr, &id));
	EXPECT_EQ(DCAPI2_OK, host->cfg_set_i64(session, str("fine"), 1));
	EXPECT_EQ(denied, info(probe).deniedCalls);
	// A capability that is granted does not open another one.
	auto& reader = start(DCAPI2_CAP_CHAT_READ, nullptr);
	EXPECT_EQ(DCAPI2_E_DENIED, reader.host->chat_send(reader.session, 1, str("hi"), 0));
	EXPECT_EQ(DCAPI2_E_DENIED, reader.host->intercept(reader.session, DCAPI2_EV_CHAT_IN, &ChatInterceptor::call, nullptr, &id));
}

TEST_F(Dcapi2Test, EventsThatCannotBeSubscribedToAreRefused) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_INTERCEPT | DCAPI2_CAP_HUB_READ);
	dcapi2_id id = 0;
	// chat.decorate can only be intercepted; hub events only observed; the lost-events report comes by itself.
	EXPECT_EQ(DCAPI2_E_UNSUPPORTED, probe.host->observe(probe.session, DCAPI2_EV_CHAT_DECORATE, nullptr, &ChatSeen::observe, nullptr, &id));
	EXPECT_EQ(DCAPI2_E_UNSUPPORTED, probe.host->intercept(probe.session, DCAPI2_EV_HUB_ONLINE, &ChatInterceptor::call, nullptr, &id));
	EXPECT_EQ(DCAPI2_E_UNSUPPORTED, probe.host->intercept(probe.session, DCAPI2_EV_TIMER_SECOND, &ChatInterceptor::call, nullptr, &id));
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->observe(probe.session, DCAPI2_EV_DROPPED, nullptr, &ChatSeen::observe, nullptr, &id));
	for(const int32_t event: std::vector<int32_t> { 0, -1, DCAPI2_EV_COUNT, 1000, INT32_MIN }) {
		EXPECT_EQ(DCAPI2_E_ARG, probe.host->observe(probe.session, event, nullptr, &ChatSeen::observe, nullptr, &id)) << event;
		EXPECT_EQ(DCAPI2_E_ARG, probe.host->intercept(probe.session, event, &ChatInterceptor::call, nullptr, &id)) << event;
	}
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->observe(probe.session, DCAPI2_EV_CHAT_IN, nullptr, nullptr, nullptr, &id));
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->observe(probe.session, DCAPI2_EV_CHAT_IN, nullptr, &ChatSeen::observe, nullptr, nullptr));
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->intercept(probe.session, DCAPI2_EV_CHAT_IN, nullptr, nullptr, &id));
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_DECORATE));
}

// ---- observers ----------------------------------------------------------------------------------------------------

TEST_F(Dcapi2Test, ObserversRunOnTheDispatcherThreadInOrder) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	ChatSeen seen;
	observe(probe, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &seen);
	observe(probe, DCAPI2_EV_PM_IN, &ChatSeen::observe, &seen);
	const int count = 500;
	for(int i = 0; i < count; ++i) {
		string text = "message " + std::to_string(i);
		const bool consumed = manager->chat(i % 2 ? DCAPI2_EV_PM_IN : DCAPI2_EV_CHAT_IN, nullptr, nullptr, text,
			i % 3 ? 0u : DCAPI2_CHATF_THIRD_PERSON);
		EXPECT_FALSE(consumed);
	}
	ASSERT_TRUE(seen.wait(count));
	const auto items = seen.copy();
	ASSERT_EQ(static_cast<size_t>(count), items.size());
	const auto self = std::this_thread::get_id();
	for(int i = 0; i < count; ++i) {
		EXPECT_EQ("message " + std::to_string(i), items[i].text);
		EXPECT_EQ(i % 2 ? DCAPI2_EV_PM_IN : DCAPI2_EV_CHAT_IN, items[i].event);
		EXPECT_EQ(i % 3 ? 0u : DCAPI2_CHATF_THIRD_PERSON, items[i].flags);
		EXPECT_EQ(items[0].thread, items[i].thread) << "one thread delivers a plugin's events";
		EXPECT_NE(self, items[i].thread) << "never the thread that produced the event";
	}
	EXPECT_EQ(static_cast<uint64_t>(count), info(probe).eventsDelivered);
}

TEST_F(Dcapi2Test, EachPluginHasItsOwnDispatcherThread) {
	auto& first = start(DCAPI2_CAP_CHAT_READ);
	auto& second = start(DCAPI2_CAP_CHAT_READ);
	ChatSeen a, b;
	observe(first, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &a);
	observe(second, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &b);
	string text = "for both";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	ASSERT_TRUE(a.wait(1));
	ASSERT_TRUE(b.wait(1));
	EXPECT_NE(a.copy()[0].thread, b.copy()[0].thread);
}

TEST_F(Dcapi2Test, ObserversSeeTheEventBeforeInterceptorsChangeIt) {
	auto& watcher = start(DCAPI2_CAP_CHAT_READ);
	auto& editor = start(DCAPI2_CAP_CHAT_INTERCEPT);
	ChatSeen seen;
	observe(watcher, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &seen);
	ChatInterceptor rewrite;
	rewrite.decide = [](const dcapi2_chat_event&, dcapi2_intercept_ctx* ctx) {
		EXPECT_EQ(DCAPI2_OK, ctx->set_text(ctx, str("changed")));
		return DCAPI2_REPLACE;
	};
	intercept(editor, DCAPI2_EV_CHAT_IN, &ChatInterceptor::call, &rewrite);
	string text = "original";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text));
	EXPECT_EQ("changed", text);
	ASSERT_TRUE(seen.wait(1));
	EXPECT_EQ("original", seen.copy()[0].text);
}

TEST_F(Dcapi2Test, ObserversOfOtherEventsAreNotCalled) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	ChatSeen seen;
	observe(probe, DCAPI2_EV_PM_IN, &ChatSeen::observe, &seen);
	string text = "public";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	string privateText = "private";
	manager->chat(DCAPI2_EV_PM_IN, nullptr, nullptr, privateText);
	ASSERT_TRUE(seen.wait(1));
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	const auto items = seen.copy();
	ASSERT_EQ(1u, items.size());
	EXPECT_EQ("private", items[0].text);
}

// ---- interceptors -------------------------------------------------------------------------------------------------

TEST_F(Dcapi2Test, InterceptorsPassConsumeAndReplace) {
	auto& probe = start(DCAPI2_CAP_CHAT_INTERCEPT);
	ChatInterceptor chain;
	intercept(probe, DCAPI2_EV_CHAT_OUT, &ChatInterceptor::call, &chain);

	string text = "left alone";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, text));
	EXPECT_EQ("left alone", text);
	EXPECT_EQ(1, chain.calls);

	chain.decide = [](const dcapi2_chat_event& event, dcapi2_intercept_ctx*) {
		return textOf(event.text) == "drop me" ? DCAPI2_CONSUME : DCAPI2_PASS;
	};
	string dropped = "drop me";
	EXPECT_TRUE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, dropped));
	string kept = "keep me";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, kept));

	// REPLACE without text changes nothing; the text of the call before it does count.
	chain.decide = [](const dcapi2_chat_event&, dcapi2_intercept_ctx*) { return DCAPI2_REPLACE; };
	string unchanged = "same";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, unchanged));
	EXPECT_EQ("same", unchanged);

	chain.decide = [](const dcapi2_chat_event& event, dcapi2_intercept_ctx* ctx) {
		const auto changed = textOf(event.text) + " (edited)";
		EXPECT_EQ(DCAPI2_OK, ctx->set_text(ctx, str(changed)));
		return DCAPI2_REPLACE;
	};
	string edited = "text";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, edited));
	EXPECT_EQ("text (edited)", edited);

	// An unknown answer is a pass.
	chain.decide = [](const dcapi2_chat_event&, dcapi2_intercept_ctx*) { return 77; };
	string odd = "odd";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, odd));
	EXPECT_EQ("odd", odd);
}

TEST_F(Dcapi2Test, InterceptorsRunInTheOrderOfThePluginsAndAConsumedMessageStopsTheChain) {
	auto& a = start(DCAPI2_CAP_CHAT_INTERCEPT);
	auto& b = start(DCAPI2_CAP_CHAT_INTERCEPT);
	auto& c = start(DCAPI2_CAP_CHAT_INTERCEPT);
	auto& watcher = start(DCAPI2_CAP_CHAT_READ);
	ChatSeen seen;
	observe(watcher, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &seen);

	std::mutex mutex;
	string order;
	ChatInterceptor first, second, third;
	first.decide = [&](const dcapi2_chat_event& event, dcapi2_intercept_ctx* ctx) {
		{ std::lock_guard<std::mutex> lock(mutex); order += "a"; }
		const auto changed = textOf(event.text) + "+a";
		ctx->set_text(ctx, str(changed));
		return DCAPI2_REPLACE;
	};
	second.decide = [&](const dcapi2_chat_event& event, dcapi2_intercept_ctx* ctx) {
		{ std::lock_guard<std::mutex> lock(mutex); order += "b:" + textOf(event.text) + ";"; }
		return textOf(event.text).find("stop") != string::npos ? DCAPI2_CONSUME : DCAPI2_PASS;
	};
	third.decide = [&](const dcapi2_chat_event&, dcapi2_intercept_ctx*) {
		{ std::lock_guard<std::mutex> lock(mutex); order += "c"; }
		return DCAPI2_PASS;
	};
	// Subscribed in another order than the plugins were started.
	intercept(c, DCAPI2_EV_CHAT_IN, &ChatInterceptor::call, &third);
	intercept(a, DCAPI2_EV_CHAT_IN, &ChatInterceptor::call, &first);
	intercept(b, DCAPI2_EV_CHAT_IN, &ChatInterceptor::call, &second);

	string text = "hello";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text));
	EXPECT_EQ("hello+a", text);
	{ std::lock_guard<std::mutex> lock(mutex); EXPECT_EQ("ab:hello+a;c", order); }

	order.clear();
	string stopped = "please stop";
	EXPECT_TRUE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, stopped));
	{ std::lock_guard<std::mutex> lock(mutex); EXPECT_EQ("ab:please stop+a;", order) << "the third plugin is not called"; }
	EXPECT_EQ(1, third.calls);
	// Observers still see a message that an interceptor removed (as it arrived).
	ASSERT_TRUE(seen.wait(2));
	EXPECT_EQ("please stop", seen.copy()[1].text);
}

TEST_F(Dcapi2Test, WhatAnInterceptorMaySetIsCheckedAgainstTheEvent) {
	auto& probe = start(DCAPI2_CAP_CHAT_INTERCEPT | DCAPI2_CAP_NET_INTERCEPT);
	ChatInterceptor chat;
	std::vector<dcapi2_status> answers;
	chat.decide = [&](const dcapi2_chat_event&, dcapi2_intercept_ctx* ctx) {
		answers.push_back(ctx->set_bytes(ctx, bytes("bytes in a chat")));                 // not for chat events
		answers.push_back(ctx->style(ctx, 0, 1, DCAPI2_STYLE_BOLD, 0));                   // only while decorating
		answers.push_back(ctx->link(ctx, 0, 1, str("https://example.com/")));
		answers.push_back(ctx->replace_range(ctx, 0, 1, str("x")));
		answers.push_back(ctx->set_text(ctx, dcapi2_str { "\xff\xfe", 2 }));               // not UTF-8
		answers.push_back(ctx->set_text(ctx, dcapi2_str { "ab", 2 }));
		answers.push_back(ctx->set_text(ctx, dcapi2_str { nullptr, 5 }));                  // a length but no data
		answers.push_back(ctx->set_text(ctx, dcapi2_str { nullptr, 0 }));                  // an empty message
		const string big(256 * 1024 + 1, 'x');
		answers.push_back(ctx->set_text(ctx, str(big)));
		return DCAPI2_REPLACE;
	};
	intercept(probe, DCAPI2_EV_CHAT_IN, &ChatInterceptor::call, &chat);
	string text = "start";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	ASSERT_EQ(9u, answers.size());
	EXPECT_EQ(DCAPI2_E_TYPE, answers[0]);
	EXPECT_EQ(DCAPI2_E_TYPE, answers[1]);
	EXPECT_EQ(DCAPI2_E_TYPE, answers[2]);
	EXPECT_EQ(DCAPI2_E_TYPE, answers[3]);
	EXPECT_EQ(DCAPI2_E_ARG, answers[4]);
	EXPECT_EQ(DCAPI2_OK, answers[5]);
	EXPECT_EQ(DCAPI2_E_ARG, answers[6]);
	EXPECT_EQ(DCAPI2_OK, answers[7]);
	EXPECT_EQ(DCAPI2_E_LIMIT, answers[8]);
	EXPECT_EQ("", text) << "the last text that was accepted is the empty one";

	NetInterceptor net;
	std::vector<dcapi2_status> netAnswers;
	net.decide = [&](const dcapi2_net_event&, dcapi2_intercept_ctx* ctx) {
		netAnswers.push_back(ctx->set_text(ctx, str("text in a net event")));              // not for network events
		const string big(1024 * 1024 + 1, 'x');
		netAnswers.push_back(ctx->set_bytes(ctx, bytes(big)));
		netAnswers.push_back(ctx->set_bytes(ctx, dcapi2_bytes { nullptr, 3 }));
		return DCAPI2_PASS;
	};
	intercept(probe, DCAPI2_EV_NET_UDP_IN, &NetInterceptor::call, &net);
	manager->udp(false, "203.0.113.5", "412", "URES x");
	ASSERT_EQ(3u, netAnswers.size());
	EXPECT_EQ(DCAPI2_E_TYPE, netAnswers[0]);
	EXPECT_EQ(DCAPI2_E_LIMIT, netAnswers[1]);
	EXPECT_EQ(DCAPI2_E_ARG, netAnswers[2]);
}

TEST_F(Dcapi2Test, WhatAPluginSendsItselfSkipsInterceptorsButObserversSeeIt) {
	auto& editor = start(DCAPI2_CAP_CHAT_INTERCEPT);
	auto& watcher = start(DCAPI2_CAP_CHAT_READ);
	ChatInterceptor rewrite;
	rewrite.decide = [](const dcapi2_chat_event&, dcapi2_intercept_ctx* ctx) {
		ctx->set_text(ctx, str("rewritten"));
		return DCAPI2_REPLACE;
	};
	intercept(editor, DCAPI2_EV_CHAT_OUT, &ChatInterceptor::call, &rewrite);
	ChatSeen seen;
	observe(watcher, DCAPI2_EV_CHAT_OUT, &ChatSeen::observe, &seen);

	string plain = "typed by the user";
	manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, plain);
	EXPECT_EQ("rewritten", plain);
	EXPECT_EQ(1, rewrite.calls);

	string fromPlugin = "sent through the API";
	{
		PluginSuppress suppress;
		EXPECT_TRUE(PluginSuppress::active());
		EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, fromPlugin));
		{
			PluginSuppress nested;
			EXPECT_TRUE(PluginSuppress::active());
		}
		EXPECT_TRUE(PluginSuppress::active()) << "suppression nests";
	}
	EXPECT_FALSE(PluginSuppress::active());
	EXPECT_EQ("sent through the API", fromPlugin);
	EXPECT_EQ(1, rewrite.calls) << "not called for what a plugin sent";
	ASSERT_TRUE(seen.wait(2));
	EXPECT_EQ("sent through the API", seen.copy()[1].text);

	// The mark belongs to the thread: another thread is not affected.
	{
		PluginSuppress suppress;
		std::thread other([&] {
			EXPECT_FALSE(PluginSuppress::active());
			string text = "another thread";
			manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, text);
			EXPECT_EQ("rewritten", text);
		});
		other.join();
	}
	// The observer is told of that line too, on its own thread: wait for it, as `seen` ends with this scope.
	ASSERT_TRUE(seen.wait(3));
}

TEST_F(Dcapi2Test, ADisabledOrStoppedPluginIsNeverCalled) {
	auto& editor = start(DCAPI2_CAP_CHAT_INTERCEPT);
	ChatInterceptor rewrite;
	rewrite.decide = [](const dcapi2_chat_event&, dcapi2_intercept_ctx* ctx) {
		ctx->set_text(ctx, str("rewritten"));
		return DCAPI2_REPLACE;
	};
	intercept(editor, DCAPI2_EV_CHAT_IN, &ChatInterceptor::call, &rewrite);
	EXPECT_TRUE(manager->wants(DCAPI2_EV_CHAT_IN));
	editor.stop();
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_IN));
	string text = "after";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	EXPECT_EQ("after", text);
	EXPECT_EQ(0, rewrite.calls);
}

// ---- network events: credentials, caps and replacements ---------------------------------------------------------

TEST_F(Dcapi2Test, WatchersWithoutTheCredentialsCapabilityNeverSeeCredentials) {
	auto& blind = start(DCAPI2_CAP_NET_TAP);
	auto& trusted = start(DCAPI2_CAP_NET_TAP | DCAPI2_CAP_NET_TAP_CREDENTIALS);
	NetSeen seenBlind, seenTrusted;
	observe(blind, DCAPI2_EV_NET_UDP_OUT, &NetSeen::observe, &seenBlind);
	observe(trusted, DCAPI2_EV_NET_UDP_OUT, &NetSeen::observe, &seenTrusted);

	struct Case { string line; string redacted; };
	const vector<Case> cases = {
		{ "$MyPass hunter2", "$MyPass *" },                                            // NMDC hub password
		{ "HPAS c2VjcmV0", "HPAS *" },                                                 // ADC hub password
		{ "BINF ABCD PDAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA NIbob", "BINF ABCD PD* NIbob" },   // private ID
		{ "URES ABCD KYxyz123 FN/a", "URES ABCD KY* FN/a" },                           // key of an encrypted answer
		{ "$MyPassword hunter2", "$MyPassword hunter2" },                              // not the command
		{ "BINF ABCD NIbob", "BINF ABCD NIbob" },
		{ "HPASS ABC", "HPASS ABC" },                                                  // not HPAS
	};
	for(const auto& c: cases) manager->udp(true, "203.0.113.5", "412", c.line);
	ASSERT_TRUE(seenBlind.wait(cases.size()));
	ASSERT_TRUE(seenTrusted.wait(cases.size()));
	const auto blindItems = seenBlind.copy(), trustedItems = seenTrusted.copy();
	for(size_t i = 0; i < cases.size(); ++i) {
		EXPECT_EQ(cases[i].redacted, blindItems[i].payload) << cases[i].line;
		EXPECT_EQ(cases[i].line, trustedItems[i].payload) << cases[i].line;
		const bool changed = cases[i].line != cases[i].redacted;
		EXPECT_EQ(changed, (blindItems[i].flags & DCAPI2_NETF_REDACTED) != 0) << cases[i].line;
		EXPECT_FALSE(trustedItems[i].flags & DCAPI2_NETF_REDACTED) << cases[i].line;
		EXPECT_EQ(cases[i].redacted.size() == cases[i].line.size() ? cases[i].line.size() : cases[i].redacted.size(),
			blindItems[i].originalLength) << "the length of what the plugin was shown";
		EXPECT_TRUE(blindItems[i].flags & DCAPI2_NETF_OUT);
		EXPECT_EQ(DCAPI2_NET_UDP, blindItems[i].channel);
		EXPECT_EQ(412u, blindItems[i].port);
		EXPECT_EQ("203.0.113.5", blindItems[i].ip);
	}
	EXPECT_EQ(DCAPI2_PROTO_NMDC, blindItems[0].protocol);
	EXPECT_EQ(DCAPI2_PROTO_ADC, blindItems[1].protocol);
}

TEST_F(Dcapi2Test, InterceptorsThatCannotSeeCredentialsAreNotCalledForLinesThatHoldThem) {
	auto& blind = start(DCAPI2_CAP_NET_INTERCEPT);
	auto& trusted = start(DCAPI2_CAP_NET_INTERCEPT | DCAPI2_CAP_NET_TAP_CREDENTIALS);
	NetInterceptor blindOne, trustedOne;
	string trustedSaw;
	trustedOne.decide = [&](const dcapi2_net_event& event, dcapi2_intercept_ctx* ctx) {
		trustedSaw = textOf(event.payload);
		ctx->set_bytes(ctx, bytes("HPAS *"));
		return DCAPI2_REPLACE;
	};
	intercept(blind, DCAPI2_EV_NET_UDP_OUT, &NetInterceptor::call, &blindOne);
	intercept(trusted, DCAPI2_EV_NET_UDP_OUT, &NetInterceptor::call, &trustedOne);

	auto verdict = manager->udp(true, "203.0.113.5", "412", "HPAS secret");
	EXPECT_EQ(0, blindOne.calls) << "it could not change the line without seeing the password";
	EXPECT_EQ(1, trustedOne.calls);
	EXPECT_EQ("HPAS secret", trustedSaw);
	EXPECT_TRUE(verdict.replaced());
	EXPECT_EQ("HPAS *", verdict.data);

	verdict = manager->udp(true, "203.0.113.5", "412", "URES plain line");
	EXPECT_EQ(1, blindOne.calls) << "ordinary traffic is open to it";
	EXPECT_EQ(2, trustedOne.calls);
}

TEST_F(Dcapi2Test, NetworkInterceptorsCanConsumeAndReplaceAndSeeTheChain) {
	auto& first = start(DCAPI2_CAP_NET_INTERCEPT);
	auto& second = start(DCAPI2_CAP_NET_INTERCEPT);
	NetInterceptor one, two;
	string twoSaw;
	one.decide = [](const dcapi2_net_event& event, dcapi2_intercept_ctx* ctx) {
		const auto changed = textOf(event.payload) + "!";
		ctx->set_bytes(ctx, bytes(changed));
		return DCAPI2_REPLACE;
	};
	two.decide = [&](const dcapi2_net_event& event, dcapi2_intercept_ctx*) {
		twoSaw = textOf(event.payload);
		return twoSaw.find("drop") != string::npos ? DCAPI2_CONSUME : DCAPI2_PASS;
	};
	intercept(first, DCAPI2_EV_NET_UDP_IN, &NetInterceptor::call, &one);
	intercept(second, DCAPI2_EV_NET_UDP_IN, &NetInterceptor::call, &two);

	auto verdict = manager->udp(false, "203.0.113.5", "412", "URES a");
	EXPECT_TRUE(verdict.replaced());
	EXPECT_FALSE(verdict.consumed());
	EXPECT_EQ("URES a!", verdict.data);
	EXPECT_EQ("URES a!", twoSaw) << "the next plugin sees the changed line";

	verdict = manager->udp(false, "203.0.113.5", "412", "URES drop");
	EXPECT_TRUE(verdict.consumed());

	// Nothing listens for the other direction.
	verdict = manager->udp(true, "203.0.113.5", "412", "URES drop");
	EXPECT_FALSE(verdict.consumed());
	EXPECT_FALSE(verdict.replaced());
	EXPECT_EQ(PluginNetVerdict::Pass, verdict.action);

	// A line that is too big for interceptors is passed on untouched.
	one.calls = 0;
	verdict = manager->udp(false, "203.0.113.5", "412", string(1024 * 1024 + 1, 'x'));
	EXPECT_EQ(PluginNetVerdict::Pass, verdict.action);
	EXPECT_EQ(0, one.calls);
}

TEST_F(Dcapi2Test, NetworkObserversGetAsMuchOfThePayloadAsTheyAskedFor) {
	auto& probe = start(DCAPI2_CAP_NET_TAP);
	NetSeen small, normal, large;
	dcapi2_observe_opts few {};
	few.size = sizeof(few);
	few.max_payload = 8;
	dcapi2_observe_opts many {};
	many.size = sizeof(many);
	many.max_payload = 1u << 30;     // beyond what the host allows: capped at 1 MiB
	observe(probe, DCAPI2_EV_NET_UDP_IN, &NetSeen::observe, &small, &few);
	observe(probe, DCAPI2_EV_NET_UDP_IN, &NetSeen::observe, &normal);
	observe(probe, DCAPI2_EV_NET_UDP_IN, &NetSeen::observe, &large, &many);

	manager->udp(false, "203.0.113.5", "412", "0123456789abcdef");
	manager->udp(false, "203.0.113.5", "412", string(100000, 'x'));
	manager->udp(false, "203.0.113.5", "412", string(2 * 1024 * 1024, 'y'));
	ASSERT_TRUE(small.wait(3));
	ASSERT_TRUE(normal.wait(3));
	ASSERT_TRUE(large.wait(3));
	const auto a = small.copy(), b = normal.copy(), c = large.copy();

	EXPECT_EQ("01234567", a[0].payload);
	EXPECT_TRUE(a[0].flags & DCAPI2_NETF_TRUNCATED);
	EXPECT_EQ(16u, a[0].originalLength);
	EXPECT_EQ(8u, a[1].payload.size());

	EXPECT_EQ("0123456789abcdef", b[0].payload);
	EXPECT_FALSE(b[0].flags & DCAPI2_NETF_TRUNCATED);
	EXPECT_EQ(64u * 1024, b[1].payload.size());
	EXPECT_TRUE(b[1].flags & DCAPI2_NETF_TRUNCATED);
	EXPECT_EQ(100000u, b[1].originalLength);

	EXPECT_EQ(100000u, c[1].payload.size());
	EXPECT_FALSE(c[1].flags & DCAPI2_NETF_TRUNCATED);
	EXPECT_EQ(1024u * 1024, c[2].payload.size());
	EXPECT_TRUE(c[2].flags & DCAPI2_NETF_TRUNCATED);
	EXPECT_EQ(2u * 1024 * 1024, c[2].originalLength);
}

TEST_F(Dcapi2Test, BinaryAndTextDatagramsAreToldApart) {
	auto& probe = start(DCAPI2_CAP_NET_TAP);
	NetSeen seen;
	observe(probe, DCAPI2_EV_NET_UDP_IN, &NetSeen::observe, &seen);
	manager->udp(false, "203.0.113.5", "412", string("\x01\x02\x03 binary", 10));
	manager->udp(false, "203.0.113.5", "412", "$SR text");
	manager->udp(false, "203.0.113.5", "412", "URES text");
	ASSERT_TRUE(seen.wait(3));
	const auto items = seen.copy();
	EXPECT_TRUE(items[0].flags & DCAPI2_NETF_BINARY);
	EXPECT_EQ(DCAPI2_PROTO_UNKNOWN, items[0].protocol);
	EXPECT_FALSE(items[1].flags & DCAPI2_NETF_BINARY);
	EXPECT_EQ(DCAPI2_PROTO_NMDC, items[1].protocol);
	EXPECT_EQ(DCAPI2_PROTO_ADC, items[2].protocol);
	EXPECT_FALSE(items[2].flags & DCAPI2_NETF_OUT);
	EXPECT_FALSE(items[2].flags & DCAPI2_NETF_TLS);
}

// ---- subscriptions ------------------------------------------------------------------------------------------------

TEST_F(Dcapi2Test, SubscriptionsAreLimited) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	vector<dcapi2_id> ids;
	for(int i = 0; i < 128; ++i) {
		dcapi2_id id = 0;
		ASSERT_EQ(DCAPI2_OK, probe.host->observe(probe.session, DCAPI2_EV_CHAT_IN, nullptr, &ChatSeen::observe, nullptr, &id)) << i;
		ids.push_back(id);
	}
	dcapi2_id extra = 0;
	EXPECT_EQ(DCAPI2_E_LIMIT, probe.host->observe(probe.session, DCAPI2_EV_CHAT_IN, nullptr, &ChatSeen::observe, nullptr, &extra));
	EXPECT_EQ(DCAPI2_OK, probe.host->unsubscribe(probe.session, ids.back()));
	EXPECT_EQ(DCAPI2_OK, probe.host->observe(probe.session, DCAPI2_EV_CHAT_IN, nullptr, &ChatSeen::observe, nullptr, &extra));
}

TEST_F(Dcapi2Test, NoMoreThanSixteenInterceptorsServeOneEvent) {
	vector<PluginProbe*> plugins;
	for(size_t i = 0; i < PluginEventTable::MaxInterceptors; ++i) {
		auto& probe = start(DCAPI2_CAP_NET_INTERCEPT);
		intercept(probe, DCAPI2_EV_NET_HUB_OUT, &NetInterceptor::call, nullptr);
		plugins.push_back(&probe);
	}
	auto& late = start(DCAPI2_CAP_NET_INTERCEPT);
	dcapi2_id id = 0;
	EXPECT_EQ(DCAPI2_E_LIMIT, late.host->intercept(late.session, DCAPI2_EV_NET_HUB_OUT, &NetInterceptor::call, nullptr, &id));
	EXPECT_EQ(DCAPI2_OK, late.host->intercept(late.session, DCAPI2_EV_NET_HUB_IN, &NetInterceptor::call, nullptr, &id))
		<< "the limit is per event";
	plugins.front()->stop();
	EXPECT_EQ(DCAPI2_OK, late.host->intercept(late.session, DCAPI2_EV_NET_HUB_OUT, &NetInterceptor::call, nullptr, &id));
}

TEST_F(Dcapi2Test, UnsubscribingIsFinalAndIdsAreNeverReused) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	auto& other = start(DCAPI2_CAP_CHAT_READ);
	ChatSeen seen;
	const auto first = observe(probe, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &seen);
	const auto foreign = observe(other, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &seen);
	EXPECT_EQ(PluginIdKind::Subscription, pluginIdKind(first));
	EXPECT_NE(0u, first);
	EXPECT_NE(first, foreign);

	EXPECT_EQ(DCAPI2_E_STALE, probe.host->unsubscribe(probe.session, foreign)) << "another plugin's subscription is not ours";
	EXPECT_EQ(DCAPI2_OK, probe.host->unsubscribe(probe.session, first));
	EXPECT_EQ(DCAPI2_E_STALE, probe.host->unsubscribe(probe.session, first));
	EXPECT_EQ(DCAPI2_E_STALE, probe.host->unsubscribe(probe.session, 0));
	EXPECT_EQ(DCAPI2_E_STALE, probe.host->unsubscribe(probe.session, ~0ull));
	dcapi2_id command = 0;
	ASSERT_EQ(DCAPI2_OK, probe.host->register_command(probe.session, str("kind"), str(""),
		[](dcapi2_session*, void*, const dcapi2_command_ctx*) { }, nullptr, &command));
	EXPECT_EQ(PluginIdKind::Command, pluginIdKind(command));
	EXPECT_EQ(DCAPI2_E_STALE, probe.host->unsubscribe(probe.session, command)) << "an ID of another kind";

	const auto second = observe(probe, DCAPI2_EV_CHAT_IN, &ChatSeen::observe, &seen);
	EXPECT_NE(first, second);
	EXPECT_GT(second, foreign);

	string text = "after";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	ASSERT_TRUE(seen.wait(2));
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	EXPECT_EQ(2u, seen.copy().size()) << "one for the plugin that still listens twice? no: one per remaining subscription";
}

TEST_F(Dcapi2Test, SubscriptionsMadeWhileStartingArePublishedWhenStartReturnsAndNotWhenItFails) {
	ChatSeen seen;
	std::atomic<bool> listenedDuring { true };
	auto& good = start(DCAPI2_CAP_CHAT_READ, [&](dcapi2_session* session, const dcapi2_host* host) {
		dcapi2_id id = 0;
		const auto status = host->observe(session, DCAPI2_EV_CHAT_IN, nullptr, &ChatSeen::observe, &seen, &id);
		listenedDuring = manager->wants(DCAPI2_EV_CHAT_IN);
		return status;
	});
	EXPECT_FALSE(listenedDuring) << "nothing is delivered before start() has returned";
	EXPECT_TRUE(manager->wants(DCAPI2_EV_CHAT_IN));
	(void)good;

	// A plugin that fails to start leaves nothing behind.
	auto failing = std::make_unique<PluginProbe>(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_INTERCEPT, uuidOf(900));
	dcapi2_id command = 0;
	EXPECT_THROW(failing->start([&](dcapi2_session* session, const dcapi2_host* host) {
		dcapi2_id id = 0;
		host->observe(session, DCAPI2_EV_PM_IN, nullptr, &ChatSeen::observe, &seen, &id);
		host->intercept(session, DCAPI2_EV_PM_OUT, &ChatInterceptor::call, nullptr, &id);
		host->register_command(session, str("doomed"), str(""), [](dcapi2_session*, void*, const dcapi2_command_ctx*) { }, nullptr, &command);
		return DCAPI2_E_FAIL;
	}), Exception);
	EXPECT_FALSE(manager->wants(DCAPI2_EV_PM_IN));
	EXPECT_FALSE(manager->wants(DCAPI2_EV_PM_OUT));
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/doomed"));
	for(const auto& entry: manager->commandList()) EXPECT_NE("doomed", entry.name);
	EXPECT_EQ("", manager->getPlugin(failing->uuid).uuid) << "the failed plugin is not on the list";
}

TEST_F(Dcapi2Test, APluginMayUnsubscribeFromInsideItsOwnCallbacks) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_INTERCEPT);
	struct Context {
		PluginProbe* probe;
		dcapi2_id id = 0;
		std::atomic<int> calls { 0 };
		std::atomic<dcapi2_status> status { 12345 };
	};
	Context observer { &probe }, interceptor { &probe };
	ASSERT_EQ(DCAPI2_OK, probe.host->observe(probe.session, DCAPI2_EV_CHAT_IN, nullptr,
		[](dcapi2_session* session, void* user, int32_t, const void*) {
			auto* c = static_cast<Context*>(user);
			++c->calls;
			c->status = c->probe->host->unsubscribe(session, c->id);
		}, &observer, &observer.id));
	ASSERT_EQ(DCAPI2_OK, probe.host->intercept(probe.session, DCAPI2_EV_CHAT_OUT,
		[](dcapi2_session* session, void* user, int32_t, const void*, dcapi2_intercept_ctx*) -> int32_t {
			auto* c = static_cast<Context*>(user);
			++c->calls;
			c->status = c->probe->host->unsubscribe(session, c->id);
			return DCAPI2_CONSUME;
		}, &interceptor, &interceptor.id));

	string text = "one";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	for(int i = 0; i < 500 && observer.calls == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
	EXPECT_EQ(1, observer.calls);
	EXPECT_EQ(DCAPI2_OK, observer.status.load());
	string again = "two";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, again);
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	EXPECT_EQ(1, observer.calls) << "it is gone";

	string out = "first";
	EXPECT_TRUE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, out));
	EXPECT_EQ(1, interceptor.calls);
	EXPECT_EQ(DCAPI2_OK, interceptor.status.load());
	string out2 = "second";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_OUT, nullptr, nullptr, out2));
	EXPECT_EQ(1, interceptor.calls);
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_OUT));
}

// ---- settings of a plugin -----------------------------------------------------------------------------------------

TEST_F(Dcapi2Test, SettingsRoundTripAndEnforceTheirTypes) {
	auto& probe = start(0);
	const auto* host = probe.host;
	auto* session = probe.session;
	char buffer[64];
	size_t needed = 0;

	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->cfg_get_str(session, str("missing"), buffer, sizeof(buffer), &needed));
	ASSERT_EQ(DCAPI2_OK, host->cfg_set_str(session, str("name"), str("Grüße \xe2\x82\xac")));
	ASSERT_EQ(DCAPI2_OK, host->cfg_get_str(session, str("name"), buffer, sizeof(buffer), &needed));
	EXPECT_EQ("Grüße \xe2\x82\xac", string(buffer));
	EXPECT_EQ(strlen(buffer) + 1, needed);

	// A buffer that is too small is told how big it must be, and is left alone.
	memset(buffer, 'Z', sizeof(buffer));
	EXPECT_EQ(DCAPI2_E_BUFFER, host->cfg_get_str(session, str("name"), buffer, 3, &needed));
	EXPECT_EQ(string("Grüße \xe2\x82\xac").size() + 1, needed);
	EXPECT_EQ('Z', buffer[0]);
	EXPECT_EQ(DCAPI2_E_BUFFER, host->cfg_get_str(session, str("name"), nullptr, 0, &needed));
	std::vector<char> exact(needed);
	EXPECT_EQ(DCAPI2_OK, host->cfg_get_str(session, str("name"), exact.data(), exact.size(), nullptr));

	int64_t number = 0;
	int32_t flag = 7;
	EXPECT_EQ(DCAPI2_E_TYPE, host->cfg_get_i64(session, str("name"), &number));
	EXPECT_EQ(DCAPI2_E_TYPE, host->cfg_get_bool(session, str("name"), &flag));
	ASSERT_EQ(DCAPI2_OK, host->cfg_set_i64(session, str("count"), -9000000000ll));
	ASSERT_EQ(DCAPI2_OK, host->cfg_get_i64(session, str("count"), &number));
	EXPECT_EQ(-9000000000ll, number);
	EXPECT_EQ(DCAPI2_E_TYPE, host->cfg_get_bool(session, str("count"), &flag));
	EXPECT_EQ(DCAPI2_E_TYPE, host->cfg_get_str(session, str("count"), buffer, sizeof(buffer), &needed));
	ASSERT_EQ(DCAPI2_OK, host->cfg_set_bool(session, str("on"), 5));
	ASSERT_EQ(DCAPI2_OK, host->cfg_get_bool(session, str("on"), &flag));
	EXPECT_EQ(1, flag) << "any non-zero value is true";
	ASSERT_EQ(DCAPI2_OK, host->cfg_set_bool(session, str("on"), 0));
	ASSERT_EQ(DCAPI2_OK, host->cfg_get_bool(session, str("on"), &flag));
	EXPECT_EQ(0, flag);
	// A value can change its type by being set again.
	ASSERT_EQ(DCAPI2_OK, host->cfg_set_i64(session, str("name"), 3));
	ASSERT_EQ(DCAPI2_OK, host->cfg_get_i64(session, str("name"), &number));
	EXPECT_EQ(3, number);

	EXPECT_EQ(DCAPI2_E_ARG, host->cfg_get_i64(session, str("count"), nullptr));
	EXPECT_EQ(DCAPI2_E_ARG, host->cfg_get_bool(session, str("count"), nullptr));
	EXPECT_EQ(DCAPI2_OK, host->cfg_remove(session, str("count")));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->cfg_get_i64(session, str("count"), &number));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->cfg_remove(session, str("count")));
}

TEST_F(Dcapi2Test, SettingsRefuseBadKeysValuesAndTooMuch) {
	auto& probe = start(0);
	const auto* host = probe.host;
	auto* session = probe.session;
	for(const string key: { "", "UPPER", "with space", "slash/", "back\\slash", "colon:", "new\nline", "\xc3\xa4" })
		EXPECT_EQ(DCAPI2_E_ARG, host->cfg_set_i64(session, str(key), 1)) << key;
	EXPECT_EQ(DCAPI2_E_ARG, host->cfg_set_i64(session, dcapi2_str { nullptr, 3 }, 1));
	EXPECT_EQ(DCAPI2_E_LIMIT, host->cfg_set_i64(session, str(string(65, 'k')), 1));
	EXPECT_EQ(DCAPI2_OK, host->cfg_set_i64(session, str(string(64, 'k')), 1));

	EXPECT_EQ(DCAPI2_E_ARG, host->cfg_set_str(session, str("bad"), dcapi2_str { "\xff\xfe", 2 }));
	EXPECT_EQ(DCAPI2_E_ARG, host->cfg_set_str(session, str("bad"), dcapi2_str { "a\x01" "b", 3 }));
	EXPECT_EQ(DCAPI2_E_ARG, host->cfg_set_str(session, str("bad"), dcapi2_str { nullptr, 4 }));
	EXPECT_EQ(DCAPI2_OK, host->cfg_set_str(session, str("empty"), dcapi2_str { nullptr, 0 }));
	EXPECT_EQ(DCAPI2_OK, host->cfg_set_str(session, str("limit"), str(string(64 * 1024, 'v'))));
	EXPECT_EQ(DCAPI2_E_LIMIT, host->cfg_set_str(session, str("over"), str(string(64 * 1024 + 1, 'v'))));

	// 256 keys; the key above and the two before count, so make room.
	for(int i = 0; i < 300; ++i) host->cfg_remove(session, str("n" + std::to_string(i)));
	size_t stored = 0;
	for(int i = 0; i < 300; ++i) {
		const auto status = host->cfg_set_i64(session, str("n" + std::to_string(i)), i);
		if(status == DCAPI2_OK) ++stored;
		else EXPECT_EQ(DCAPI2_E_LIMIT, status);
	}
	EXPECT_EQ(256u, stored + 3) << "three keys were already stored";
	EXPECT_EQ(DCAPI2_E_LIMIT, host->cfg_set_i64(session, str("one-too-many"), 1));
	EXPECT_EQ(DCAPI2_OK, host->cfg_set_i64(session, str("n0"), 99)) << "an existing key can still change";
}

TEST_F(Dcapi2Test, SettingsOfAnInProcessPluginSurviveItsRestart) {
	{
		auto& probe = start(0);
		ASSERT_EQ(DCAPI2_OK, probe.host->cfg_set_str(probe.session, str("kept"), str("value")));
		ASSERT_EQ(DCAPI2_OK, probe.host->cfg_set_i64(probe.session, str("number"), 42));
		probe.stop();
	}
	probes.clear();
	auto& again = start(0);
	char buffer[16];
	size_t needed = 0;
	ASSERT_EQ(DCAPI2_OK, again.host->cfg_get_str(again.session, str("kept"), buffer, sizeof(buffer), &needed));
	EXPECT_EQ("value", string(buffer));
	int64_t number = 0;
	ASSERT_EQ(DCAPI2_OK, again.host->cfg_get_i64(again.session, str("number"), &number));
	EXPECT_EQ(42, number);
}

// ---- commands -----------------------------------------------------------------------------------------------------

TEST_F(Dcapi2Test, CommandsAreCalledOnTheCallerAndGoWithThePlugin) {
	auto& probe = start(0);
	struct Calls {
		std::mutex mutex;
		vector<std::tuple<string, string, uint64_t, uint64_t>> seen;
		std::thread::id thread;
	} calls;
	const auto fn = [](dcapi2_session*, void* user, const dcapi2_command_ctx* ctx) {
		auto* c = static_cast<Calls*>(user);
		std::lock_guard<std::mutex> lock(c->mutex);
		c->seen.emplace_back(textOf(ctx->name), textOf(ctx->args), ctx->hub, ctx->user);
		c->thread = std::this_thread::get_id();
	};
	dcapi2_id id = 0;
	ASSERT_EQ(DCAPI2_OK, probe.host->register_command(probe.session, str("Hello"), str("Says hello"), fn, &calls, &id));
	EXPECT_EQ(PluginIdKind::Command, pluginIdKind(id));
	const auto list = manager->commandList();
	ASSERT_EQ(1u, list.size());
	EXPECT_EQ("hello", list[0].name) << "names are lower case";
	EXPECT_EQ("Says hello", list[0].help);
	EXPECT_EQ("Probe", list[0].owner);

	EXPECT_TRUE(manager->onChatCommand(nullptr, "/hello"));
	EXPECT_TRUE(manager->onChatCommand(nullptr, "/HELLO   two words \t "));
	EXPECT_EQ(std::this_thread::get_id(), calls.thread) << "a command runs on the thread that typed it";
	{
		std::lock_guard<std::mutex> lock(calls.mutex);
		ASSERT_EQ(2u, calls.seen.size());
		EXPECT_EQ(std::make_tuple(string("hello"), string(""), uint64_t(0), uint64_t(0)), calls.seen[0]);
		EXPECT_EQ("two words", std::get<1>(calls.seen[1]));
	}
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/unknown"));
	EXPECT_FALSE(manager->onChatCommand(nullptr, "hello"));
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/"));
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/hello2"));
	EXPECT_FALSE(manager->onChatCommand(nullptr, ""));

	// A name is taken by the first plugin.
	auto& other = start(0);
	dcapi2_id again = 0;
	EXPECT_EQ(DCAPI2_E_EXISTS, other.host->register_command(other.session, str("hello"), str(""), fn, &calls, &again));
	EXPECT_EQ(DCAPI2_E_EXISTS, probe.host->register_command(probe.session, str("hello"), str(""), fn, &calls, &again));
	for(const string& name: std::vector<string> { "", "has space", "slash/", "ünï", "dot.", string(33, 'a') })
		EXPECT_NE(DCAPI2_OK, probe.host->register_command(probe.session, str(name), str(""), fn, &calls, &again)) << name;
	EXPECT_EQ(DCAPI2_OK, probe.host->register_command(probe.session, str("with-dash_1"), str(""), fn, &calls, &again));
	EXPECT_EQ(DCAPI2_E_ARG, probe.host->register_command(probe.session, str("nofn"), str(""), nullptr, &calls, &again));

	// One plugin cannot remove what another registered.
	EXPECT_EQ(DCAPI2_E_STALE, other.host->unregister_command(other.session, id));
	EXPECT_EQ(DCAPI2_OK, probe.host->unregister_command(probe.session, id));
	EXPECT_EQ(DCAPI2_E_STALE, probe.host->unregister_command(probe.session, id));
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/hello"));
	EXPECT_EQ(DCAPI2_OK, other.host->register_command(other.session, str("hello"), str(""), fn, &calls, &again)) << "the name is free again";

	probe.stop();
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/with-dash_1"));
}

TEST_F(Dcapi2Test, ACommandIsLimitedToSixtyFourPerPlugin) {
	auto& probe = start(0);
	const auto fn = [](dcapi2_session*, void*, const dcapi2_command_ctx*) { };
	for(int i = 0; i < 64; ++i) {
		dcapi2_id id = 0;
		ASSERT_EQ(DCAPI2_OK, probe.host->register_command(probe.session, str("c" + std::to_string(i)), str(""), fn, nullptr, &id)) << i;
	}
	dcapi2_id id = 0;
	EXPECT_EQ(DCAPI2_E_LIMIT, probe.host->register_command(probe.session, str("c64"), str(""), fn, nullptr, &id));
}

// ---- decorating chat ----------------------------------------------------------------------------------------------

TEST_F(Dcapi2Test, DecorationsAreValidatedAndApplied) {
	auto& probe = start(DCAPI2_CAP_CHAT_INTERCEPT);
	DecorateInterceptor decorate;
	std::vector<dcapi2_status> answers;
	uint32_t flagsSeen = ~0u;
	decorate.decide = [&](const dcapi2_decorate_event& event, dcapi2_intercept_ctx* ctx) {
		flagsSeen = event.flags;
		answers.clear();
		answers.push_back(ctx->style(ctx, 0, 5, DCAPI2_STYLE_BOLD, 0));                                  // hello
		answers.push_back(ctx->link(ctx, 6, 11, str("https://example.com/a?b=c&d=e")));                  // world
		answers.push_back(ctx->style(ctx, 6, 11, DCAPI2_STYLE_COLOR, 0xFF8000));
		// Refused:
		answers.push_back(ctx->style(ctx, 5, 5, DCAPI2_STYLE_BOLD, 0));                                  // empty range
		answers.push_back(ctx->style(ctx, 6, 5, DCAPI2_STYLE_BOLD, 0));                                  // reversed
		answers.push_back(ctx->style(ctx, 0, 12, DCAPI2_STYLE_BOLD, 0));                                 // past the end
		answers.push_back(ctx->style(ctx, 0, 5, 0, 0));                                                  // no such style
		answers.push_back(ctx->style(ctx, 0, 5, 99, 0));
		answers.push_back(ctx->style(ctx, 0, 5, DCAPI2_STYLE_COLOR, 0x1000000));                          // not a color
		answers.push_back(ctx->link(ctx, 0, 5, str("javascript:alert(1)")));
		answers.push_back(ctx->link(ctx, 0, 5, str("file:///c:/windows")));
		answers.push_back(ctx->link(ctx, 0, 5, str("https://example.com/\"onmouseover=\"x")));
		answers.push_back(ctx->link(ctx, 0, 5, str("https://example.com/ with space")));
		answers.push_back(ctx->link(ctx, 0, 5, str("")));
		answers.push_back(ctx->link(ctx, 0, 5, str("example.com")));
		answers.push_back(ctx->link(ctx, 0, 5, str("https://example.com/" + string(2100, 'a'))));
		answers.push_back(ctx->set_text(ctx, str("x")));                                                 // not while decorating
		answers.push_back(ctx->set_bytes(ctx, bytes("x")));
		return DCAPI2_PASS;
	};
	intercept(probe, DCAPI2_EV_CHAT_DECORATE, &DecorateInterceptor::call, &decorate);

	Tagger tagger(string("hello world"));
	manager->decorate(tagger, nullptr, false);
	ASSERT_EQ(18u, answers.size());
	EXPECT_EQ(DCAPI2_OK, answers[0]);
	EXPECT_EQ(DCAPI2_OK, answers[1]);
	EXPECT_EQ(DCAPI2_OK, answers[2]);
	for(size_t i = 3; i < 16; ++i) EXPECT_EQ(DCAPI2_E_ARG, answers[i]) << i;
	EXPECT_EQ(DCAPI2_E_TYPE, answers[16]);
	EXPECT_EQ(DCAPI2_E_TYPE, answers[17]);
	EXPECT_EQ(0u, flagsSeen);
	string scratch;
	const auto merged = tagger.merge(scratch);
	EXPECT_NE(string::npos, merged.find("<b >hello</b>")) << merged;
	EXPECT_NE(string::npos, merged.find("href=\"https://example.com/a?b=c&amp;d=e\"")) << merged;
	EXPECT_NE(string::npos, merged.find("color: #ff8000")) << merged;
	EXPECT_EQ(string::npos, merged.find("javascript")) << merged;

	// The program's own lines are marked as such.
	Tagger system(string("hello world"));
	manager->decorate(system, nullptr, true);
	EXPECT_EQ(static_cast<uint32_t>(DCAPI2_CHATF_SYSTEM), flagsSeen);
}

TEST_F(Dcapi2Test, DecorationOffsetsAreBytesOfUtf8AndReplacementsDoNotOverlap) {
	auto& probe = start(DCAPI2_CAP_CHAT_INTERCEPT);
	DecorateInterceptor decorate;
	std::vector<dcapi2_status> answers;
	decorate.decide = [&](const dcapi2_decorate_event&, dcapi2_intercept_ctx* ctx) {
		// "ä" is two bytes: [0,2) is the letter; 1 is in the middle of it.
		answers.push_back(ctx->style(ctx, 0, 2, DCAPI2_STYLE_ITALIC, 0));
		answers.push_back(ctx->style(ctx, 1, 3, DCAPI2_STYLE_ITALIC, 0));
		answers.push_back(ctx->style(ctx, 2, 3, DCAPI2_STYLE_STRIKE, 0));
		answers.push_back(ctx->style(ctx, 3, 4, DCAPI2_STYLE_CODE, 0));
		answers.push_back(ctx->replace_range(ctx, 2, 3, str("BEE")));
		answers.push_back(ctx->replace_range(ctx, 2, 4, str("overlaps")));      // overlaps the replacement before
		answers.push_back(ctx->replace_range(ctx, 4, 5, str("\xff")));          // not UTF-8
		answers.push_back(ctx->replace_range(ctx, 4, 5, str(string(4097, 'x'))));
		answers.push_back(ctx->replace_range(ctx, 4, 5, str("D")));
		return DCAPI2_PASS;
	};
	intercept(probe, DCAPI2_EV_CHAT_DECORATE, &DecorateInterceptor::call, &decorate);
	Tagger tagger(string("\xc3\xa4" "bcd"));          // "äbcd": 5 bytes
	manager->decorate(tagger, nullptr, false);
	ASSERT_EQ(9u, answers.size());
	EXPECT_EQ(DCAPI2_OK, answers[0]);
	EXPECT_EQ(DCAPI2_E_ARG, answers[1]);
	EXPECT_EQ(DCAPI2_OK, answers[2]);
	EXPECT_EQ(DCAPI2_OK, answers[3]);
	EXPECT_EQ(DCAPI2_OK, answers[4]);
	EXPECT_EQ(DCAPI2_E_ARG, answers[5]);
	EXPECT_EQ(DCAPI2_E_ARG, answers[6]);
	EXPECT_EQ(DCAPI2_E_ARG, answers[7]);
	EXPECT_EQ(DCAPI2_OK, answers[8]);
	string scratch;
	const auto merged = tagger.merge(scratch);
	EXPECT_NE(string::npos, merged.find("<i >\xc3\xa4</i>")) << merged;
	EXPECT_NE(string::npos, merged.find("BEE")) << merged;
	EXPECT_EQ(string::npos, merged.find("overlaps")) << merged;
	EXPECT_EQ(string::npos, merged.find('b')) << "the replaced letter is gone: " << merged;
	EXPECT_NE(string::npos, merged.find('c')) << "the letter that was only styled stays: " << merged;
	EXPECT_EQ('D', merged.back()) << "the last letter was replaced by a capital: " << merged;
}

TEST_F(Dcapi2Test, ADecorationInterceptorCannotAddMoreThanFiveHundredTwelveOperations) {
	auto& probe = start(DCAPI2_CAP_CHAT_INTERCEPT);
	DecorateInterceptor decorate;
	size_t accepted = 0;
	dcapi2_status last = DCAPI2_OK;
	decorate.decide = [&](const dcapi2_decorate_event&, dcapi2_intercept_ctx* ctx) {
		for(int i = 0; i < 600; ++i) {
			last = ctx->style(ctx, 0, 1, DCAPI2_STYLE_BOLD, 0);
			if(last == DCAPI2_OK) ++accepted;
		}
		return DCAPI2_PASS;
	};
	intercept(probe, DCAPI2_EV_CHAT_DECORATE, &DecorateInterceptor::call, &decorate);
	Tagger tagger(string("text"));
	manager->decorate(tagger, nullptr, false);
	EXPECT_EQ(512u, accepted);
	EXPECT_EQ(DCAPI2_E_LIMIT, last);
}

TEST_F(Dcapi2Test, NobodyIsAskedToDecorateWhenNobodyListensOrTheTextIsTooBig) {
	auto& probe = start(DCAPI2_CAP_CHAT_INTERCEPT);
	DecorateInterceptor decorate;
	intercept(probe, DCAPI2_EV_CHAT_DECORATE, &DecorateInterceptor::call, &decorate);
	Tagger empty{string()};
	manager->decorate(empty, nullptr, false);
	Tagger huge{string(256 * 1024 + 1, 'x')};
	manager->decorate(huge, nullptr, false);
	EXPECT_EQ(0, decorate.calls);
	{
		PluginSuppress suppress;
		Tagger text{string("some text")};
		manager->decorate(text, nullptr, false);
	}
	EXPECT_EQ(0, decorate.calls);
	Tagger text{string("some text")};
	manager->decorate(text, nullptr, false);
	EXPECT_EQ(1, decorate.calls);
}

// ---- timers, the interface, the report of lost events -----------------------------------------------------------

TEST_F(Dcapi2Test, TimerEventsReachObserversWithoutAnyCapability) {
	auto& probe = start(0);
	struct Ticks {
		std::mutex mutex;
		std::condition_variable changed;
		vector<std::pair<int32_t, uint64_t>> seen;
		vector<uint64_t> utc;
	} ticks;
	const auto fn = [](dcapi2_session*, void* user, int32_t event, const void* payload) {
		auto* t = static_cast<Ticks*>(user);
		const auto* ev = static_cast<const dcapi2_timer_event*>(payload);
		std::lock_guard<std::mutex> lock(t->mutex);
		t->seen.emplace_back(event, ev->tick);
		t->utc.push_back(ev->utc);
		t->changed.notify_all();
	};
	observe(probe, DCAPI2_EV_TIMER_SECOND, fn, &ticks);
	observe(probe, DCAPI2_EV_TIMER_MINUTE, fn, &ticks);
	TimerManager::getInstance()->fire(TimerManagerListener::Second(), 5000);
	TimerManager::getInstance()->fire(TimerManagerListener::Minute(), 60000);
	std::unique_lock<std::mutex> lock(ticks.mutex);
	ASSERT_TRUE(ticks.changed.wait_for(lock, std::chrono::seconds(10), [&] { return ticks.seen.size() >= 2; }));
	EXPECT_EQ(std::make_pair(static_cast<int32_t>(DCAPI2_EV_TIMER_SECOND), uint64_t(5000)), ticks.seen[0]);
	EXPECT_EQ(std::make_pair(static_cast<int32_t>(DCAPI2_EV_TIMER_MINUTE), uint64_t(60000)), ticks.seen[1]);
	EXPECT_GT(ticks.utc[0], 1700000000u) << "seconds since 1970";
}

TEST_F(Dcapi2Test, UiReadyIsAStateThatLateSubscribersAlsoGet) {
	manager->setUiHost(&ui);
	auto& early = start(0);
	auto& late = start(0);
	struct Seen {
		std::atomic<int> count { 0 };
		std::atomic<uint32_t> flags { 0 };
	} a, b;
	const auto fn = [](dcapi2_session*, void* user, int32_t, const void* payload) {
		auto* s = static_cast<Seen*>(user);
		s->flags = static_cast<const dcapi2_ui_event*>(payload)->flags;
		++s->count;
	};
	observe(early, DCAPI2_EV_UI_READY, fn, &a);
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	EXPECT_EQ(0, a.count) << "the interface is not up yet";
	manager->uiReady();
	manager->uiReady();       // told once
	for(int i = 0; i < 500 && a.count == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
	EXPECT_EQ(1, a.count);
	EXPECT_EQ(static_cast<uint32_t>(DCAPI2_UIF_WIN32), a.flags.load());
	observe(late, DCAPI2_EV_UI_READY, fn, &b);
	for(int i = 0; i < 500 && b.count == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
	EXPECT_EQ(1, b.count) << "a plugin that starts after the interface is up is told at once";
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	EXPECT_EQ(1, a.count);
	EXPECT_EQ(1, b.count);
}

TEST_F(Dcapi2Test, TheUiExtensionIsOnlyOfferedWithAnInterfaceAndACapabilityThatNeedsIt) {
	auto& withMenu = start(DCAPI2_CAP_UI_MENU);
	auto& nothing = start(0);
	auto& native = start(DCAPI2_CAP_UI_NATIVE);
	EXPECT_EQ(nullptr, withMenu.host->extension(withMenu.session, DCAPI2_EXT_UI, 1)) << "no interface in this program";
	manager->setUiHost(&ui);
	const auto* table = static_cast<const dcapi2_ui*>(withMenu.host->extension(withMenu.session, DCAPI2_EXT_UI, 1));
	ASSERT_NE(nullptr, table);
	EXPECT_EQ(sizeof(dcapi2_ui), table->size);
	EXPECT_EQ(1u, table->version);
	EXPECT_NE(nullptr, table->menu_add);
	EXPECT_NE(nullptr, table->log_open);
	EXPECT_EQ(nullptr, withMenu.host->extension(withMenu.session, DCAPI2_EXT_UI, 2)) << "a newer table than the host has";
	EXPECT_EQ(nullptr, withMenu.host->extension(withMenu.session, "dcapi2.nothing", 1));
	EXPECT_EQ(nullptr, withMenu.host->extension(withMenu.session, nullptr, 1));
	EXPECT_EQ(nullptr, nothing.host->extension(nothing.session, DCAPI2_EXT_UI, 1)) << "none of the three capabilities of the extension";
	EXPECT_EQ(nullptr, withMenu.host->extension(withMenu.session, DCAPI2_EXT_UI_WIN32, 1)) << "needs ui.native";

	const auto* win = static_cast<const dcapi2_ui_win32*>(native.host->extension(native.session, DCAPI2_EXT_UI_WIN32, 1));
	ASSERT_NE(nullptr, win);
	EXPECT_EQ(reinterpret_cast<void*>(static_cast<uintptr_t>(0x1234)), win->main_window(native.session));
	ui.flags = DCAPI2_UIF_QT6;
	EXPECT_EQ(nullptr, native.host->extension(native.session, DCAPI2_EXT_UI_WIN32, 1)) << "this interface is not Windows";
	EXPECT_EQ(nullptr, withMenu.host->extension(withMenu.session, DCAPI2_EXT_UI_WIN32, 1));
}

TEST_F(Dcapi2Test, PostedWorkRunsOnTheInterfaceThreadOnlyWhileThePluginRuns) {
	manager->setUiHost(&ui);
	auto& probe = start(DCAPI2_CAP_UI_NATIVE);
	const auto* win = static_cast<const dcapi2_ui_win32*>(probe.host->extension(probe.session, DCAPI2_EXT_UI_WIN32, 1));
	ASSERT_NE(nullptr, win);
	static std::atomic<int> ran;
	ran = 0;
	EXPECT_EQ(DCAPI2_OK, win->post(probe.session, [](void* user) { ran += *static_cast<int*>(user); }, new int(3)));
	EXPECT_EQ(DCAPI2_E_ARG, win->post(probe.session, nullptr, nullptr));
	EXPECT_EQ(0, ran) << "later, not now";
	ui.runPosted();
	EXPECT_EQ(3, ran);

	EXPECT_EQ(DCAPI2_OK, win->post(probe.session, [](void*) { ++ran; }, nullptr));
	probe.stop();
	ui.runPosted();
	EXPECT_EQ(3, ran) << "work posted by a plugin that has stopped is dropped";
}

TEST_F(Dcapi2Test, MenusAreListedActivatedAndRemovedWithThePlugin) {
	manager->setUiHost(&ui);
	auto& probe = start(DCAPI2_CAP_UI_MENU);
	const auto* table = static_cast<const dcapi2_ui*>(probe.host->extension(probe.session, DCAPI2_EXT_UI, 1));
	ASSERT_NE(nullptr, table);
	struct Hit { std::atomic<int> count { 0 }; dcapi2_id item = 0, hub = 0, user = 0; std::thread::id thread; } hit;
	const auto fn = [](dcapi2_session*, void* user, const dcapi2_menu_ctx* ctx) {
		auto* h = static_cast<Hit*>(user);
		h->item = ctx->item;
		h->hub = ctx->hub;
		h->user = ctx->user;
		h->thread = std::this_thread::get_id();
		++h->count;
	};
	dcapi2_menu_item item {};
	item.size = sizeof(item);
	item.menu = DCAPI2_MENU_PLUGINS;
	item.label = str("Say hello");
	item.fn = fn;
	item.user = &hit;
	dcapi2_id id = 0;
	const int changesBefore = ui.changes;
	ASSERT_EQ(DCAPI2_OK, table->menu_add(probe.session, &item, &id));
	EXPECT_GT(ui.changes, changesBefore) << "the interface is told to rebuild its menus";
	EXPECT_EQ(PluginIdKind::Menu, pluginIdKind(id));

	item.menu = DCAPI2_MENU_USER;
	item.label = str("For a user");
	dcapi2_id userItem = 0;
	ASSERT_EQ(DCAPI2_OK, table->menu_add(probe.session, &item, &userItem));

	auto items = manager->menuItems(DCAPI2_MENU_PLUGINS);
	ASSERT_EQ(1u, items.size());
	EXPECT_EQ("Say hello", items[0].label);
	EXPECT_EQ(id, items[0].id);
	EXPECT_EQ(probe.uuid, items[0].owner);
	EXPECT_EQ("Probe", items[0].ownerName);
	EXPECT_EQ(1u, manager->menuItems(DCAPI2_MENU_USER).size());
	EXPECT_TRUE(manager->menuItems(DCAPI2_MENU_HUB).empty());

	EXPECT_TRUE(manager->activateMenuItem(id, 11, 22));
	EXPECT_EQ(1, hit.count);
	EXPECT_EQ(id, hit.item);
	EXPECT_EQ(11u, hit.hub);
	EXPECT_EQ(22u, hit.user);
	EXPECT_EQ(std::this_thread::get_id(), hit.thread) << "a menu item runs on the interface thread that chose it";
	EXPECT_FALSE(manager->activateMenuItem(id + 12345, 0, 0));
	EXPECT_FALSE(manager->activateMenuItem(0, 0, 0));

	// Labels and arguments.
	for(const string& label: std::vector<string> { "", "two\nlines", "tab\there", string(65, 'x') }) {
		item.menu = DCAPI2_MENU_PLUGINS;
		item.label = str(label);
		EXPECT_NE(DCAPI2_OK, table->menu_add(probe.session, &item, &id)) << label;
	}
	item.label = str("fine");
	item.menu = 0;
	EXPECT_EQ(DCAPI2_E_ARG, table->menu_add(probe.session, &item, &id));
	item.menu = 4;
	EXPECT_EQ(DCAPI2_E_ARG, table->menu_add(probe.session, &item, &id));
	item.menu = DCAPI2_MENU_PLUGINS;
	item.fn = nullptr;
	EXPECT_EQ(DCAPI2_E_ARG, table->menu_add(probe.session, &item, &id));
	item.fn = fn;
	item.icon = str("../../outside.png");
	EXPECT_EQ(DCAPI2_E_ARG, table->menu_add(probe.session, &item, &id)) << "an icon is a file name in the plugin's folder";
	item.icon = str("");
	item.size = 8;
	EXPECT_EQ(DCAPI2_E_ARG, table->menu_add(probe.session, &item, &id)) << "a struct that is too small to hold the callback";

	EXPECT_EQ(DCAPI2_OK, table->menu_remove(probe.session, userItem));
	EXPECT_EQ(DCAPI2_E_STALE, table->menu_remove(probe.session, userItem));
	EXPECT_TRUE(manager->menuItems(DCAPI2_MENU_USER).empty());
	probe.stop();
	EXPECT_TRUE(manager->menuItems(DCAPI2_MENU_PLUGINS).empty());
	EXPECT_FALSE(manager->activateMenuItem(id, 0, 0));
}

TEST_F(Dcapi2Test, MenuItemsAreLimited) {
	manager->setUiHost(&ui);
	auto& probe = start(DCAPI2_CAP_UI_MENU);
	const auto* table = static_cast<const dcapi2_ui*>(probe.host->extension(probe.session, DCAPI2_EXT_UI, 1));
	ASSERT_NE(nullptr, table);
	dcapi2_menu_item item {};
	item.size = sizeof(item);
	item.menu = DCAPI2_MENU_PLUGINS;
	item.fn = [](dcapi2_session*, void*, const dcapi2_menu_ctx*) { };
	size_t added = 0;
	dcapi2_status last = DCAPI2_OK;
	for(int i = 0; i < 40; ++i) {
		const auto label = "Item " + std::to_string(i);
		item.label = str(label);
		dcapi2_id id = 0;
		last = table->menu_add(probe.session, &item, &id);
		if(last == DCAPI2_OK) ++added;
	}
	EXPECT_EQ(32u, added);
	EXPECT_EQ(DCAPI2_E_LIMIT, last);
}

TEST_F(Dcapi2Test, LogViewsNotificationsAndSoundsAreLimitedAndClosedWithThePlugin) {
	manager->setUiHost(&ui);
	auto& probe = start(DCAPI2_CAP_UI_VIEW | DCAPI2_CAP_UI_NOTIFY);
	const auto* table = static_cast<const dcapi2_ui*>(probe.host->extension(probe.session, DCAPI2_EXT_UI, 1));
	ASSERT_NE(nullptr, table);

	dcapi2_id view = 0;
	ASSERT_EQ(DCAPI2_OK, table->log_open(probe.session, str("Trace"), &view));
	EXPECT_EQ(PluginIdKind::View, pluginIdKind(view));
	auto log = ui.log(view);
	EXPECT_EQ("Trace", log.title);
	EXPECT_EQ(probe.uuid, log.owner);
	EXPECT_EQ("Probe", log.ownerName);
	EXPECT_EQ(DCAPI2_OK, table->log_append(probe.session, view, DCAPI2_SEV_WARNING, str("careful")));
	EXPECT_EQ(DCAPI2_E_ARG, table->log_append(probe.session, view, 9, str("bad severity")));
	EXPECT_EQ(DCAPI2_E_ARG, table->log_append(probe.session, view, DCAPI2_SEV_INFO, dcapi2_str { "\xff", 1 }));
	EXPECT_EQ(DCAPI2_E_LIMIT, table->log_append(probe.session, view, DCAPI2_SEV_INFO, str(string(4097, 'x'))));
	EXPECT_EQ(DCAPI2_E_STALE, table->log_append(probe.session, view + 99, DCAPI2_SEV_INFO, str("nowhere")));
	EXPECT_EQ(DCAPI2_E_STALE, table->log_append(probe.session, 0, DCAPI2_SEV_INFO, str("nowhere")));
	log = ui.log(view);
	ASSERT_EQ(1u, log.lines.size());
	EXPECT_EQ(std::make_pair(static_cast<int>(DCAPI2_SEV_WARNING), string("careful")), log.lines[0]);
	EXPECT_EQ(DCAPI2_E_ARG, table->log_open(probe.session, str(""), &view));
	EXPECT_EQ(DCAPI2_E_ARG, table->log_open(probe.session, str("x"), nullptr));

	// At most 500 lines a second.
	int accepted = 0, refused = 0;
	for(int i = 0; i < 700; ++i) {
		const auto status = table->log_append(probe.session, view, DCAPI2_SEV_INFO, str("flood"));
		if(status == DCAPI2_OK) { ++accepted; } else { EXPECT_EQ(DCAPI2_E_LIMIT, status); ++refused; }
	}
	EXPECT_GT(refused, 0);
	EXPECT_LE(accepted, 500 + 1);

	// At most eight views.
	vector<dcapi2_id> views { view };
	for(int i = 0; i < 7; ++i) {
		dcapi2_id more = 0;
		ASSERT_EQ(DCAPI2_OK, table->log_open(probe.session, str("View " + std::to_string(i)), &more));
		views.push_back(more);
	}
	dcapi2_id ninth = 0;
	EXPECT_EQ(DCAPI2_E_LIMIT, table->log_open(probe.session, str("One too many"), &ninth));
	EXPECT_EQ(DCAPI2_OK, table->log_close(probe.session, views.back()));
	EXPECT_EQ(DCAPI2_E_STALE, table->log_close(probe.session, views.back()));
	EXPECT_TRUE(ui.log(views.back()).closed);

	// Five notifications in ten seconds.
	int notified = 0;
	for(int i = 0; i < 8; ++i) {
		const auto status = table->notify(probe.session, str("Title"), str("Text " + std::to_string(i)));
		if(status == DCAPI2_OK) { ++notified; } else { EXPECT_EQ(DCAPI2_E_LIMIT, status); }
	}
	EXPECT_EQ(5, notified);
	{
		std::lock_guard<std::mutex> lock(ui.mutex);
		ASSERT_EQ(5u, ui.notices.size());
		EXPECT_EQ("Probe: Title", ui.notices[0].first) << "the notice says whose it is";
	}

	// Sounds are files of the plugin.
	EXPECT_EQ(DCAPI2_E_ARG, table->play_sound(probe.session, str("../outside.wav")));
	EXPECT_EQ(DCAPI2_E_ARG, table->play_sound(probe.session, str("a/b.wav")));
	EXPECT_EQ(DCAPI2_E_ARG, table->play_sound(probe.session, str("")));

	// When the plugin stops, its views are closed.
	probe.stop();
	for(const auto id: views) EXPECT_TRUE(ui.log(id).closed) << id;
}

TEST_F(Dcapi2Test, ALogKeepsItsNewestLinesUntilItIsClosed) {
	PluginLogs logs(3, 0);
	EXPECT_TRUE(logs.open(7, "{a}", "Alpha", "Trace"));
	EXPECT_FALSE(logs.open(7, "{b}", "Beta", "Other")) << "an ID is one log";
	EXPECT_TRUE(logs.open(9, "{a}", "Alpha", "Errors"));
	EXPECT_TRUE(logs.open(8, "{b}", "Beta", "Trace"));
	EXPECT_EQ((vector<std::pair<uint64_t, string>> { { 7, "Trace" }, { 9, "Errors" } }), logs.of("{a}"));
	EXPECT_TRUE(logs.of("{c}").empty());

	const auto ends = [](const string& line, const string& end) {
		return line.size() > end.size() && line[0] == '[' && line.compare(line.size() - end.size(), end.size(), end) == 0;
	};
	const auto* line = logs.append(7, DCAPI2_SEV_INFO, "one");
	ASSERT_NE(nullptr, line);
	EXPECT_TRUE(ends(*line, "] one")) << *line;
	EXPECT_TRUE(ends(*logs.append(7, DCAPI2_SEV_WARNING, "two"), "] Warning: two"));
	EXPECT_TRUE(ends(*logs.append(7, DCAPI2_SEV_ERROR, "three"), "] Error: three"));
	EXPECT_TRUE(ends(*logs.append(7, DCAPI2_SEV_INFO, "four"), "] four"));
	const auto* log = logs.find(7);
	ASSERT_NE(nullptr, log);
	EXPECT_EQ("Alpha", log->ownerName);
	ASSERT_EQ(3u, log->lines.size()) << "the oldest line went";
	EXPECT_TRUE(ends(log->lines.front(), "] Warning: two"));
	EXPECT_EQ(log->lines[0].size() + log->lines[1].size() + log->lines[2].size(), log->bytes);
	EXPECT_TRUE(logs.find(9)->lines.empty());

	EXPECT_TRUE(logs.close(7));
	EXPECT_FALSE(logs.close(7));
	EXPECT_EQ(nullptr, logs.find(7));
	EXPECT_EQ(nullptr, logs.append(7, DCAPI2_SEV_INFO, "late"));
	EXPECT_EQ(1u, logs.of("{a}").size());

	// A limit in bytes; a line that is longer than that is kept while it is the newest.
	PluginLogs small(0, 100);
	small.open(1, "{a}", "Alpha", "Trace");
	for(int i = 0; i < 50; ++i) small.append(1, DCAPI2_SEV_INFO, "line " + std::to_string(i));
	EXPECT_LE(small.find(1)->bytes, 100u);
	EXPECT_GT(small.find(1)->lines.size(), 1u);
	EXPECT_TRUE(ends(small.find(1)->lines.back(), "] line 49"));
	small.append(1, DCAPI2_SEV_INFO, string(4096, 'x'));
	EXPECT_EQ(1u, small.find(1)->lines.size());
	small.append(1, DCAPI2_SEV_INFO, "after");
	EXPECT_EQ(1u, small.find(1)->lines.size());
	EXPECT_TRUE(ends(small.find(1)->lines.back(), "] after"));
}

TEST_F(Dcapi2Test, ASoundThatIsInThePluginsFolderIsPlayed) {
	manager->setUiHost(&ui);
	auto& probe = start(DCAPI2_CAP_UI_NOTIFY);
	const auto* table = static_cast<const dcapi2_ui*>(probe.host->extension(probe.session, DCAPI2_EXT_UI, 1));
	ASSERT_NE(nullptr, table);
	EXPECT_EQ(DCAPI2_E_NOTFOUND, table->play_sound(probe.session, str("beep.wav")));
	dcapi2_host_info hostInfo {};
	hostInfo.size = sizeof(hostInfo);
	ASSERT_EQ(DCAPI2_OK, probe.host->host_info(probe.session, &hostInfo));
	const auto sound = textOf(hostInfo.data_dir) + "beep.wav";
	{ File file(sound, File::WRITE, File::CREATE | File::TRUNCATE); file.write(string("RIFF")); }
	EXPECT_EQ(DCAPI2_OK, table->play_sound(probe.session, str("beep.wav")));
	std::lock_guard<std::mutex> lock(ui.mutex);
	ASSERT_EQ(1u, ui.sounds.size());
	EXPECT_EQ(sound, ui.sounds[0]);
}

TEST_F(Dcapi2Test, HubsCanBeOpenedOnlyByTheInterfaceAndOnlyWithAKnownScheme) {
	auto& probe = start(DCAPI2_CAP_HUB_CONTROL);
	dcapi2_id hub = 77;
	EXPECT_EQ(DCAPI2_E_UNSUPPORTED, probe.host->hub_connect(probe.session, str("adc://example.test:411"), str("nick"), &hub))
		<< "the daemon has no interface to open a hub window in";
	manager->setUiHost(&ui);
	ASSERT_EQ(DCAPI2_OK, probe.host->hub_connect(probe.session, str("adc://example.test:411"), str("nick"), &hub));
	EXPECT_EQ(0u, hub) << "the hub shows up with a hub.online event, not here";
	ASSERT_EQ(DCAPI2_OK, probe.host->hub_connect(probe.session, str("ADCS://example.test"), str(""), nullptr));
	for(const string url: { "", "http://example.test", "file:///etc/passwd", "adc://", "example.test:411", "adc://a b",
		"adc://a\r\nb", "javascript:alert(1)" })
		EXPECT_EQ(DCAPI2_E_ARG, probe.host->hub_connect(probe.session, str(url), str("nick"), &hub)) << url;
	{
		std::lock_guard<std::mutex> lock(ui.mutex);
		ASSERT_EQ(2u, ui.connects.size());
		EXPECT_EQ("adc://example.test:411", ui.connects[0].first);
		EXPECT_EQ("nick", ui.connects[0].second);
	}

	// Twenty hubs in ten seconds (a plugin that loops would otherwise fill the screen with windows).
	const auto begin = std::chrono::steady_clock::now();
	int opened = 2;
	for(int i = 0; i < 30; ++i) {
		const auto status = probe.host->hub_connect(probe.session, str("adc://example.test:" + std::to_string(500 + i)), str("nick"), &hub);
		if(status == DCAPI2_OK) ++opened; else EXPECT_EQ(DCAPI2_E_LIMIT, status);
	}
	if(std::chrono::steady_clock::now() - begin < std::chrono::seconds(5)) {
		EXPECT_EQ(20, opened);
		std::lock_guard<std::mutex> lock(ui.mutex);
		EXPECT_EQ(20u, ui.connects.size()) << "a refused call opened nothing";
	}
}

// ---- falling behind and stopping ---------------------------------------------------------------------------------

namespace {
/** An observer that holds the dispatcher thread until the test lets go. */
struct Blocker {
	std::mutex mutex;
	std::condition_variable changed;
	bool release = false;
	std::atomic<uint64_t> received { 0 }, reportedDropped { 0 }, reports { 0 };
	std::atomic<bool> finished { false };
	bool blockFirst = true;

	static void observe(dcapi2_session*, void* user, int32_t event, const void* payload) {
		auto* self = static_cast<Blocker*>(user);
		if(event == DCAPI2_EV_DROPPED) {
			const auto* report = static_cast<const dcapi2_dropped_event*>(payload);
			self->reportedDropped += report->dropped;
			++self->reports;
			return;
		}
		const auto n = self->received++;
		if(n == 0 && self->blockFirst) {
			std::unique_lock<std::mutex> lock(self->mutex);
			self->changed.wait(lock, [&] { return self->release; });
		}
		self->finished = true;
	}
	void let() {
		std::lock_guard<std::mutex> lock(mutex);
		release = true;
		changed.notify_all();
	}
};
}

TEST_F(Dcapi2Test, EventsAreDroppedWhenAnObserverFallsBehindAndTheLossIsReportedExactly) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	Blocker blocker;
	observe(probe, DCAPI2_EV_CHAT_IN, &Blocker::observe, &blocker);
	const uint64_t posted = 25000;
	string first = "first";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, first);
	for(int i = 0; i < 1000 && blocker.received == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	ASSERT_EQ(1u, blocker.received.load()) << "the first event is inside the callback, which does not return";
	for(uint64_t i = 1; i < posted; ++i) {
		string text = "event " + std::to_string(i);
		manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	}
	EXPECT_GT(info(probe).eventsDropped, 0u);
	blocker.let();
	for(int i = 0; i < 2000 && blocker.received + blocker.reportedDropped < posted; ++i)
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	EXPECT_EQ(posted, blocker.received + blocker.reportedDropped) << "every event was delivered or reported as lost, none twice";
	EXPECT_GE(blocker.reports, 1u);
	EXPECT_EQ(info(probe).eventsDropped, blocker.reportedDropped.load());
	EXPECT_LE(blocker.received.load(), 20001u) << "the queue is bounded";
}

TEST_F(Dcapi2Test, ALostEventIsNotReportedToAnObserverThatHasGone) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	Blocker blocker;
	const auto id = observe(probe, DCAPI2_EV_CHAT_IN, &Blocker::observe, &blocker);
	string first = "first";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, first);
	for(int i = 0; i < 1000 && blocker.received == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	for(int i = 0; i < 20100; ++i) {
		string text = "event";
		manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	}
	ASSERT_GT(info(probe).eventsDropped, 0u);
	// The plugin unsubscribes while the callback is still running on the dispatcher thread, then lets it go.
	auto unsubscribed = std::async(std::launch::async, [&] { return probe.host->unsubscribe(probe.session, id); });
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	blocker.let();
	EXPECT_EQ(DCAPI2_OK, unsubscribed.get());
	std::this_thread::sleep_for(std::chrono::milliseconds(200));
	const auto reports = blocker.reports.load();
	// Nothing is reported to the observer that was removed.
	std::this_thread::sleep_for(std::chrono::milliseconds(200));
	EXPECT_EQ(reports, blocker.reports.load());
	EXPECT_EQ(0u, reports);
}

TEST_F(Dcapi2Test, StoppingAPluginWaitsForTheCallbackThatIsRunning) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	Blocker blocker;
	observe(probe, DCAPI2_EV_CHAT_IN, &Blocker::observe, &blocker);
	string text = "block";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	for(int i = 0; i < 1000 && blocker.received == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	auto stopped = std::async(std::launch::async, [&] {
		probe.stop();
		return blocker.finished.load();
	});
	EXPECT_EQ(std::future_status::timeout, stopped.wait_for(std::chrono::milliseconds(300)))
		<< "the plugin cannot stop while its callback is running";
	blocker.let();
	ASSERT_EQ(std::future_status::ready, stopped.wait_for(std::chrono::seconds(10)));
	EXPECT_TRUE(stopped.get()) << "the callback had returned before stop() returned";
	// Nothing is delivered afterwards.
	const auto received = blocker.received.load();
	string after = "after the stop";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, after);
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	EXPECT_EQ(received, blocker.received.load());
}

TEST_F(Dcapi2Test, ACallbackThatNeverReturnsDoesNotHangTheProgramAndTheLibraryStaysLoaded) {
	auto& probe = start(DCAPI2_CAP_CHAT_READ);
	Blocker blocker;
	observe(probe, DCAPI2_EV_CHAT_IN, &Blocker::observe, &blocker);
	string text = "block";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	for(int i = 0; i < 1000 && blocker.received == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	auto* session = probe.session;
	const auto begin = std::chrono::steady_clock::now();
	probe.stop();
	const auto waited = std::chrono::steady_clock::now() - begin;
	EXPECT_GE(waited, std::chrono::milliseconds(4500)) << "it waits for the callback first";
	EXPECT_LT(waited, std::chrono::seconds(10)) << "but not for ever";
	EXPECT_EQ(PluginState::Failed, session->currentState());
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_IN));
	string again = "nobody is called";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, again));
	// The code is still inside the callback and can return into the records of the plugin and call the manager at any
	// moment: the program must not free them at its end (DCPlusPlus.cpp asks).
	EXPECT_TRUE(manager->stuck());
	blocker.let();           // let the thread end before the test does
	for(int i = 0; i < 500 && manager->stuck(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
	EXPECT_FALSE(manager->stuck()) << "nothing is inside a callback once it has returned";
}

// ---- hubs, users, peers and the queue without any --------------------------------------------------------------

TEST_F(Dcapi2Test, ObjectsThatDoNotExistAreStaleOrNotFound) {
	auto& probe = start(DCAPI2_CAP_HUB_READ | DCAPI2_CAP_HUB_CONTROL | DCAPI2_CAP_CHAT_WRITE | DCAPI2_CAP_NET_TAP |
		DCAPI2_CAP_NET_INTERCEPT | DCAPI2_CAP_NET_UDP_SEND | DCAPI2_CAP_QUEUE_READ | DCAPI2_CAP_QUEUE_WRITE);
	const auto* host = probe.host;
	auto* session = probe.session;
	char buffer[512];
	size_t needed = 0, count = 99;
	dcapi2_id id = 0;

	EXPECT_EQ(DCAPI2_OK, host->hub_list(session, nullptr, 0, &count));
	EXPECT_EQ(0u, count);
	EXPECT_EQ(DCAPI2_E_ARG, host->hub_list(session, nullptr, 0, nullptr));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->hub_find(session, str("adc://example.test:411"), &id));
	EXPECT_EQ(DCAPI2_E_ARG, host->hub_find(session, str("adc://example.test:411"), nullptr));
	for(const dcapi2_id bogus: { dcapi2_id(0), dcapi2_id(1), ~dcapi2_id(0), newPluginId(PluginIdKind::Hub) }) {
		EXPECT_EQ(DCAPI2_E_STALE, host->hub_info(session, bogus, buffer, sizeof(buffer), &needed)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->hub_close(session, bogus)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->hub_send_raw(session, bogus, bytes("HSUP ADBASE"))) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->hub_emulate(session, bogus, bytes("HSUP ADBASE"))) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->chat_send(session, bogus, str("hello"), 0)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->chat_local(session, bogus, str("hello"), DCAPI2_LOCAL_STATUS)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->user_info(session, bogus, buffer, sizeof(buffer), &needed)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->pm_send(session, bogus, str("hello"), 0)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->peer_info(session, bogus, buffer, sizeof(buffer), &needed)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->peer_send(session, bogus, bytes("CSUP ADBASE"))) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->peer_close(session, bogus, 0)) << bogus;
		EXPECT_EQ(DCAPI2_E_STALE, host->queue_add_list(session, bogus, 0)) << bogus;
	}
	EXPECT_EQ(DCAPI2_E_ARG, host->chat_send(session, 1, str(""), 0));
	// Reserved bits of flags are refused (before anything is looked up), so that a later version can give them a meaning.
	EXPECT_EQ(DCAPI2_E_ARG, host->chat_send(session, 1, str("hello"), 0x02u));
	EXPECT_EQ(DCAPI2_E_ARG, host->chat_send(session, 1, str("hello"), 0x80000001u));
	EXPECT_EQ(DCAPI2_E_ARG, host->pm_send(session, 1, str("hello"), 0x02u));
	EXPECT_EQ(DCAPI2_E_ARG, host->queue_add_list(session, 1, 1));
	EXPECT_EQ(DCAPI2_E_ARG, host->chat_local(session, newPluginId(PluginIdKind::Hub), str("x"), 7));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->user_find(session, str("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"), str(""), &id));
	EXPECT_EQ(DCAPI2_E_ARG, host->user_find(session, str("not a CID"), str(""), &id));

	// The queue names items by target.
	int32_t paused = 1;
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->queue_info(session, str("/not/queued"), buffer, sizeof(buffer), &needed));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->queue_remove(session, str("/not/queued")));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->queue_set_priority(session, str("/not/queued"), 3));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->queue_pause(session, str("/not/queued"), &paused));
	EXPECT_EQ(DCAPI2_E_ARG, host->queue_pause(session, str("/not/queued"), nullptr));
	EXPECT_EQ(DCAPI2_E_ARG, host->queue_add_file(session, str("not a root"), 10, str("/x")));
	EXPECT_EQ(DCAPI2_E_ARG, host->queue_add_file(session, str("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"), 10, str("")));
	// A target is inside the download folder, or it is refused (a relative one is taken to be inside it).
	SettingsManager::getInstance()->set(SettingsManager::DOWNLOAD_DIRECTORY, fromFsPath(directory / "Downloads") + "/");
	for(const string target: std::vector<string> { "../escaped.bin", "sub/../../escaped.bin", "..", ".", "sub/..",
		fromFsPath(directory) + "/../escaped.bin", fromFsPath(directory) + "/Downloads/../escaped.bin" })
		EXPECT_EQ(DCAPI2_E_ARG, host->queue_add_file(session, str("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"), 10, str(target))) << target;
	EXPECT_EQ(DCAPI2_E_FAIL, host->queue_add_file(session, str("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"), 10, str("relative.bin")))
		<< "it is inside the folder: the queue refuses the hash of nothing, not the place";
}

TEST_F(Dcapi2Test, UdpGoesOnlyToPublicAddressesAndRawLinesToLiveConnections) {
	auto& probe = start(DCAPI2_CAP_NET_UDP_SEND | DCAPI2_CAP_NET_INTERCEPT);
	const auto* host = probe.host;
	auto* session = probe.session;
	// Not the local network, not names, not port zero, not nothing: a plugin cannot be used to probe the user's LAN.
	for(const string address: { "127.0.0.1", "10.0.0.5", "192.168.1.1", "172.16.0.1", "169.254.1.1", "0.0.0.0", "::1", "fe80::1",
		"localhost", "example.com", "", "256.1.1.1", "1.2.3", "224.0.0.1", "255.255.255.255" })
		EXPECT_EQ(DCAPI2_E_ARG, host->udp_send(session, str(address), 412, bytes("URES"))) << address;
	EXPECT_EQ(DCAPI2_E_ARG, host->udp_send(session, str("203.0.113.9"), 0, bytes("URES")));
	EXPECT_EQ(DCAPI2_E_ARG, host->udp_send(session, str("203.0.113.9"), 65536, bytes("URES")));
	EXPECT_EQ(DCAPI2_E_ARG, host->udp_send(session, str("203.0.113.9"), 412, bytes("")));
	EXPECT_EQ(DCAPI2_E_LIMIT, host->udp_send(session, str("203.0.113.9"), 412, bytes(string(64 * 1024 + 1, 'x'))));
}

TEST_F(Dcapi2Test, QueueTargetsAreRelativeToTheDownloadFolderAndAdditionsAreLimited) {
	const auto downloads = directory / "Downloads";
	fs::create_directories(downloads);
	SettingsManager::getInstance()->set(SettingsManager::DOWNLOAD_DIRECTORY, fromFsPath(downloads) + "/");
	auto& probe = start(DCAPI2_CAP_QUEUE_READ | DCAPI2_CAP_QUEUE_WRITE);
	const auto* host = probe.host;
	auto* session = probe.session;
	// Distinct hashes that are not the null one.
	const auto hashOf = [](int n) {
		static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
		string hash = "LWPNACQDBZRYXW3VHJVCJ64QBZNGHOHHHZWCLNQ";
		hash[0] = alphabet[n % 32];
		hash[1] = alphabet[(n / 32) % 32];
		return hash;
	};

	// A plugin cannot read where the download folder is, so a target without a drive or a root is inside it.
	ASSERT_EQ(DCAPI2_OK, host->queue_add_file(session, str(hashOf(1)), 100, str("movies/one.bin")));
	const auto whole = fromFsPath(downloads / "movies" / "one.bin");
	alignas(8) char buffer[2048];
	size_t needed = 0;
	ASSERT_EQ(DCAPI2_OK, host->queue_info(session, str("movies/one.bin"), buffer, sizeof(buffer), &needed));
	EXPECT_EQ(whole, textOf(reinterpret_cast<const dcapi2_queue_info*>(buffer)->target)) << "the queue keeps the whole path";
	EXPECT_EQ(DCAPI2_OK, host->queue_info(session, str(whole), buffer, sizeof(buffer), &needed)) << "and it answers to that path too";
	EXPECT_EQ(DCAPI2_OK, host->queue_set_priority(session, str("movies/one.bin"), 4));
	int32_t paused = 1;
	EXPECT_EQ(DCAPI2_OK, host->queue_pause(session, str("movies/one.bin"), &paused));
	EXPECT_EQ(1, paused);
	EXPECT_EQ(DCAPI2_OK, host->queue_remove(session, str("movies/one.bin")));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->queue_info(session, str("movies/one.bin"), buffer, sizeof(buffer), &needed));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->queue_info(session, str(whole), buffer, sizeof(buffer), &needed));

	// A way out through .. does not make a target outside the folder inside it.
	for(const string target: std::vector<string> { "../escaped.bin", "movies/../../escaped.bin", fromFsPath(directory / "outside.bin") })
		EXPECT_EQ(DCAPI2_E_ARG, host->queue_add_file(session, str(hashOf(2)), 100, str(target))) << target;

	// 100 additions in ten seconds (the first of them is counted).
	const auto begin = std::chrono::steady_clock::now();
	int accepted = 1, refused = 0;
	for(int i = 0; i < 130; ++i) {
		const auto status = host->queue_add_file(session, str(hashOf(100 + i)), 100, str("bulk/" + std::to_string(i) + ".bin"));
		if(status == DCAPI2_OK) ++accepted; else { EXPECT_EQ(DCAPI2_E_LIMIT, status); ++refused; }
	}
	EXPECT_GT(refused, 0);
	if(std::chrono::steady_clock::now() - begin < std::chrono::seconds(5)) {
		EXPECT_EQ(100, accepted);
		EXPECT_EQ(31, refused);
	}
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host->queue_info(session, str("bulk/129.bin"), buffer, sizeof(buffer), &needed)) << "a refused call added nothing";
}

// ---- HTTP: what is decided before the network is touched ---------------------------------------------------------

TEST_F(Dcapi2Test, HttpRequestsAreCheckedBeforeAnythingIsSent) {
	auto& probe = start(DCAPI2_CAP_HTTP, nullptr, { "updates.example.test" });
	const auto* host = probe.host;
	auto* session = probe.session;
	dcapi2_http_request request {};
	request.size = sizeof(request);
	request.done = [](dcapi2_session*, void*, dcapi2_id, const dcapi2_http_result*) { };
	dcapi2_id id = 0;
	const auto get = [&](const string& url, const string& save = string()) {
		request.url = str(url);
		request.save_path = str(save);
		return host->http_get(session, &request, &id);
	};
	for(const string url: { "", "http://updates.example.test/", "ftp://updates.example.test/", "file:///etc/passwd",
		"https://user:secret@updates.example.test/", "https://@updates.example.test/", "https:///", "https://updates.example.test/#frag",
		"https://updates.example.test\\evil/", "https://updates.example.test/\r\nInjected: x", "https://updates.example.test:8443/",
		"https://updates.example.test:80/" })
		EXPECT_EQ(DCAPI2_E_ARG, get(url)) << url;
	for(const string url: { "https://other.example.test/", "https://example.test/", "https://evil.com/updates.example.test",
		"https://updates.example.test.evil.com/", "https://127.0.0.1/", "https://[::1]/" })
		EXPECT_EQ(DCAPI2_E_DENIED, get(url)) << url << " is not a host of the manifest";
	for(const string& name: std::vector<string> { "../x", "a/b", "a\\b", ".hidden", "con", "NUL.txt", "trailing.", "with:colon", string(129, 'a') })
		EXPECT_NE(DCAPI2_OK, get("https://updates.example.test/", name)) << name;
	request.url = str("https://updates.example.test/");
	request.done = nullptr;
	EXPECT_EQ(DCAPI2_E_ARG, host->http_get(session, &request, &id));
	request.done = [](dcapi2_session*, void*, dcapi2_id, const dcapi2_http_result*) { };
	EXPECT_EQ(DCAPI2_E_ARG, host->http_get(session, nullptr, &id));
	EXPECT_EQ(DCAPI2_E_ARG, host->http_get(session, &request, nullptr));
	request.size = 8;
	EXPECT_EQ(DCAPI2_E_ARG, host->http_get(session, &request, &id));
	EXPECT_EQ(DCAPI2_E_STALE, host->http_cancel(session, 12345));
	EXPECT_EQ(DCAPI2_E_STALE, host->http_cancel(session, newPluginId(PluginIdKind::Request)));

	EXPECT_TRUE(PluginHttp::validUrl("https://example.test/path?q=test"));
	EXPECT_FALSE(PluginHttp::validUrl("https://example.test/a b"));
	EXPECT_EQ("example.test", PluginHttp::hostOf("https://Example.TEST/x"));
	EXPECT_EQ("", PluginHttp::hostOf("http://example.test/"));
	EXPECT_TRUE(PluginHttp::validSaveName("update 1.2.zip"));
	EXPECT_FALSE(PluginHttp::validSaveName("COM1"));
	EXPECT_FALSE(PluginHttp::validSaveName("lpt9.txt"));
}

TEST_F(Dcapi2Test, ARequestThatCannotConnectReportsItsFailureOnceOnTheDispatcherThread) {
	// The port is closed: the connection is refused at once, without any name lookup.
	auto& probe = start(DCAPI2_CAP_HTTP, nullptr, { "127.0.0.1" });
	struct Result {
		std::mutex mutex;
		std::condition_variable changed;
		int calls = 0;
		dcapi2_status error = 12345;
		int32_t status = -1;
		dcapi2_id id = 0;
		string message;
		std::thread::id thread;
	} result;
	dcapi2_http_request request {};
	request.size = sizeof(request);
	request.url = str("https://127.0.0.1/");
	request.user = &result;
	request.done = [](dcapi2_session*, void* user, dcapi2_id id, const dcapi2_http_result* r) {
		auto* out = static_cast<Result*>(user);
		std::lock_guard<std::mutex> lock(out->mutex);
		++out->calls;
		out->error = r->error;
		out->status = r->status;
		out->id = id;
		out->message = textOf(r->message);
		out->thread = std::this_thread::get_id();
		out->changed.notify_all();
	};
	dcapi2_id id = 0;
	ASSERT_EQ(DCAPI2_OK, probe.host->http_get(probe.session, &request, &id));
	EXPECT_EQ(PluginIdKind::Request, pluginIdKind(id));
	std::unique_lock<std::mutex> lock(result.mutex);
	ASSERT_TRUE(result.changed.wait_for(lock, std::chrono::seconds(90), [&] { return result.calls > 0; }));
	EXPECT_EQ(DCAPI2_E_FAIL, result.error);
	EXPECT_EQ(id, result.id);
	EXPECT_EQ(0, result.status);
	EXPECT_NE("", result.message);
	EXPECT_NE(std::this_thread::get_id(), result.thread);
	lock.unlock();
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	lock.lock();
	EXPECT_EQ(1, result.calls);
}

TEST_F(Dcapi2Test, ARequestIsCanceledWithItsPlugin) {
	auto& probe = start(DCAPI2_CAP_HTTP, nullptr, { "127.0.0.1" });
	std::atomic<int> calls { 0 };
	dcapi2_http_request request {};
	request.size = sizeof(request);
	request.url = str("https://127.0.0.1/");
	request.user = &calls;
	request.done = [](dcapi2_session*, void* user, dcapi2_id, const dcapi2_http_result*) { ++*static_cast<std::atomic<int>*>(user); };
	// Four requests per plugin, then a limit.
	dcapi2_status last = DCAPI2_OK;
	int accepted = 0;
	for(int i = 0; i < 8; ++i) {
		dcapi2_id id = 0;
		last = probe.host->http_get(probe.session, &request, &id);
		if(last == DCAPI2_OK) ++accepted;
	}
	EXPECT_LE(accepted, 8);
	EXPECT_GE(accepted, 4);
	if(accepted < 8) { EXPECT_EQ(DCAPI2_E_LIMIT, last); }
	probe.stop();
	const int afterStop = calls;
	std::this_thread::sleep_for(std::chrono::milliseconds(300));
	EXPECT_EQ(afterStop, calls.load()) << "a stopped plugin hears nothing more";
}
