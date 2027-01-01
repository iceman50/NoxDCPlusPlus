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

#ifndef DCPLUSPLUS_DCPP_REMOTE_FILE_H
#define DCPLUSPLUS_DCPP_REMOTE_FILE_H

#include <cstdint>
#include <functional>
#include <string>

#include <dcpp/connection/http/HttpConnection.h>

namespace dcpp {

/** A file on a server that is known by its size and its SHA-256, so that it doesn't matter who has the server. */
struct RemoteFile {
	/** https:// */
	string url;
	/** In lower case. */
	string sha256;
	int64_t size = 0;

	/** The last part of the address: letters, digits, and . _ + ~ - only, not beginning with a dot. Empty when it has anything else. */
	string fileName() const;
	/** Whether it can be downloaded with what is known of it. */
	bool valid(int64_t maxSize) const;

	/** Downloads it to a path, where it is only when it is the one that was announced.
	 * @param agent what the server is told that the program is
	 * @param options those of the transport (who cancels it, the proxy); what the file needs is added
	 * @param progress gets the bytes that are there, now and then
	 * @throw Exception why it is not there; nothing is left of it then */
	void download(const string& path, const string& agent, HttpConnection::Options options, const std::function<void (int64_t)>& progress) const;

	/** Whether the program takes something from this address: https:// and at most 1024 characters. */
	static bool secure(const string& url);
};

} // namespace dcpp

#endif
