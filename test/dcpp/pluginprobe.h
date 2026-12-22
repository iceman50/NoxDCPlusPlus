// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
#ifndef DCPP_TEST_PLUGIN_PROBE_H
#define DCPP_TEST_PLUGIN_PROBE_H

#include <cstdint>
#include <functional>
#include <string>

#include <dcpp/plugins/PluginManager.h>

namespace dcpp {

/** An in-process plugin for tests: it holds some capabilities and gives the test the host table and the session,
so that the test can make the calls a plugin library makes, from the test's own thread. */
class PluginProbe {
public:
	explicit PluginProbe(uint64_t capabilities, std::string uuid = "{7a1d9d7e-6a3e-4c6f-9d63-2f2a1c1f0002}",
		std::vector<std::string> httpHosts = {}) :
		capabilities(capabilities), uuid(std::move(uuid)), httpHosts(std::move(httpHosts)) { }
	PluginProbe(const PluginProbe&) = delete;
	PluginProbe& operator=(const PluginProbe&) = delete;
	~PluginProbe() { stop(); }

	/** onStart runs inside the plugin's start(): subscriptions made there are published when it returns. */
	void start(std::function<dcapi2_status(dcapi2_session*, const dcapi2_host*)> onStart = nullptr) {
		InProcessPlugin plugin;
		plugin.uuid = uuid;
		plugin.name = "Probe";
		plugin.capabilities = capabilities;
		plugin.httpHosts = httpHosts;
		plugin.start = [this, onStart](dcapi2_session* s, const dcapi2_host* h) -> dcapi2_status {
			host = h;
			session = s;
			return onStart ? onStart(s, h) : DCAPI2_OK;
		};
		plugin.stop = [this](dcapi2_session*) { if(onStop) onStop(); };
		PluginManager::getInstance()->startInProcess(plugin);
	}

	void stop() {
		if(session && PluginManager::getInstance()) {
			PluginManager::getInstance()->stopInProcess(session);
		}
		session = nullptr;
		host = nullptr;
	}

	static dcapi2_str str(const std::string& s) { return dcapi2_str { s.data(), s.size() }; }
	static dcapi2_str str(const char* s) { return dcapi2_str { s, std::char_traits<char>::length(s) }; }
	static dcapi2_bytes bytes(const std::string& s) {
		return dcapi2_bytes { reinterpret_cast<const uint8_t*>(s.data()), s.size() };
	}

	uint64_t capabilities;
	std::string uuid;
	std::vector<std::string> httpHosts;
	std::function<void()> onStop;
	const dcapi2_host* host = nullptr;
	dcapi2_session* session = nullptr;
};

} // namespace dcpp

#endif
