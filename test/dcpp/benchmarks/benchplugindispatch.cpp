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

// What the plugin event path (DCAPI2) costs the network code. Every hub line, peer line, chat message and UDP datagram
// asks the PluginManager whether anybody listens, so the price with NO plugin loaded is what every user pays. The tests
// also measure what an observer and an interceptor cost the thread that produces the event, and how the cost scales
// over threads (every hub and every connection has a thread of its own).
//
// The gates are generous: they catch a lock, an allocation or a copy that sneaks into the path nobody listens to, not
// the speed of the machine. DCPP_BENCH_NO_GATES=1 prints the numbers without checking them.
// DCPP_BENCH_PLUGIN_ITERATIONS overrides the iteration count (default 300000).

#include "testbase.h"

#include <dcpp/core/io/FsPath.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include "../pluginprobe.h"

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

bool gated() {
	const auto value = std::getenv("DCPP_BENCH_NO_GATES");
	return !(value && value[0] == '1');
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
	std::cout << "plugin-dispatch  " << std::left << std::setw(52) << name << std::right << std::setw(12)
		<< std::fixed << std::setprecision(1) << nanoseconds << " ns/op" << std::endl;
}

string uuidOf(size_t n) {
	char text[64];
	snprintf(text, sizeof(text), "{00000000-0000-4000-8000-%012zu}", n);
	return text;
}

void countingObserver(dcapi2_session*, void* user, int32_t event, const void*) {
	if(event != DCAPI2_EV_DROPPED) static_cast<std::atomic<uint64_t>*>(user)->fetch_add(1, std::memory_order_relaxed);
}

int32_t passingInterceptor(dcapi2_session*, void* user, int32_t, const void*, dcapi2_intercept_ctx*) {
	static_cast<std::atomic<uint64_t>*>(user)->fetch_add(1, std::memory_order_relaxed);
	return DCAPI2_PASS;
}

int32_t decoratingInterceptor(dcapi2_session*, void*, int32_t, const void*, dcapi2_intercept_ctx* ctx) {
	ctx->style(ctx, 0, 5, DCAPI2_STYLE_BOLD, 0);
	return DCAPI2_PASS;
}

class PluginDispatchBenchmark : public testing::Test {
protected:
	fs::path directory;
	Util::PathsMap previousPaths;
	std::vector<std::unique_ptr<PluginProbe>> probes;
	std::atomic<uint64_t> observed { 0 };

	void SetUp() override {
		directory = fs::absolute("build/plugin-dispatch-bench") / std::to_string(Clock::now().time_since_epoch().count());
		fs::create_directories(directory);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path) {
			previousPaths[static_cast<Util::Paths>(path)] = Util::getPath(static_cast<Util::Paths>(path));
			paths[static_cast<Util::Paths>(path)] = fromFsPath(directory) + "/";
		}
		paths[Util::PATH_NOTEPAD] = fromFsPath(directory) + "/Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		LogManager::newInstance();
		TimerManager::newInstance();
		ClientManager::newInstance();
		PluginManager::newInstance();
		PluginManager::getInstance()->attach();
	}

	void TearDown() override {
		probes.clear();
		PluginManager::deleteInstance();
		ClientManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		Util::initialize(previousPaths);
		std::error_code ignored;
		fs::remove_all(directory, ignored);
		fs::remove(directory.parent_path(), ignored); // only succeeds once it is empty
	}

	/** A plugin of its own (and so a thread of its own) that observes an event. */
	PluginProbe& addObserver(int32_t event, uint64_t capabilities) {
		probes.push_back(std::make_unique<PluginProbe>(capabilities, uuidOf(probes.size() + 1)));
		auto& probe = *probes.back();
		probe.start([this, event](dcapi2_session* session, const dcapi2_host* host) {
			dcapi2_id id = 0;
			return host->observe(session, event, nullptr, &countingObserver, &observed, &id);
		});
		return probe;
	}

	PluginProbe& addInterceptor(int32_t event, uint64_t capabilities, dcapi2_intercept_fn fn = &passingInterceptor) {
		probes.push_back(std::make_unique<PluginProbe>(capabilities, uuidOf(probes.size() + 1)));
		auto& probe = *probes.back();
		probe.start([this, event, fn](dcapi2_session* session, const dcapi2_host* host) {
			dcapi2_id id = 0;
			return host->intercept(session, event, fn, &observed, &id);
		});
		return probe;
	}

	/** Wait until the plugins have delivered or dropped everything they were sent (counted over their whole life). */
	void settle(uint64_t expected) {
		uint64_t delivered = 0, dropped = 0;
		for(int i = 0; i < 3000; ++i) {
			delivered = dropped = 0;
			for(const auto& probe: probes) {
				const auto info = PluginManager::getInstance()->getPlugin(probe->uuid);
				delivered += info.eventsDelivered;
				dropped += info.eventsDropped;
			}
			if(delivered + dropped >= expected) break;
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		EXPECT_EQ(expected, delivered + dropped) << "every event was delivered or counted as lost";
	}
};

// What the call sites do, one function each so that the compiler cannot fold them away.

BENCHMARK_NOINLINE bool askWhetherAnybodyListens(PluginManager* manager) {
	// The test in front of every hub line, peer line and datagram.
	return manager->wants(DCAPI2_EV_NET_HUB_IN);
}

BENCHMARK_NOINLINE bool offerChat(PluginManager* manager, string& text) {
	// What NmdcHub and AdcHub do with every chat message.
	return manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
}

BENCHMARK_NOINLINE void offerTags(PluginManager* manager, Tagger& tagger) {
	// What ChatMessage does with every message it formats.
	manager->decorate(tagger, nullptr);
}

BENCHMARK_NOINLINE bool offerDatagram(PluginManager* manager, const string& data) {
	// What the code that receives a datagram does once somebody listens (hub and peer lines go the same way).
	return manager->udp(false, "203.0.113.17", "412", data).consumed();
}

const string typicalLine = "IMSG ABCD hello\\sthere,\\sthis\\sis\\sa\\stypical\\schat\\sline\\sof\\sabout\\seighty\\sbytes";

}

TEST_F(PluginDispatchBenchmark, no_plugin_loaded) {
	auto manager = PluginManager::getInstance();
	const auto iterations = lineIterations();
	string text = typicalLine;
	Tagger tagger{ string(typicalLine) };
	uint64_t handled = 0;

	std::cout << std::endl << "== DCAPI2 event path, nobody listens, one thread" << std::endl;
	const auto wants = nanosecondsPerOperation(iterations, [&] { handled += askWhetherAnybodyListens(manager); });
	const auto chat = nanosecondsPerOperation(iterations, [&] { handled += offerChat(manager, text); });
	const auto decorate = nanosecondsPerOperation(iterations, [&] { offerTags(manager, tagger); });
	report("wants(): the test in front of every hub line", wants);
	report("chat(): what every chat message passes", chat);
	report("decorate(): what every formatted message passes", decorate);
	EXPECT_EQ(0u, handled);
	EXPECT_EQ(typicalLine, text);
	benchmarkSink += handled;
	if(gated()) {
		EXPECT_LT(wants, 25.0) << "the question must stay one atomic load";
		EXPECT_LT(chat, 60.0);
		EXPECT_LT(decorate, 60.0);
	}
}

TEST_F(PluginDispatchBenchmark, observers_cost_the_producer_a_copy_and_a_queue_slot) {
	auto manager = PluginManager::getInstance();
	const auto iterations = std::min<size_t>(lineIterations(), 100000);
	const string small(100, 'x');
	const string large(60 * 1024, 'x');

	std::cout << std::endl << "== DCAPI2 event path, observers of datagrams (the producer's cost; each plugin has a thread)" << std::endl;
	size_t plugins = 0;
	uint64_t expected = 0;
	for(size_t target: { size_t(1), size_t(4), size_t(16) }) {
		for(; plugins < target; ++plugins) addObserver(DCAPI2_EV_NET_UDP_IN, DCAPI2_CAP_NET_TAP);
		uint64_t posted = 0;
		const auto nanoseconds = nanosecondsPerOperation(iterations, [&] { ++posted; benchmarkSink += offerDatagram(manager, small); });
		report(std::to_string(target) + " observer(s), 100 bytes", nanoseconds);
		expected += posted * plugins;
		settle(expected);
		if(gated() && target == 1) {
			EXPECT_LT(nanoseconds, 5000.0) << "an observer must not cost the network thread more than a few microseconds";
		}
	}
	{
		uint64_t posted = 0;
		const auto iterationsLarge = std::max<size_t>(1000, iterations / 20);
		const auto nanoseconds = nanosecondsPerOperation(iterationsLarge, [&] { ++posted; benchmarkSink += offerDatagram(manager, large); });
		report(std::to_string(plugins) + " observer(s), 60 KiB", nanoseconds);
		expected += posted * plugins;
		settle(expected);
	}
}

TEST_F(PluginDispatchBenchmark, interceptors_run_on_the_producers_thread) {
	auto manager = PluginManager::getInstance();
	const auto iterations = lineIterations();
	const string small(100, 'x');

	std::cout << std::endl << "== DCAPI2 event path, interceptors of datagrams that pass everything (called in line)" << std::endl;
	size_t plugins = 0;
	for(size_t target: { size_t(1), size_t(4), size_t(16) }) {
		for(; plugins < target; ++plugins) addInterceptor(DCAPI2_EV_NET_UDP_IN, DCAPI2_CAP_NET_INTERCEPT);
		observed = 0;
		uint64_t posted = 0;
		const auto nanoseconds = nanosecondsPerOperation(iterations, [&] { ++posted; benchmarkSink += offerDatagram(manager, small); });
		report(std::to_string(target) + " interceptor(s), 100 bytes", nanoseconds);
		EXPECT_EQ(posted * target, observed.load()) << "each interceptor saw each datagram";
	}
}

TEST_F(PluginDispatchBenchmark, decorating_a_message) {
	auto manager = PluginManager::getInstance();
	const auto iterations = std::min<size_t>(lineIterations(), 100000);
	addInterceptor(DCAPI2_EV_CHAT_DECORATE, DCAPI2_CAP_CHAT_INTERCEPT, &decoratingInterceptor);

	std::cout << std::endl << "== DCAPI2 event path, one plugin styles the first word of every message" << std::endl;
	const auto nanoseconds = nanosecondsPerOperation(iterations, [&] {
		Tagger tagger{ string(typicalLine) };
		offerTags(manager, tagger);
		string scratch;
		benchmarkSink += tagger.merge(scratch).size();
	});
	report("one decorating plugin, 80 bytes (with the Tagger)", nanoseconds);
}

TEST_F(PluginDispatchBenchmark, threads_without_plugins) {
	auto manager = PluginManager::getInstance();
	const auto iterations = lineIterations() * 4;

	std::cout << std::endl << "== DCAPI2 event path, nobody listens, one thread per hub" << std::endl;
	double single = 0, atEight = 0;
	for(size_t threads: { size_t(1), size_t(2), size_t(4), size_t(8) }) {
		double best = 0;
		for(size_t sample = 0; sample < 3; ++sample) {
			std::atomic<size_t> ready { 0 };
			std::atomic<bool> go { false };
			std::vector<std::thread> workers;
			std::vector<uint64_t> handled(threads, 0);
			for(size_t t = 0; t < threads; ++t) {
				workers.emplace_back([&, t] {
					string text = typicalLine;
					uint64_t mine = 0;          // not handled[t]: neighbors in one array share a cache line
					++ready;
					while(!go) std::this_thread::yield();
					for(size_t i = 0; i < iterations; ++i) mine += askWhetherAnybodyListens(manager) + offerChat(manager, text);
					handled[t] = mine;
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
		if(threads == 8) atEight = best;
		std::cout << "plugin-dispatch  " << std::left << std::setw(52) << (std::to_string(threads) + " thread(s)") << std::right
			<< std::setw(12) << std::fixed << std::setprecision(2) << best / 1e6 << " M events/s   scaling "
			<< std::setprecision(2) << best / single << "x of " << threads << "x" << std::endl;
	}
	// Nothing is shared when nobody listens, so the threads must not hold each other up.
	if(gated() && std::thread::hardware_concurrency() >= 8) {
		EXPECT_GT(atEight / single, 8 * 0.6);
	}
}

TEST_F(PluginDispatchBenchmark, threads_with_an_observer) {
	auto manager = PluginManager::getInstance();
	const auto iterations = std::min<size_t>(lineIterations(), 50000);
	addObserver(DCAPI2_EV_NET_UDP_IN, DCAPI2_CAP_NET_TAP);
	const string small(100, 'x');

	std::cout << std::endl << "== DCAPI2 event path, one observer, one datagram producer per thread" << std::endl;
	double single = 0;
	uint64_t expected = 0;
	for(size_t threads: { size_t(1), size_t(2), size_t(4), size_t(8) }) {
		std::atomic<size_t> ready { 0 };
		std::atomic<bool> go { false };
		std::vector<std::thread> workers;
		for(size_t t = 0; t < threads; ++t) {
			workers.emplace_back([&] {
				++ready;
				while(!go) std::this_thread::yield();
				for(size_t i = 0; i < iterations; ++i) benchmarkSink += offerDatagram(manager, small);
			});
		}
		while(ready < threads) std::this_thread::yield();
		const auto start = Clock::now();
		go = true;
		for(auto& worker: workers) worker.join();
		const auto seconds = std::chrono::duration<double>(Clock::now() - start).count();
		const auto rate = static_cast<double>(threads * iterations) / seconds;
		if(threads == 1) single = rate;
		std::cout << "plugin-dispatch  " << std::left << std::setw(52) << (std::to_string(threads) + " thread(s)") << std::right
			<< std::setw(12) << std::fixed << std::setprecision(2) << rate / 1e6 << " M events/s   " << std::setprecision(2)
			<< rate / single << "x of one thread" << std::endl;
		expected += static_cast<uint64_t>(threads * iterations);
		settle(expected);
	}
}
