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

#include "stdinc.h"
#include <dcpp/core/update/RemoteFile.h>

#include <algorithm>
#include <chrono>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/crypto/Sha256.h>
#include <dcpp/core/header/format.h>
#include <dcpp/core/io/File.h>
#include <dcpp/util/Util.h>

namespace dcpp {

string RemoteFile::fileName() const {
	auto name = url.substr(0, url.find_first_of("?#"));
	name = name.substr(name.rfind('/') + 1);
	const bool good = !name.empty() && name.size() <= 128 && name.front() != '.' && std::all_of(name.begin(), name.end(), [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '+' || c == '~' || c == '-';
	});
	return good ? name : Util::emptyString;
}

bool RemoteFile::valid(int64_t maxSize) const {
	return Sha256::valid(sha256) && size > 0 && size <= maxSize && secure(url) && !fileName().empty();
}

bool RemoteFile::secure(const string& url) {
	try {
		return url.size() <= 1024 && HttpConnection::parseUrl(url).scheme == "https";
	} catch(const Exception&) {
		return false;
	}
}

void RemoteFile::download(const string& path, const string& agent, HttpConnection::Options options, const std::function<void (int64_t)>& progress) const {
	// (Until it is known to be good it has another name.)
	const auto partial = path + ".part";
	File::ensureDirectory(path);
	try {
		{
			File output(partial, File::WRITE, File::CREATE | File::TRUNCATE);
			Sha256 hash;
			int64_t done = 0;
			auto last = std::chrono::steady_clock::now();
			HttpConnection connection(agent);
			options.httpsOnly = true;
			options.maxBody = static_cast<uint64_t>(size);
			options.timeoutMs = 6 * 3600 * 1000ull;
			options.idleTimeoutMs = 60000;
			connection.downloadBlocking(url, options, [&](const HttpConnection&, const uint8_t* data, size_t length) {
				output.write(data, length);
				hash.add(data, length);
				done += static_cast<int64_t>(length);
				if(const auto now = std::chrono::steady_clock::now(); now - last > std::chrono::milliseconds(200)) {
					last = now;
					if(progress) progress(done);
				}
			});
			output.flush();
			if(done != size || hash.hex() != sha256) {
				throw Exception(_("What was downloaded is not the package that was announced"));
			}
		}
		File::deleteFile(path);
		File::renameFile(partial, path);
	} catch(...) {
		File::deleteFile(partial);
		throw;
	}
}

} // namespace dcpp
