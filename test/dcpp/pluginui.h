// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
#ifndef DCPP_TEST_PLUGIN_UI_H
#define DCPP_TEST_PLUGIN_UI_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/PluginUi.h>

namespace dcpp {

/** What an interface offers a plugin, recording what the plugin asked for. */
class FakeUi : public PluginUiHost {
public:
	struct Log { uint64_t id; std::string owner, ownerName, title; std::vector<std::pair<int, std::string>> lines; bool closed = false; };

	void pluginsChanged() override { ++changes; }
	void notify(const std::string& title, const std::string& text) override {
		std::lock_guard<std::mutex> lock(mutex);
		notices.emplace_back(title, text);
	}
	void playSound(const std::string& file) override {
		std::lock_guard<std::mutex> lock(mutex);
		sounds.push_back(file);
	}
	void openLog(uint64_t id, const std::string& owner, const std::string& ownerName, const std::string& title) override {
		std::lock_guard<std::mutex> lock(mutex);
		logs.push_back({ id, owner, ownerName, title, {}, false });
	}
	void appendLog(uint64_t id, int severity, const std::string& line) override {
		std::lock_guard<std::mutex> lock(mutex);
		for(auto& log: logs) if(log.id == id) log.lines.emplace_back(severity, line);
	}
	void closeLog(uint64_t id) override {
		std::lock_guard<std::mutex> lock(mutex);
		for(auto& log: logs) if(log.id == id) log.closed = true;
	}
	bool connectHub(const std::string& url, const std::string& nick) override {
		std::lock_guard<std::mutex> lock(mutex);
		connects.emplace_back(url, nick);
		return true;
	}
	bool post(std::function<void()> work) override {
		std::lock_guard<std::mutex> lock(mutex);
		posted.push_back(std::move(work));
		return true;
	}
	void* nativeMainWindow() override { return reinterpret_cast<void*>(static_cast<uintptr_t>(0x1234)); }
	uint32_t nativeFlags() const override { return flags; }

	void runPosted() {
		std::vector<std::function<void()>> work;
		{
			std::lock_guard<std::mutex> lock(mutex);
			work.swap(posted);
		}
		for(auto& item: work) item();
	}
	Log log(uint64_t id) {
		std::lock_guard<std::mutex> lock(mutex);
		for(const auto& entry: logs) if(entry.id == id) return entry;
		return Log { 0, {}, {}, {}, {}, false };
	}

	std::atomic<int> changes { 0 };
	uint32_t flags = DCAPI2_UIF_WIN32;
	std::mutex mutex;
	std::vector<std::pair<std::string, std::string>> notices, connects;
	std::vector<std::string> sounds;
	std::vector<Log> logs;
	std::vector<std::function<void()>> posted;
};

} // namespace dcpp

#endif
