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
#include <dcpp/core/update/SignedText.h>

#include <algorithm>
#include <array>
#include <memory>

#include <openssl/evp.h>

namespace dcpp {

namespace {

/** Exactly `Size` bytes in base 64. */
template<size_t Size>
std::optional<std::array<unsigned char, Size>> decode(const string& text) {
	constexpr size_t letters = (Size + 2) / 3 * 4;
	constexpr size_t padding = (3 - Size % 3) % 3;
	if(text.size() != letters) return std::nullopt;
	std::array<unsigned char, letters / 4 * 3> bytes;
	if(EVP_DecodeBlock(bytes.data(), reinterpret_cast<const unsigned char*>(text.data()), static_cast<int>(text.size())) != static_cast<int>(bytes.size())) {
		return std::nullopt;
	}
	// (EVP_DecodeBlock counts the padding as bytes.)
	if(static_cast<size_t>(std::count(text.end() - 2, text.end(), '=')) != padding) return std::nullopt;
	std::array<unsigned char, Size> result;
	std::copy_n(bytes.begin(), Size, result.begin());
	return result;
}

} // unnamed namespace

std::optional<SignedText> SignedText::split(const string& text) {
	const string start = "<!-- signature: ", end = " -->";
	// The signature is the last line, and nothing comes after it.
	auto size = text.size();
	while(size > 0 && (text[size - 1] == '\n' || text[size - 1] == '\r')) --size;
	if(size == 0) return std::nullopt;
	const auto line = text.rfind('\n', size - 1);
	if(line == string::npos) return std::nullopt;
	const auto at = line + 1;
	if(size < at + start.size() + end.size() || text.compare(at, start.size(), start) != 0 || text.compare(size - end.size(), end.size(), end) != 0) {
		return std::nullopt;
	}
	return SignedText { text.substr(0, at), text.substr(at + start.size(), size - end.size() - at - start.size()) };
}

bool SignedText::signedWith(const string& publicKey) const {
	const auto key = decode<32>(publicKey);
	const auto sign = decode<64>(signature);
	if(!key || !sign) return false;
	const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pkey(
		EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, key->data(), key->size()), EVP_PKEY_free);
	const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
	return pkey && context && EVP_DigestVerifyInit(context.get(), nullptr, nullptr, nullptr, pkey.get()) == 1 &&
		EVP_DigestVerify(context.get(), sign->data(), sign->size(), reinterpret_cast<const unsigned char*>(body.data()), body.size()) == 1;
}

} // namespace dcpp
