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
#include <dcpp/plugins/PluginTypes.h>

#include <algorithm>
#include <cstring>
#include <ctime>
#include <filesystem>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/io/File.h>
#include <dcpp/util/Util.h>

namespace dcpp {

namespace {
const PluginCapabilityInfo capabilityTable[] = {
	{ "chat.read", DCAPI2_CAP_CHAT_READ, "Read chat and private messages" },
	{ "chat.write", DCAPI2_CAP_CHAT_WRITE, "Send chat, private and local messages" },
	{ "chat.intercept", DCAPI2_CAP_CHAT_INTERCEPT, "Drop, change and decorate chat messages" },
	{ "net.tap", DCAPI2_CAP_NET_TAP, "Watch protocol traffic with hubs and peers (passwords removed)" },
	{ "net.tap.credentials", DCAPI2_CAP_NET_TAP_CREDENTIALS, "Watch protocol traffic including passwords and the private ID" },
	{ "net.intercept", DCAPI2_CAP_NET_INTERCEPT, "Drop and change protocol traffic; send on peer connections" },
	{ "net.udp.send", DCAPI2_CAP_NET_UDP_SEND, "Send UDP datagrams to addresses on the internet" },
	{ "hub.read", DCAPI2_CAP_HUB_READ, "List hubs and look up users" },
	{ "hub.control", DCAPI2_CAP_HUB_CONTROL, "Connect to and close hubs, send and emulate hub commands" },
	{ "queue.read", DCAPI2_CAP_QUEUE_READ, "Look at the download queue" },
	{ "queue.write", DCAPI2_CAP_QUEUE_WRITE, "Add, remove and prioritize downloads" },
	{ "http", DCAPI2_CAP_HTTP, "Download from the web sites the plugin lists" },
	{ "core.stats", DCAPI2_CAP_CORE_STATS, "Read statistics: share size, speeds, slots, totals" },
	{ "ui.menu", DCAPI2_CAP_UI_MENU, "Add menu items" },
	{ "ui.view", DCAPI2_CAP_UI_VIEW, "Open log views" },
	{ "ui.notify", DCAPI2_CAP_UI_NOTIFY, "Show notifications and play sounds" },
	{ "ui.native", DCAPI2_CAP_UI_NATIVE, "Use the native windows of the program (full access to the interface)" },
};

bool hexDigit(char c) noexcept { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
}

const PluginCapabilityInfo* pluginCapabilities(size_t& count) noexcept {
	count = sizeof(capabilityTable) / sizeof(capabilityTable[0]);
	return capabilityTable;
}

uint64_t pluginCapabilityBit(const string& name) noexcept {
	for(const auto& info: capabilityTable) if(name == info.name) return info.bit;
	return 0;
}

vector<string> pluginCapabilityNames(uint64_t mask) {
	vector<string> names;
	for(const auto& info: capabilityTable) if(mask & info.bit) names.push_back(info.name);
	return names;
}

uint64_t pluginAllCapabilities() noexcept {
	uint64_t all = 0;
	for(const auto& info: capabilityTable) all |= info.bit;
	return all;
}

bool validPluginSettingKey(const string& key) noexcept {
	if(key.empty() || key.size() > 64) return false;
	return std::all_of(key.begin(), key.end(), [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
	});
}

bool validPluginUuid(const string& uuid) noexcept {
	if(uuid.size() != 38 || uuid.front() != '{' || uuid.back() != '}') return false;
	for(size_t i = 1; i + 1 < uuid.size(); ++i) {
		const auto at = i - 1; // position inside the braces
		if(at == 8 || at == 13 || at == 18 || at == 23) { if(uuid[i] != '-') return false; }
		else if(!hexDigit(uuid[i])) return false;
	}
	return true;
}

string canonicalPluginUuid(const string& uuid) {
	if(!validPluginUuid(uuid)) return string();
	string canonical(uuid);
	for(auto& c: canonical) if(c >= 'A' && c <= 'F') c = static_cast<char>(c - 'A' + 'a');
	return canonical;
}

bool validPluginVersion(const string& version) noexcept {
	if(version.empty() || version.size() > 40) return false;
	size_t parts = 1, digits = 0;
	for(auto c: version) {
		if(c == '.') {
			if(!digits) return false;
			digits = 0;
			if(++parts > 4) return false;
		} else if(c >= '0' && c <= '9') {
			if(++digits > 9) return false;
		} else return false;
	}
	return digits > 0;
}

int comparePluginVersions(const string& a, const string& b) noexcept {
	auto next = [](const string& s, size_t& pos) -> uint64_t {
		if(pos >= s.size()) return 0;
		uint64_t value = 0;
		while(pos < s.size() && s[pos] != '.') value = value * 10 + static_cast<uint64_t>(s[pos++] - '0');
		if(pos < s.size()) ++pos;
		return value;
	};
	size_t pa = 0, pb = 0;
	for(int i = 0; i < 4; ++i) {
		const auto x = next(a, pa), y = next(b, pb);
		if(x != y) return x < y ? -1 : 1;
	}
	return 0;
}

bool validPluginText(const char* data, size_t length) noexcept {
	size_t i = 0;
	while(i < length) {
		const auto c = static_cast<unsigned char>(data[i]);
		size_t extra;
		uint32_t code;
		if(c < 0x80) {
			if(c < 0x20 && c != '\t' && c != '\n' && c != '\r') return false;
			if(c == 0x7f) return false;
			++i;
			continue;
		}
		if(c >= 0xC2 && c <= 0xDF) { extra = 1; code = c & 0x1F; }
		else if(c >= 0xE0 && c <= 0xEF) { extra = 2; code = c & 0x0F; }
		else if(c >= 0xF0 && c <= 0xF4) { extra = 3; code = c & 0x07; }
		else return false;
		if(i + extra >= length) return false;
		for(size_t k = 1; k <= extra; ++k) {
			const auto cc = static_cast<unsigned char>(data[i + k]);
			if((cc & 0xC0) != 0x80) return false;
			code = (code << 6) | (cc & 0x3F);
		}
		if((extra == 2 && code < 0x800) || (extra == 3 && (code < 0x10000 || code > 0x10FFFF))) return false;
		if(code >= 0xD800 && code <= 0xDFFF) return false;
		i += extra + 1;
	}
	return true;
}

bool validPluginLabel(const char* data, size_t length, bool multiline) noexcept {
	if(!validPluginText(data, length)) return false;
	// What follows works on bytes of text that is known to be valid UTF-8.
	for(size_t i = 0; i < length; ++i) {
		const auto c = static_cast<unsigned char>(data[i]);
		if(c == '\t' || c == '\r' || c == '\n') {
			if(!multiline) return false;
		} else if(c == 0xC2) {
			const auto b1 = static_cast<unsigned char>(data[i + 1]);
			if(b1 >= 0x80 && b1 <= 0x9F) return false;                       // C1 controls, among them NEL
		} else if(c == 0xE2) {
			const auto b1 = static_cast<unsigned char>(data[i + 1]), b2 = static_cast<unsigned char>(data[i + 2]);
			if(b1 == 0x80 && b2 >= 0xA8 && b2 <= 0xAE) return false;         // U+2028, U+2029, U+202A-U+202E
			if(b1 == 0x81 && b2 >= 0xA6 && b2 <= 0xA9) return false;         // U+2066-U+2069
		}
	}
	return true;
}

bool validPluginWebsite(const string& url) noexcept {
	if(url.size() > 500) return false;
	const auto startsWith = [&url](const char* prefix) noexcept {
		size_t n = 0;
		for(; prefix[n]; ++n) {
			if(n >= url.size()) return false;
			auto c = url[n];
			if(c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
			if(c != prefix[n]) return false;
		}
		return true;
	};
	size_t pos = 0;
	if(startsWith("https://")) pos = 8;
	else if(startsWith("http://")) pos = 7;
	else return false;

	// The authority: a host name or an address, then perhaps a port; nothing before the host.
	size_t end = url.find_first_of("/?#", pos);
	if(end == string::npos) end = url.size();
	size_t hostEnd = pos;
	while(hostEnd < end && url[hostEnd] != ':') ++hostEnd;
	if(hostEnd == pos || url[pos] == '.' || url[pos] == '-' || url[hostEnd - 1] == '.' || url[hostEnd - 1] == '-') return false;
	for(size_t i = pos; i < hostEnd; ++i) {
		const auto c = url[i];
		if(!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
	}
	if(hostEnd < end) {
		const auto digits = end - hostEnd - 1;
		if(digits == 0 || digits > 5) return false;
		for(size_t i = hostEnd + 1; i < end; ++i) if(url[i] < '0' || url[i] > '9') return false;
	}

	// The rest: the characters of RFC 3986 less the ones that could end an attribute or start a tag.
	for(size_t i = end; i < url.size(); ++i) {
		const auto c = url[i];
		const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
		if(!plain && (c == '\0' || !std::strchr("-._~:/?#[]!$&()*+,;=%", c))) return false;
	}
	return true;
}

void pluginReplaceFile(const string& from, const string& to) {
#ifdef _WIN32
	if(!MoveFileExW(File::toNativePath(from).c_str(), File::toNativePath(to).c_str(),
		MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		throw Exception(Util::translateError(GetLastError()));
	}
#else
	std::error_code error;
	std::filesystem::rename(std::filesystem::u8path(from), std::filesystem::u8path(to), error);
	if(error) throw Exception(error.message());
#endif
}

void pluginWriteFileAtomically(const string& path, const string& content) {
	const auto temporary = path + ".tmp";
	{
		File output(temporary, File::WRITE, File::CREATE | File::TRUNCATE);
		output.write(content);
		output.close();
	}
	try {
		pluginReplaceFile(temporary, path);
	} catch(...) {
		try { File::deleteFile(temporary); } catch(...) { }
		throw;
	}
}

string pluginMoveAside(const string& path) noexcept {
	try {
		if(File::getSize(path) < 0) return string();
		char stamp[32];
		const auto now = time(nullptr);
		tm local {};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif
		strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
		auto target = path + ".bad-" + stamp;
		for(int n = 2; File::getSize(target) >= 0 && n < 100; ++n) target = path + ".bad-" + stamp + "-" + std::to_string(n);
		File::renameFile(path, target);
		return target;
	} catch(...) {
		return string();
	}
}

} // namespace dcpp
