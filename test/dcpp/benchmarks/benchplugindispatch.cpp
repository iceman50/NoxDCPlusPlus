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

// What the plugin hook path costs the network code. Every hub line, peer line and UDP datagram
// goes through PluginManager::runHook, so the price with NO plugin loaded is what every user pays.
// The numbers describe the ABI 8 host. They are the baseline a replacement has to beat.
//
// DCPP_BENCH_PLUGIN_ITERATIONS overrides the iteration count of the line scenarios (default 300000).

#include "testbase.h"

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/plugins/PluginApiImpl.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/util/Util.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

using namespace dcpp;
namespace fs = std::filesystem;

namespace {

using Clock = std::chrono::steady_clock;

#ifdef _MSC_VER
#define BENCHMARK_NOINLINE __declspec(noinline)
#else
#define BENCHMARK_NOINLINE __attribute__((noinline))
#endif

std::atomic<uint64_t> benchmarkSink(0);

size_t lineIterations() {
	if(const auto value = std::getenv("DCPP_BENCH_PLUGIN_ITERATIONS")) {
		const auto parsed = std::strtoull(value, nullptr, 10);
		if(parsed >= 1000) return static_cast<size_t>(parsed);
	}
	return 300000;
}

/** The same shape as Client::getPluginObject: reset the string cache, then copy three strings into it. */
class FakeHub : public PluginEntity<HubData> {
public:
	string url = "adcs://hub.example.org:1511";
	string ip = "203.0.113.17";
private:
	HubData* getPluginObject() noexcept override {
		resetEntity();
		pod.url = pluginString(url);
		pod.ip = pluginString(ip);
		pod.object = this;
		pod.port = 1511;
		pod.protocol = PROTOCOL_ADC;
		pod.isOp = False;
		pod.isSecure = True;
		return &pod;
	}
};

Bool DCAPI passThrough(dcptr_t, dcptr_t, dcptr_t, Bool*) { return False; }

struct Seen {
	std::atomic<size_t> length { 0 };
	std::atomic<bool> called { false };
};
Bool DCAPI measureText(dcptr_t, dcptr_t data, dcptr_t common, Bool*) {
	auto seen = static_cast<Seen*>(common);
	seen->length = data ? strlen(static_cast<const char*>(data)) : 0;
	seen->called = true;
	return False;
}

/** Best of several samples, in nanoseconds per operation. */
template<class F> double nanosecondsPerOperation(size_t iterations, F&& operation) {
	const size_t samples = 5;
	for(size_t i = 0; i < std::min<size_t>(iterations, 2000); ++i) operation(); // warm up
	double best = 1e300;
	for(size_t sample = 0; sample < samples; ++sample) {
		const auto start = Clock::now();
		for(size_t i = 0; i < iterations; ++i) operation();
		const auto elapsed = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
		best = std::min(best, elapsed / static_cast<double>(iterations));
	}
	return best;
}

void report(const string& name, double nanoseconds) {
	std::cout << "plugin-dispatch  " << std::left << std::setw(46) << name << std::right << std::setw(12)
		<< std::fixed << std::setprecision(1) << nanoseconds << " ns/op" << std::endl;
}

class PluginDispatchBenchmark : public testing::Test {
protected:
	fs::path directory;
	Util::PathsMap previousPaths;
	std::vector<subsHandle> subscriptions;

	void SetUp() override {
		directory = fs::absolute("build/plugin-dispatch-bench") / std::to_string(Clock::now().time_since_epoch().count());
		fs::create_directories(directory);
		Util::PathsMap paths;
		for(auto type: { Util::PATH_USER_CONFIG, Util::PATH_USER_LOCAL, Util::PATH_GLOBAL_CONFIG, Util::PATH_RESOURCES, Util::PATH_LOCALE,
			Util::PATH_DOWNLOADS, Util::PATH_FILE_LISTS, Util::PATH_HUB_LISTS, Util::PATH_NOTEPAD }) {
			previousPaths[type] = Util::getPath(type);
			paths[type] = directory.u8string() + "/";
		}
		Util::initialize(paths);
		PluginManager::newInstance();
		PluginApiImpl::init();
	}

	void TearDown() override {
		PluginApiImpl::shutdown();
		PluginManager::deleteInstance();
		Util::initialize(previousPaths);
		std::error_code ignored;
		fs::remove_all(directory, ignored);
		fs::remove(directory.parent_path(), ignored); // only succeeds once it is empty
	}

	DCHooksPtr hooks() {
		return reinterpret_cast<DCHooksPtr>(
			PluginManager::getInstance()->getCore()->query_interface(DCINTF_HOOKS, DCINTF_HOOKS_VER));
	}

	void subscribe(const char* guid, DCHOOK callback = passThrough, void* common = nullptr) {
		auto handle = hooks()->bind_hook(guid, callback, common);
		ASSERT_NE(nullptr, handle) << guid;
		subscriptions.push_back(handle);
	}
};

BENCHMARK_NOINLINE bool dispatchLine(PluginManager* manager, FakeHub& hub, const string& line) {
	// The call Client, AdcHub and NmdcHub make for every hub line.
	return manager->runHook(HOOK_NETWORK_HUB_IN, &hub, line);
}

BENCHMARK_NOINLINE bool dispatchWithoutEntity(PluginManager* manager, const string& line) {
	return manager->runHook(HOOK_NETWORK_HUB_IN, static_cast<dcptr_t>(nullptr), reinterpret_cast<dcptr_t>(const_cast<char*>(line.c_str())));
}

BENCHMARK_NOINLINE bool dispatchTimer(PluginManager* manager, uint64_t& ticks) {
	// TimerManager: once a second.
	return manager->runHook(HOOK_TIMER_SECOND, static_cast<dcptr_t>(nullptr), &ticks);
}

BENCHMARK_NOINLINE bool dispatchBinary(PluginManager* manager, FakeHub& hub, const char* message) {
	// Client::send(const char*, size_t) hands the hook a bare pointer and drops the length.
	return manager->runHook(HOOK_NETWORK_HUB_OUT, &hub, message);
}

}

TEST_F(PluginDispatchBenchmark, no_plugin_loaded) {
	auto manager = PluginManager::getInstance();
	const auto iterations = lineIterations();
	FakeHub hub;
	const string line = "IMSG ABCD hello\\sthere,\\sthis\\sis\\sa\\stypical\\schat\\sline\\sof\\sabout\\seighty\\sbytes";
	uint64_t ticks = 1;
	uint64_t handled = 0;

	std::cout << std::endl << "== ABI 8 hook dispatch, no plugin loaded, one thread" << std::endl;
	report("hub line, entity (what AdcHub::on(Line) does)", nanosecondsPerOperation(iterations, [&] { handled += dispatchLine(manager, hub, line); }));
	report("hub line, no entity (pointer only)", nanosecondsPerOperation(iterations, [&] { handled += dispatchWithoutEntity(manager, line); }));
	report("timer tick, no entity", nanosecondsPerOperation(iterations, [&] { handled += dispatchTimer(manager, ticks); }));
	EXPECT_EQ(0u, handled);
	benchmarkSink += handled;
}

TEST_F(PluginDispatchBenchmark, subscribers) {
	auto manager = PluginManager::getInstance();
	const auto iterations = lineIterations();
	FakeHub hub;
	const string line = "IMSG ABCD hello\\sthere,\\sthis\\sis\\sa\\stypical\\schat\\sline\\sof\\sabout\\seighty\\sbytes";
	uint64_t handled = 0;

	std::cout << std::endl << "== ABI 8 hook dispatch, hub line, with subscribers that return False" << std::endl;
	size_t bound = 0;
	for(size_t target: { size_t(1), size_t(4), size_t(16) }) {
		for(; bound < target; ++bound) subscribe(HOOK_NETWORK_HUB_IN);
		report(std::to_string(target) + " subscriber(s)", nanosecondsPerOperation(iterations, [&] { handled += dispatchLine(manager, hub, line); }));
	}
	EXPECT_EQ(0u, handled);
	benchmarkSink += handled;
}

TEST_F(PluginDispatchBenchmark, threads_without_plugins) {
	auto manager = PluginManager::getInstance();
	const auto iterations = lineIterations();
	const string line = "IMSG ABCD hello\\sthere,\\sthis\\sis\\sa\\stypical\\schat\\sline\\sof\\sabout\\seighty\\sbytes";

	std::cout << std::endl << "== ABI 8 hook dispatch, hub line, no plugin loaded, one hub per thread (every hub has its own thread)" << std::endl;
	double single = 0;
	for(size_t threads: { size_t(1), size_t(2), size_t(4), size_t(8) }) {
		double best = 0;
		for(size_t sample = 0; sample < 3; ++sample) {
			std::atomic<size_t> ready { 0 };
			std::atomic<bool> go { false };
			std::vector<std::thread> workers;
			std::vector<uint64_t> handled(threads, 0);
			for(size_t t = 0; t < threads; ++t) {
				workers.emplace_back([&, t] {
					FakeHub hub;
					++ready;
					while(!go) std::this_thread::yield();
					for(size_t i = 0; i < iterations; ++i) handled[t] += dispatchLine(manager, hub, line);
				});
			}
			while(ready < threads) std::this_thread::yield();
			const auto start = Clock::now();
			go = true;
			for(auto& worker: workers) worker.join();
			const auto seconds = std::chrono::duration<double>(Clock::now() - start).count();
			best = std::max(best, static_cast<double>(threads * iterations) / seconds);
			for(auto count: handled) EXPECT_EQ(0u, count);
		}
		if(threads == 1) single = best;
		std::cout << "plugin-dispatch  " << std::left << std::setw(46) << (std::to_string(threads) + " thread(s)") << std::right
			<< std::setw(12) << std::fixed << std::setprecision(2) << best / 1e6 << " M lines/s   scaling "
			<< std::setprecision(2) << best / single << "x of " << threads << "x" << std::endl;
	}
}

TEST_F(PluginDispatchBenchmark, binary_send_without_plugins) {
	auto manager = PluginManager::getInstance();
	FakeHub hub;
	uint64_t handled = 0;

	std::cout << std::endl << "== Client::send(const char*, size_t) of binary data through the hook, no plugin loaded" << std::endl;
	for(size_t size: { size_t(1024), size_t(64 * 1024), size_t(1024 * 1024) }) {
		// A bloom filter is random bytes. This one has its first zero byte at the very end.
		std::vector<char> data(size, '\x5a');
		data.back() = 0;
		const auto iterations = std::max<size_t>(200, 200000000 / size);
		report(std::to_string(size / 1024) + " KiB, first NUL at the end",
			nanosecondsPerOperation(iterations, [&] { handled += dispatchBinary(manager, hub, data.data()); }));
	}
	EXPECT_EQ(0u, handled);
	benchmarkSink += handled;
}

// Characterization of a defect found by the audit: Client::send passes `const char* aMessage` to a hook
// parameter of type `const string&`, so the host runs strlen over binary data whose length it knows and
// does not use. This test passes while the defect exists and has to be turned around when it is fixed.
TEST_F(PluginDispatchBenchmark, audit_probe_binary_send_is_read_past_its_length) {
	auto manager = PluginManager::getInstance();
	FakeHub hub;
	Seen seen;
	subscribe(HOOK_NETWORK_HUB_OUT, measureText, &seen);

	// 16 bytes of binary data, as the bloom filter send of AdcHub passes them, with other bytes next to them.
	char memory[64];
	memset(memory, 0x41, sizeof(memory));
	memory[63] = 0;
	const size_t declaredLength = 16;
	for(size_t i = 0; i < declaredLength; ++i) memory[i] = static_cast<char>(0xFF);

	EXPECT_FALSE(dispatchBinary(manager, hub, memory));
	ASSERT_TRUE(seen.called);
	std::cout << "plugin-dispatch  AUDIT PROBE: Client::send declared " << declaredLength << " bytes; the hook saw "
		<< seen.length << " bytes" << std::endl;
	EXPECT_GT(seen.length, declaredLength);
}

// Characterization of a defect found by the audit: PluginManager::setPluginSetting stores whatever key a
// plugin passes, and saveSettings writes every key as an XML tag name through SimpleXML::addTag, which only
// rejects an empty name. This repeats the exact calls saveSettings makes. loadSettings swallows the parse
// error and starts with no plugins, and the next saveSettings writes that empty list over Plugins.xml.
// This test passes while the defect exists and has to be turned around when it is fixed.
TEST_F(PluginDispatchBenchmark, audit_probe_setting_key_is_written_as_xml_tag_name) {
	size_t damaged = 0;
	for(const string key: { "last nick", "a<b", "x&y", "quote\"key", "slash/key", "1digit", "plain_key" }) {
		SimpleXML out;
		out.addTag("Plugins");
		out.stepIn();
		out.addTag("Plugin");
		out.addChildAttrib("Guid", string("{00000000-0000-0000-0000-000000000000}"));
		out.stepIn();
		out.addTag(key, "value");
		out.stepOut();
		out.stepOut();
		const auto written = out.toXML();

		string verdict = "read back intact";
		bool intact = false;
		try {
			SimpleXML in;
			in.fromXML(written);
			in.stepIn();
			if(in.findChild("Plugin")) {
				in.stepIn();
				const auto children = in.getCurrentChildren();
				const auto found = children.find(key);
				intact = found != children.end() && found->second == "value";
				if(!intact) verdict = "read back as a different key (" + std::to_string(children.size()) + " setting(s) found)";
			}
		} catch(const Exception& e) {
			verdict = "REJECTED by the XML reader: " + e.getError();
		}
		if(!intact) ++damaged;
		std::cout << "plugin-dispatch  AUDIT PROBE: setting key \"" << key << "\" -> " << verdict << std::endl;
	}
	EXPECT_GT(damaged, 0u);
}

// Characterization of a defect found by the audit: DCTagger::add_tag hands the plugin's id and attributes
// to Tagger::addTag, which writes "<" + id + " " + attributes + ">" into the message markup unchecked. The
// host builds its own tags from escaped values only. This test passes while the defect exists.
TEST_F(PluginDispatchBenchmark, audit_probe_tagger_passes_plugin_markup_through) {
	Tagger tagger(string("hello world"));
	tagger.addTag(0, 5, "b", "color=\"red\"><a href=\"file:///c:/windows/system32/calc.exe\">click</a><b ");
	string temporary;
	const auto merged = tagger.merge(temporary);
	std::cout << "plugin-dispatch  AUDIT PROBE: Tagger output: " << merged << std::endl;
	EXPECT_NE(string::npos, merged.find("<a href=\"file:///c:/windows/system32/calc.exe\">"));
}
