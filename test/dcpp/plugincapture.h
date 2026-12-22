// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
#ifndef DCPP_TEST_PLUGIN_CAPTURE_H
#define DCPP_TEST_PLUGIN_CAPTURE_H

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

#include <dcpp/plugins/PluginManager.h>

namespace dcpp {

/** An in-process plugin that holds back what the program sends to hubs and peers and keeps it, so that a test sees
the lines without any socket. It goes through the same host table a plugin library gets.

The lines are kept as they went on the wire: a plugin never sees the terminator ('|' for NMDC, a newline for ADC),
so this puts it back. A hub or peer line that is captured is consumed: it reaches no socket. */
class LineCapture {
public:
	LineCapture() = default;
	LineCapture(const LineCapture&) = delete;
	LineCapture& operator=(const LineCapture&) = delete;
	~LineCapture() { stop(); }

	void start() {
		InProcessPlugin plugin;
		plugin.uuid = "{7a1d9d7e-6a3e-4c6f-9d63-2f2a1c1f0001}";
		plugin.name = "Line capture";
		plugin.capabilities = DCAPI2_CAP_NET_INTERCEPT | DCAPI2_CAP_NET_TAP | DCAPI2_CAP_NET_TAP_CREDENTIALS;
		plugin.start = [this](dcapi2_session* s, const dcapi2_host* host) -> dcapi2_status {
			dcapi2_id hub = 0, peer = 0;
			auto status = host->intercept(s, DCAPI2_EV_NET_HUB_OUT, &LineCapture::onHub, this, &hub);
			if(status == DCAPI2_OK)
				status = host->intercept(s, DCAPI2_EV_NET_PEER_OUT, &LineCapture::onPeer, this, &peer);
			return status;
		};
		session = PluginManager::getInstance()->startInProcess(plugin);
	}

	void stop() {
		if(session && PluginManager::getInstance()) {
			PluginManager::getInstance()->stopInProcess(session);
		}
		session = nullptr;
	}

	/** While false, lines to peers are let through (a test that uses real sockets). */
	void capturePeers(bool on) { peersCaptured = on; }

	std::vector<std::string> hubOut, peerOut;

private:
	static int32_t keep(void* user, const void* payload, bool hub) {
		auto* self = static_cast<LineCapture*>(user);
		const auto* ev = static_cast<const dcapi2_net_event*>(payload);
		if(!hub && !self->peersCaptured) return DCAPI2_PASS;
		std::string line(reinterpret_cast<const char*>(ev->payload.data), ev->payload.len);
		line += ev->protocol == DCAPI2_PROTO_NMDC ? '|' : '\n';
		std::lock_guard<std::mutex> lock(self->mutex);
		(hub ? self->hubOut : self->peerOut).push_back(std::move(line));
		return DCAPI2_CONSUME;
	}
	static int32_t onHub(dcapi2_session*, void* user, int32_t, const void* payload, dcapi2_intercept_ctx*) {
		return keep(user, payload, true);
	}
	static int32_t onPeer(dcapi2_session*, void* user, int32_t, const void* payload, dcapi2_intercept_ctx*) {
		return keep(user, payload, false);
	}

	dcapi2_session* session = nullptr;
	std::atomic<bool> peersCaptured { true };
	std::mutex mutex;
};

} // namespace dcpp

#endif
