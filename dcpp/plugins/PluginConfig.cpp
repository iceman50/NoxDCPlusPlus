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
#include <dcpp/plugins/PluginConfig.h>

#include <algorithm>
#include <charconv>

#include <dcpp/core/io/File.h>
#include <dcpp/core/io/xml/SimpleXML.h>

namespace dcpp {

namespace {
bool parseInt(const string& text, int64_t& out) noexcept {
	if(text.empty()) return false;
	const auto* end = text.data() + text.size();
	const auto result = std::from_chars(text.data(), end, out);
	return result.ec == std::errc() && result.ptr == end;
}

bool parseBool(const string& text, int64_t& out) noexcept {
	if(text == "1" || text == "true") { out = 1; return true; }
	if(text == "0" || text == "false") { out = 0; return true; }
	return false;
}
}

PluginConfigStore::PluginConfigStore(string path, vector<PluginSettingDecl> declared) :
	file(std::move(path)), schema(std::move(declared))
{
}

void PluginConfigStore::setSchema(vector<PluginSettingDecl> declared) {
	std::lock_guard<std::mutex> lock(mutex);
	schema = std::move(declared);
}

const PluginSettingDecl* PluginConfigStore::declaration(const string& key) const {
	for(const auto& decl: schema) if(decl.key == key) return &decl;
	return nullptr;
}

PluginConfigStore::Kind PluginConfigStore::kindOf(const PluginSettingDecl& decl) {
	if(decl.type == "bool") return Kind::Bool;
	if(decl.type == "int") return Kind::Int;
	return Kind::String;
}

dcapi2_status PluginConfigStore::checkDeclared(const PluginSettingDecl* decl, Kind kind) const {
	if(decl && kindOf(*decl) != kind) return DCAPI2_E_TYPE;
	return DCAPI2_OK;
}

bool PluginConfigStore::defaultEntry(const PluginSettingDecl& decl, Entry& out) const {
	if(!decl.hasDefault) return false;
	out.kind = kindOf(decl);
	switch(out.kind) {
	case Kind::Bool: return parseBool(decl.defaultValue, out.number);
	case Kind::Int: return parseInt(decl.defaultValue, out.number);
	default: out.text = decl.defaultValue; return true;
	}
}

bool PluginConfigStore::find(const string& key, Entry& out) const {
	auto i = values.find(key);
	if(i != values.end()) { out = i->second; return true; }
	if(const auto* decl = declaration(key)) return defaultEntry(*decl, out);
	return false;
}

dcapi2_status PluginConfigStore::getString(const string& key, string& out) const {
	if(!validPluginSettingKey(key)) return DCAPI2_E_ARG;
	std::lock_guard<std::mutex> lock(mutex);
	Entry entry;
	if(!find(key, entry)) return DCAPI2_E_NOTFOUND;
	if(entry.kind != Kind::String) return DCAPI2_E_TYPE;
	out = entry.text;
	return DCAPI2_OK;
}

dcapi2_status PluginConfigStore::getInt(const string& key, int64_t& out) const {
	if(!validPluginSettingKey(key)) return DCAPI2_E_ARG;
	std::lock_guard<std::mutex> lock(mutex);
	Entry entry;
	if(!find(key, entry)) return DCAPI2_E_NOTFOUND;
	if(entry.kind != Kind::Int) return DCAPI2_E_TYPE;
	out = entry.number;
	return DCAPI2_OK;
}

dcapi2_status PluginConfigStore::getBool(const string& key, int32_t& out) const {
	if(!validPluginSettingKey(key)) return DCAPI2_E_ARG;
	std::lock_guard<std::mutex> lock(mutex);
	Entry entry;
	if(!find(key, entry)) return DCAPI2_E_NOTFOUND;
	if(entry.kind != Kind::Bool) return DCAPI2_E_TYPE;
	out = entry.number ? 1 : 0;
	return DCAPI2_OK;
}

dcapi2_status PluginConfigStore::store(const string& key, Entry entry) {
	// The lock is held by the caller.
	auto i = values.find(key);
	const size_t old = i == values.end() ? 0 : key.size() + i->second.text.size() + 16;
	const size_t now = key.size() + entry.text.size() + 16;
	if(i == values.end() && values.size() >= MaxKeys) return DCAPI2_E_LIMIT;
	if(totalBytes - old + now > MaxTotalBytes) return DCAPI2_E_LIMIT;
	if(i != values.end() && i->second.kind == entry.kind && i->second.text == entry.text && i->second.number == entry.number)
		return DCAPI2_OK; // nothing changed
	totalBytes = totalBytes - old + now;
	values[key] = std::move(entry);
	isDirty = true;
	return DCAPI2_OK;
}

dcapi2_status PluginConfigStore::setString(const string& key, const string& value) {
	if(!validPluginSettingKey(key) || value.size() > MaxValueBytes || !validPluginText(value.data(), value.size()))
		return DCAPI2_E_ARG;
	std::lock_guard<std::mutex> lock(mutex);
	const auto* decl = declaration(key);
	if(auto status = checkDeclared(decl, Kind::String)) return status;
	if(decl && decl->type == "choice") {
		const auto known = std::any_of(decl->choices.begin(), decl->choices.end(),
			[&](const auto& choice) { return choice.first == value; });
		if(!known) return DCAPI2_E_ARG;
	}
	Entry entry;
	entry.kind = Kind::String;
	entry.text = value;
	return store(key, std::move(entry));
}

dcapi2_status PluginConfigStore::setInt(const string& key, int64_t value) {
	if(!validPluginSettingKey(key)) return DCAPI2_E_ARG;
	std::lock_guard<std::mutex> lock(mutex);
	const auto* decl = declaration(key);
	if(auto status = checkDeclared(decl, Kind::Int)) return status;
	if(decl && decl->hasRange && (value < decl->min || value > decl->max)) return DCAPI2_E_ARG;
	Entry entry;
	entry.kind = Kind::Int;
	entry.number = value;
	return store(key, std::move(entry));
}

dcapi2_status PluginConfigStore::setBool(const string& key, bool value) {
	if(!validPluginSettingKey(key)) return DCAPI2_E_ARG;
	std::lock_guard<std::mutex> lock(mutex);
	if(auto status = checkDeclared(declaration(key), Kind::Bool)) return status;
	Entry entry;
	entry.kind = Kind::Bool;
	entry.number = value ? 1 : 0;
	return store(key, std::move(entry));
}

dcapi2_status PluginConfigStore::remove(const string& key) {
	if(!validPluginSettingKey(key)) return DCAPI2_E_ARG;
	std::lock_guard<std::mutex> lock(mutex);
	auto i = values.find(key);
	if(i == values.end()) return DCAPI2_E_NOTFOUND;
	totalBytes -= std::min(totalBytes, key.size() + i->second.text.size() + 16);
	values.erase(i);
	isDirty = true;
	return DCAPI2_OK;
}

string PluginConfigStore::textOf(const string& key) const {
	std::lock_guard<std::mutex> lock(mutex);
	Entry entry;
	if(!find(key, entry)) return string();
	return entry.kind == Kind::String ? entry.text : std::to_string(entry.number);
}

bool PluginConfigStore::has(const string& key) const {
	std::lock_guard<std::mutex> lock(mutex);
	return values.count(key) != 0;
}

dcapi2_status PluginConfigStore::setFromText(const string& key, const string& text) {
	if(!validPluginSettingKey(key)) return DCAPI2_E_ARG;
	Kind kind;
	{
		std::lock_guard<std::mutex> lock(mutex);
		const auto* decl = declaration(key);
		if(!decl) return DCAPI2_E_NOTFOUND;
		kind = kindOf(*decl);
	}
	int64_t number = 0;
	switch(kind) {
	case Kind::Bool:
		if(!parseBool(text, number)) return DCAPI2_E_ARG;
		return setBool(key, number != 0);
	case Kind::Int:
		if(!parseInt(text, number)) return DCAPI2_E_ARG;
		return setInt(key, number);
	default:
		return setString(key, text);
	}
}

bool PluginConfigStore::dirty() const {
	std::lock_guard<std::mutex> lock(mutex);
	return isDirty;
}

size_t PluginConfigStore::size() const {
	std::lock_guard<std::mutex> lock(mutex);
	return values.size();
}

string PluginConfigStore::problem() const {
	std::lock_guard<std::mutex> lock(mutex);
	return lastProblem;
}

string PluginConfigStore::serialize() const {
	SimpleXML xml(SimpleXML::FLAG_CHECK_VALUE_SIZE);
	xml.addTag("PluginSettings");
	xml.addChildAttrib("Version", 1);
	xml.stepIn();
	for(const auto& item: values) {
		const auto& entry = item.second;
		xml.addTag("Value", entry.kind == Kind::String ? entry.text : std::to_string(entry.number));
		xml.addChildAttrib("Key", item.first);
		xml.addChildAttrib("Type", string(1, static_cast<char>(entry.kind)));
	}
	xml.stepOut();
	return SimpleXML::utf8Header + xml.toXML();
}

bool PluginConfigStore::flush() noexcept {
	std::lock_guard<std::mutex> lock(mutex);
	if(!isDirty) return true;
	try {
		File::ensureDirectory(file);
		pluginWriteFileAtomically(file, serialize());
		isDirty = false;
		return true;
	} catch(const std::exception& e) {
		lastProblem = e.what();
	} catch(...) {
		lastProblem = "unknown error";
	}
	return false;
}

void PluginConfigStore::load() {
	std::lock_guard<std::mutex> lock(mutex);
	values.clear();
	totalBytes = 0;
	isDirty = false;
	lastProblem.clear();
	try {
		const auto size = File::getSize(file);
		if(size < 0) return;                              // no file yet
		if(static_cast<uint64_t>(size) > 4 * MaxTotalBytes) throw Exception("The settings file is too large");
		string content = File(file, File::READ, File::OPEN).read();
		SimpleXML xml;
		if(!xml.fromXML(content)) throw Exception("The settings file ends too early");
		if(!xml.findChild("PluginSettings")) throw Exception("The settings file has no PluginSettings element");
		xml.stepIn();
		while(xml.findChild("Value")) {
			const auto key = xml.getChildAttrib("Key");
			const auto type = xml.getChildAttrib("Type");
			const auto& text = xml.getChildData();
			if(!validPluginSettingKey(key) || type.size() != 1 || values.size() >= MaxKeys ||
				text.size() > MaxValueBytes || !validPluginText(text.data(), text.size()) || values.count(key))
				continue;
			Entry entry;
			if(type[0] == 's') { entry.kind = Kind::String; entry.text = text; }
			else if(type[0] == 'i') { entry.kind = Kind::Int; if(!parseInt(text, entry.number)) continue; }
			else if(type[0] == 'b') { entry.kind = Kind::Bool; if(!parseBool(text, entry.number)) continue; }
			else continue;
			totalBytes += key.size() + entry.text.size() + 16;
			values.emplace(key, std::move(entry));
		}
		xml.stepOut();
	} catch(const std::exception& e) {
		values.clear(); totalBytes = 0;
		lastProblem = e.what();
	}
	if(!lastProblem.empty()) {
		const auto moved = pluginMoveAside(file);
		lastProblem += moved.empty() ? string() : " (kept as " + moved + ")";
	}
}

} // namespace dcpp
