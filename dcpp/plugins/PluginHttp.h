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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_HTTP_H
#define DCPLUSPLUS_DCPP_PLUGIN_HTTP_H

#include <cstdint>
#include <string>
#include <vector>

#include <dcpp/plugins/dcapi2.h>

namespace dcpp {

/** The HTTPS downloads of plugins. Bounded: at most 4 requests per plugin and 16 in all, 60 seconds each,
HTTPS only, the host must be one the plugin's manifest lists, redirects stay on that origin, and the body is
capped. The result is delivered once, on the plugin's dispatcher thread. */
class PluginHttp {
public:
	static constexpr size_t MaxPerPlugin = 4;
	static constexpr size_t MaxQueued = 16;
	static constexpr uint64_t DefaultMaxBytes = 16ull * 1024 * 1024;
	static constexpr uint64_t HardMaxBytes = 64ull * 1024 * 1024;

	struct Request {
		dcapi2_session* session = nullptr;
		uint64_t id = 0;
		std::string url;
		std::string savePath;               // the full path of the file to write; empty: the body goes to the callback
		uint64_t maxBytes = DefaultMaxBytes;
		std::vector<std::string> hosts;     // the hosts the plugin may contact
		dcapi2_http_done_fn done = nullptr;
		void* user = nullptr;
	};

	/** The URL is https, has no fragment or credentials, and uses the standard port. */
	static bool validUrl(const std::string& url);
	/** The lower-case host of a valid URL (empty if the URL is not valid). */
	static std::string hostOf(const std::string& url);
	/** A file name that may be used inside the data folder: 1 to 128 of A-Z a-z 0-9 . _ - and space, not starting with a dot. */
	static bool validSaveName(const std::string& name) noexcept;

	/** Queue a request. DCAPI2_E_ARG for a URL or host that is not allowed, DCAPI2_E_LIMIT when too many are waiting. */
	static dcapi2_status submit(Request request);
	/** Cancel one request of a plugin; its callback gets DCAPI2_E_STATE. DCAPI2_E_NOTFOUND if it is not known. */
	static dcapi2_status cancel(dcapi2_session* session, uint64_t id);
	/** Cancel every request of a plugin that is stopping, without calling back. */
	static void cancelSession(dcapi2_session* session);
	/** End the worker threads. Requests that are waiting or running are dropped; new ones start the workers again. */
	static void stop();
	/** Tests only: one more port that URLs may use, for a server on the loopback that cannot listen on 443. Empty undoes it. */
	static void allowPortForTests(const std::string& port);
};

} // namespace dcpp

#endif
