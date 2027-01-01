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
#include <dcpp/plugins/PluginPackage.h>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <set>

#include <openssl/evp.h>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/compress/Archive.h>
#include <dcpp/core/io/FsPath.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/util/Util.h>

namespace dcpp {

struct PluginPackageInfo::Contents {
	std::map<string, string> files;   // package path -> bytes
};

namespace {
constexpr size_t maxEntries = 1024;
constexpr uint64_t maxFileBytes = 64ull * 1024 * 1024;
constexpr uint64_t maxTotalBytes = 128ull * 1024 * 1024;
constexpr size_t maxManifestBytes = 256 * 1024;

bool knownPlatform(const string& platform) {
	return platform == "pe-x64" || platform == "pe-arm64" || platform == "elf-x64" || platform == "elf-arm64";
}

bool parseInt64(const string& text, int64_t& out) {
	if(text.empty()) return false;
	const auto* end = text.data() + text.size();
	const auto result = std::from_chars(text.data(), end, out);
	return result.ec == std::errc() && result.ptr == end;
}

bool validHost(const string& host) {
	if(host.empty() || host.size() > 253) return false;
	if(host.front() == '.' || host.back() == '.' || host.front() == '-') return false;
	return std::all_of(host.begin(), host.end(), [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-';
	});
}

string lower(string s) {
	for(auto& c: s) if(c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
	return s;
}

/** White space around a text of the manifest is not part of it (an element written on several lines). */
void trimSpace(string& text) {
	const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
	size_t begin = 0, end = text.size();
	while(begin < end && space(text[begin])) ++begin;
	while(end > begin && space(text[end - 1])) --end;
	text = text.substr(begin, end - begin);
}

/** The characters in text that is valid UTF-8 (the bytes that start one). */
size_t characters(const string& text) {
	size_t count = 0;
	for(const auto c: text) if((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++count;
	return count;
}

/** Text the plugin keeps as data (a default value): valid text of at most maxLength characters. */
void requireText(const string& value, size_t maxLength, const char* what) {
	if(value.size() > 4 * maxLength || !validPluginText(value.data(), value.size()) || characters(value) > maxLength)
		throw Exception(string("The manifest has an invalid ") + what);
}

/** Text the user reads to tell what the plugin is: no control, direction or line-separating characters (a name that
draws as another name, a line that ends where the dialog shows more), and one line unless it is a description. */
void requireLabel(const string& value, size_t maxLength, const char* what, bool multiline = false) {
	if(value.size() > 4 * maxLength || !validPluginLabel(value.data(), value.size(), multiline) || characters(value) > maxLength)
		throw Exception(string("The manifest has an invalid ") + what);
}
}

const char* PluginPackage::hostPlatform() noexcept {
#if defined(_WIN32)
# if defined(__x86_64__) || defined(_M_X64)
	return "pe-x64";
# elif defined(__aarch64__) || defined(_M_ARM64)
	return "pe-arm64";
# else
#  error Unsupported platform for plugins
# endif
#else
# if defined(__x86_64__)
	return "elf-x64";
# elif defined(__aarch64__)
	return "elf-arm64";
# else
#  error Unsupported platform for plugins
# endif
#endif
}

string PluginPackage::sha256Hex(const void* data, size_t size) {
	unsigned char digest[EVP_MAX_MD_SIZE];
	unsigned int length = 0;
	if(EVP_Digest(data, size, digest, &length, EVP_sha256(), nullptr) != 1) throw Exception("SHA-256 failed");
	static const char digits[] = "0123456789abcdef";
	string hex;
	for(unsigned i = 0; i < length; ++i) { hex += digits[digest[i] >> 4]; hex += digits[digest[i] & 15]; }
	return hex;
}

string PluginPackage::sha256FileHex(const string& path) {
	File input(path, File::READ, File::OPEN);
	auto* context = EVP_MD_CTX_new();
	if(!context) throw Exception("Out of memory");
	try {
		if(EVP_DigestInit_ex(context, EVP_sha256(), nullptr) != 1) throw Exception("SHA-256 failed");
		std::vector<char> buffer(1024 * 1024);
		for(;;) {
			size_t count = buffer.size();
			count = input.read(buffer.data(), count);
			if(count == 0) break;
			if(EVP_DigestUpdate(context, buffer.data(), count) != 1) throw Exception("SHA-256 failed");
		}
		unsigned char digest[EVP_MAX_MD_SIZE];
		unsigned int length = 0;
		if(EVP_DigestFinal_ex(context, digest, &length) != 1) throw Exception("SHA-256 failed");
		EVP_MD_CTX_free(context);
		static const char digits[] = "0123456789abcdef";
		string hex;
		for(unsigned i = 0; i < length; ++i) { hex += digits[digest[i] >> 4]; hex += digits[digest[i] & 15]; }
		return hex;
	} catch(...) {
		EVP_MD_CTX_free(context);
		throw;
	}
}

PluginPackageInfo PluginPackage::parseManifest(const string& manifest, const string& displayName) {
	SimpleXML xml;
	try { if(!xml.fromXML(manifest)) throw Exception("it ends too early"); }
	catch(const Exception& e) { throw Exception(displayName + " has an unreadable manifest: " + e.getError()); }
	if(!xml.findChild("dcext2")) throw Exception(displayName + " is not a DCAPI2 plugin package (no dcext2 manifest)");
	xml.stepIn();

	PluginPackageInfo info;
	const auto single = [&xml](const string& tag, string& out, bool required) {
		xml.resetCurrentChild();
		if(xml.findChild(tag)) {
			out = xml.getChildData();
			if(xml.findChild(tag)) throw Exception("The manifest repeats the " + tag + " element");
		} else if(required) {
			throw Exception("The manifest has no " + tag + " element");
		}
	};

	string apiVersion;
	single("ApiVersion", apiVersion, true);
	{
		const auto dot = apiVersion.find('.');
		int64_t major = 0, minor = 0;
		if(dot == string::npos || !parseInt64(apiVersion.substr(0, dot), major) || !parseInt64(apiVersion.substr(dot + 1), minor) ||
			major < 0 || minor < 0)
			throw Exception("The manifest has an invalid ApiVersion");
		if(major != DCAPI2_MAJOR) throw Exception(displayName + " needs DCAPI " + apiVersion + ", which this program does not offer");
		if(static_cast<uint64_t>(minor) > DCAPI2_MINOR)
			throw Exception(displayName + " needs DCAPI " + apiVersion + "; this program offers " + std::to_string(DCAPI2_MAJOR) + "." + std::to_string(DCAPI2_MINOR));
	}

	string uuid;
	single("UUID", uuid, true);
	info.uuid = canonicalPluginUuid(uuid);
	if(info.uuid.empty()) throw Exception("The manifest has an invalid UUID");
	single("Name", info.name, true);
	trimSpace(info.name);
	if(info.name.empty()) throw Exception("The manifest has an empty name");
	single("Version", info.version, true);
	if(!validPluginVersion(info.version)) throw Exception("The manifest has an invalid version (use 1.2.3)");
	single("Author", info.author, false);
	single("Description", info.description, false);
	single("Website", info.website, false);
	trimSpace(info.author);
	trimSpace(info.description);
	trimSpace(info.website);
	requireLabel(info.name, 100, "name");
	requireLabel(info.author, 200, "author");
	requireLabel(info.description, 4000, "description", true);
	if(!info.website.empty() && !validPluginWebsite(info.website))
		throw Exception("The website must be an http or https address made of the characters of a plain URL");

	info.ui = "optional";
	{
		string ui;
		single("Ui", ui, false);
		if(!ui.empty()) {
			if(ui != "none" && ui != "optional" && ui != "required") throw Exception("The manifest's Ui must be none, optional or required");
			info.ui = ui;
		}
	}

	xml.resetCurrentChild();
	if(xml.findChild("Capabilities")) {
		xml.stepIn();
		while(xml.findChild("Capability")) {
			const auto name = xml.getChildData();
			const auto bit = pluginCapabilityBit(name);
			if(!bit) throw Exception("The manifest asks for a capability this program does not know: " + name);
			info.requested |= bit;
		}
		xml.stepOut();
	}

	xml.resetCurrentChild();
	if(xml.findChild("HttpHosts")) {
		xml.stepIn();
		while(xml.findChild("Host")) {
			const auto host = lower(xml.getChildData());
			if(!validHost(host)) throw Exception("The manifest lists an invalid HTTP host: " + host);
			if(std::find(info.httpHosts.begin(), info.httpHosts.end(), host) == info.httpHosts.end()) info.httpHosts.push_back(host);
			if(info.httpHosts.size() > 32) throw Exception("The manifest lists too many HTTP hosts");
		}
		xml.stepOut();
	}
	if((info.requested & DCAPI2_CAP_HTTP) && info.httpHosts.empty())
		throw Exception("The manifest asks for the http capability without listing any host");

	xml.resetCurrentChild();
	if(xml.findChild("Dependencies")) {
		xml.stepIn();
		while(xml.findChild("Plugin")) {
			const auto dependency = canonicalPluginUuid(xml.getChildData());
			if(dependency.empty()) throw Exception("The manifest lists an invalid dependency");
			if(dependency != info.uuid && std::find(info.dependencies.begin(), info.dependencies.end(), dependency) == info.dependencies.end())
				info.dependencies.push_back(dependency);
			if(info.dependencies.size() > 32) throw Exception("The manifest lists too many dependencies");
		}
		xml.stepOut();
	}

	xml.resetCurrentChild();
	if(xml.findChild("Settings")) {
		xml.stepIn();
		std::set<string> keys;
		while(xml.findChild("Setting")) {
			PluginSettingDecl decl;
			decl.key = xml.getChildAttrib("Key");
			decl.type = xml.getChildAttrib("Type");
			decl.label = xml.getChildAttrib("Label");
			decl.help = xml.getChildAttrib("Help");
			if(!validPluginSettingKey(decl.key) || !keys.insert(decl.key).second || keys.size() > 64)
				throw Exception("The manifest declares an invalid or repeated setting key: " + decl.key);
			if(decl.type != "bool" && decl.type != "int" && decl.type != "string" && decl.type != "choice" &&
				decl.type != "path" && decl.type != "password")
				throw Exception("The setting " + decl.key + " has an unknown type");
			requireLabel(decl.label, 200, "setting label");
			requireLabel(decl.help, 1000, "setting help", true);
			if(decl.label.empty()) decl.label = decl.key;
			const auto defaultText = xml.getChildAttrib("Default");
			decl.defaultValue = defaultText;
			// An empty default is a default for the text types; for bool and int it is "none".
			decl.hasDefault = !defaultText.empty() || decl.type == "string" || decl.type == "path" || decl.type == "password";
			requireText(decl.defaultValue, 1000, "setting default");
			if(decl.type == "int") {
				const auto min = xml.getChildAttrib("Min"), max = xml.getChildAttrib("Max");
				if(!min.empty() || !max.empty()) {
					if(!parseInt64(min, decl.min) || !parseInt64(max, decl.max) || decl.min > decl.max)
						throw Exception("The setting " + decl.key + " has an invalid range");
					decl.hasRange = true;
				}
				int64_t value;
				if(decl.hasDefault && (!parseInt64(decl.defaultValue, value) || (decl.hasRange && (value < decl.min || value > decl.max))))
					throw Exception("The setting " + decl.key + " has an invalid default");
			} else if(decl.type == "bool") {
				if(decl.hasDefault && decl.defaultValue != "0" && decl.defaultValue != "1" && decl.defaultValue != "true" && decl.defaultValue != "false")
					throw Exception("The setting " + decl.key + " has an invalid default");
			}
			xml.stepIn();
			while(xml.findChild("Choice")) {
				if(decl.type != "choice") throw Exception("The setting " + decl.key + " has choices but is not a choice");
				auto value = xml.getChildAttrib("Value");
				auto label = xml.getChildAttrib("Label");
				requireLabel(value, 200, "choice value");
				requireLabel(label, 200, "choice label");
				if(value.empty() || decl.choices.size() >= 64) throw Exception("The setting " + decl.key + " has an invalid choice");
				decl.choices.emplace_back(std::move(value), label.empty() ? value : std::move(label));
			}
			xml.stepOut();
			if(decl.type == "choice") {
				if(decl.choices.empty()) throw Exception("The setting " + decl.key + " has no choices");
				if(decl.hasDefault && std::none_of(decl.choices.begin(), decl.choices.end(), [&](const auto& c) { return c.first == decl.defaultValue; }))
					decl.hasDefault = false;
			}
			info.settings.push_back(std::move(decl));
		}
		xml.stepOut();
	}

	const string platform = hostPlatform();
	xml.resetCurrentChild();
	while(xml.findChild("Plugin")) {
		const auto where = xml.getChildAttrib("Platform");
		if(!knownPlatform(where)) throw Exception("The manifest names an unknown platform: " + where);
		if(where != platform) continue;
		if(!info.binary.empty()) throw Exception("The manifest has two plugin binaries for this platform");
		info.binary = xml.getChildData();
	}
	if(info.binary.empty()) throw Exception(displayName + " has no plugin for this platform (" + platform + ")");

	xml.resetCurrentChild();
	if(xml.findChild("Files")) {
		xml.stepIn();
		while(xml.findChild("File")) {
			const auto where = xml.getChildAttrib("Platform");
			if(!where.empty() && !knownPlatform(where)) throw Exception("The manifest names an unknown platform: " + where);
			if(where.empty() || where == platform) info.files.push_back(xml.getChildData());
			if(info.files.size() > maxEntries) throw Exception("The manifest lists too many files");
		}
		xml.stepOut();
	}
	xml.stepOut();
	return info;
}

PluginPackageInfo PluginPackage::read(const string& path) {
	const auto displayName = Util::getFileName(path);
	Archive archive(path);
	const auto entries = archive.packageEntries(maxEntries, maxFileBytes, maxTotalBytes);
	const auto manifest = archive.readFile("info.xml", maxManifestBytes);
	auto info = parseManifest(manifest, displayName);
	info.path = path;
	info.manifest = manifest;

	auto contents = std::make_shared<PluginPackageInfo::Contents>();
	auto names = info.files;
	names.push_back(info.binary);
	std::set<string> targets;
	for(const auto& name: names) {
		if(!Archive::isPackagePath(name) || std::find(entries.begin(), entries.end(), name) == entries.end() || contents->files.count(name))
			throw Exception("The manifest names a missing or invalid file: " + name);
		auto target = lower(name == info.binary ? Util::getFileName(name, '/') : name);
		if(!targets.insert(target).second) throw Exception("The package would install two files under one name");
		contents->files.emplace(name, archive.readFile(name, maxFileBytes));
	}
	for(const auto& target: targets) {
		for(auto slash = target.find('/'); slash != string::npos; slash = target.find('/', slash + 1))
			if(targets.count(target.substr(0, slash))) throw Exception("The package would install a file where a folder is needed");
	}
	const auto& binary = contents->files.at(info.binary);
	if(binary.empty()) throw Exception("The plugin binary is empty");
	info.sha256 = sha256Hex(binary.data(), binary.size());
	info.binarySize = binary.size();
	info.contents = std::move(contents);
	return info;
}

void PluginPackage::writeFiles(const PluginPackageInfo& info, const string& folder) {
	if(!info.contents) throw Exception("The package was not read");
	namespace fs = std::filesystem;
	try {
		const auto base = toFsPath(folder);
		for(const auto& entry: info.contents->files) {
			const auto relative = entry.first == info.binary ? Util::getFileName(info.binary, '/') : entry.first;
			const auto file = base / toFsPath(relative);
			fs::create_directories(file.parent_path());
			// A file that is there with the same bytes stays: a library of an earlier try may still be loaded.
			if(File::getSize(fromFsPath(file)) == static_cast<int64_t>(entry.second.size())) {
				bool same = false;
				try { same = File(fromFsPath(file), File::READ, File::OPEN).read() == entry.second; } catch(const Exception&) { }
				if(same) continue;
			}
			File output(fromFsPath(file), File::WRITE, File::CREATE | File::TRUNCATE);
			output.write(entry.second);
			output.close();
		}
	} catch(const fs::filesystem_error& e) {
		throw Exception(e.what());
	}
}

} // namespace dcpp
