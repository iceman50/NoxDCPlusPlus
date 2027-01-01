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

#ifndef DCPLUSPLUS_DCPP_SHA256_H
#define DCPLUSPLUS_DCPP_SHA256_H

#include <cstddef>
#include <memory>
#include <string>

typedef struct evp_md_ctx_st EVP_MD_CTX;

namespace dcpp {

using std::string;

/** The SHA-256 of what comes in parts. Everything of it throws Exception when it can't be made. */
class Sha256 {
public:
	Sha256();

	void add(const void* data, size_t size);
	/** In lower-case hexadecimal. Nothing can be added after it. */
	string hex();

	static string of(const void* data, size_t size);
	static string ofFile(const string& path);
	/** Whether this is how one is written: 64 hexadecimal digits in lower case. */
	static bool valid(const string& hex) noexcept;

private:
	struct Free {
		void operator()(EVP_MD_CTX* context) const noexcept;
	};
	std::unique_ptr<EVP_MD_CTX, Free> context;
};

} // namespace dcpp

#endif
