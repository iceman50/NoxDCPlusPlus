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
#include <dcpp/core/update/UpdateInfo.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <memory>
#include <optional>

#include <openssl/evp.h>

#include <dcpp/connection/http/HttpConnection.h>
#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/header/format.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/util/Util.h>

namespace dcpp {

const char* const UpdateInfo::ADDRESS = "https://github.com/iceman50/NoxDCPlusPlus/releases/latest/download/version.xml";
const char* const UpdateInfo::PUBLIC_KEY = "scBzgzsGgcwOP2LBqQtUrs8k1LzbElqMSeX+fB/WJ0A=";

namespace {

constexpr const char* SIGNATURE = "<!-- signature: ";
constexpr const char* SIGNATURE_END = " -->";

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

bool signatureGood(const string& text, const string& signature, const string& publicKey) {
	const auto key = decode<32>(publicKey);
	const auto sign = decode<64>(signature);
	if(!key || !sign) return false;
	const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pkey(
		EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, key->data(), key->size()), EVP_PKEY_free);
	const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
	return pkey && context && EVP_DigestVerifyInit(context.get(), nullptr, nullptr, nullptr, pkey.get()) == 1 &&
		EVP_DigestVerify(context.get(), sign->data(), sign->size(), reinterpret_cast<const unsigned char*>(text.data()), text.size()) == 1;
}

std::optional<std::array<uint32_t, 3>> numbers(const string& version) {
	std::array<uint32_t, 3> result;
	const char* at = version.data();
	const char* const end = at + version.size();
	for(size_t i = 0; i < result.size(); ++i) {
		if(i > 0 && (at == end || *at++ != '.')) return std::nullopt;
		const auto read = std::from_chars(at, end, result[i]);
		if(read.ec != std::errc()) return std::nullopt;
		at = read.ptr;
	}
	return at == end ? std::optional(result) : std::nullopt;
}

bool secureUrl(const string& url) {
	try {
		return url.size() <= 1024 && HttpConnection::parseUrl(url).scheme == "https";
	} catch(const Exception&) {
		return false;
	}
}

string childData(SimpleXML& xml, const string& name) {
	xml.resetCurrentChild();
	return xml.findChild(name) ? xml.getChildData() : Util::emptyString;
}

} // unnamed namespace

string UpdateInfo::Package::fileName() const {
	auto name = url.substr(0, url.find_first_of("?#"));
	name = name.substr(name.rfind('/') + 1);
	const bool good = !name.empty() && name.size() <= 128 && name.front() != '.' && std::all_of(name.begin(), name.end(), [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '+' || c == '~' || c == '-';
	});
	return good ? name : Util::emptyString;
}

const UpdateInfo::Package* UpdateInfo::find(const string& system, const string& kind) const {
	const auto found = std::find_if(packages.begin(), packages.end(), [&](const Package& package) {
		return package.system == system && package.kind == kind;
	});
	return found != packages.end() ? &*found : nullptr;
}

UpdateInfo UpdateInfo::read(const string& text, const string& publicKey) {
	const string start = SIGNATURE, end = SIGNATURE_END;
	// The signature is the last line, and nothing comes after it.
	auto last = text;
	while(!last.empty() && (last.back() == '\n' || last.back() == '\r')) last.pop_back();
	const auto line = last.rfind('\n');
	if(text.size() > MAX_SIZE || line == string::npos || last.compare(line + 1, start.size(), start) != 0 ||
		last.size() < line + 1 + start.size() + end.size() || last.compare(last.size() - end.size(), end.size(), end) != 0)
	{
		throw Exception(_("The version file has no signature"));
	}
	const auto at = line + 1 + start.size();
	const auto body = text.substr(0, line + 1);
	if(!signatureGood(body, last.substr(at, last.size() - end.size() - at), publicKey)) {
		throw Exception(_("The signature of the version file is not that of NoxDC++"));
	}

	const auto refuse = [] { throw Exception(_("The version file is damaged")); };
	UpdateInfo info;
	SimpleXML xml;
	xml.fromXML(body);
	if(!xml.findChild("NoxDCPlusPlus")) refuse();
	xml.stepIn();
	info.version = childData(xml, "Version");
	info.date = childData(xml, "Date");
	info.page = childData(xml, "Page");
	info.notes = childData(xml, "Notes");
	if(!numbers(info.version) || !secureUrl(info.page)) refuse();
	xml.resetCurrentChild();
	while(xml.findChild("Package")) {
		Package package;
		package.system = xml.getChildAttrib("System");
		package.kind = xml.getChildAttrib("Kind");
		package.size = xml.getLongLongChildAttrib("Size");
		package.sha256 = xml.getChildAttrib("SHA256");
		package.url = xml.getChildData();
		const bool hash = package.sha256.size() == 64 && std::all_of(package.sha256.begin(), package.sha256.end(), [](char c) {
			return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
		});
		if(!hash || package.size <= 0 || package.size > MAX_PACKAGE_SIZE || !secureUrl(package.url) || package.fileName().empty()) refuse();
		info.packages.push_back(std::move(package));
	}
	return info;
}

bool UpdateInfo::newer(const string& version, const string& than) {
	const auto a = numbers(version), b = numbers(than);
	return a && b && *a > *b;
}

} // namespace dcpp
