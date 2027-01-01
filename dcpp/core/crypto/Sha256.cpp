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
#include <dcpp/core/crypto/Sha256.h>

#include <algorithm>
#include <array>
#include <vector>

#include <openssl/evp.h>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/io/File.h>

namespace dcpp {

namespace {

void check(bool good) {
	if(!good) throw Exception("SHA-256 failed");
}

} // unnamed namespace

void Sha256::Free::operator()(EVP_MD_CTX* context) const noexcept {
	EVP_MD_CTX_free(context);
}

Sha256::Sha256() : context(EVP_MD_CTX_new()) {
	check(context && EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) == 1);
}

void Sha256::add(const void* data, size_t size) {
	check(EVP_DigestUpdate(context.get(), data, size) == 1);
}

string Sha256::hex() {
	std::array<unsigned char, EVP_MAX_MD_SIZE> digest;
	unsigned int size = 0;
	check(EVP_DigestFinal_ex(context.get(), digest.data(), &size) == 1);
	static const char digits[] = "0123456789abcdef";
	string text;
	for(unsigned i = 0; i < size; ++i) {
		text += digits[digest[i] >> 4];
		text += digits[digest[i] & 15];
	}
	return text;
}

string Sha256::of(const void* data, size_t size) {
	Sha256 hash;
	hash.add(data, size);
	return hash.hex();
}

string Sha256::ofFile(const string& path) {
	File input(path, File::READ, File::OPEN);
	Sha256 hash;
	std::vector<char> buffer(1024 * 1024);
	for(size_t size = buffer.size(); (size = input.read(buffer.data(), size)) > 0; size = buffer.size()) {
		hash.add(buffer.data(), size);
	}
	return hash.hex();
}

bool Sha256::valid(const string& hex) noexcept {
	return hex.size() == 64 && std::all_of(hex.begin(), hex.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

} // namespace dcpp
