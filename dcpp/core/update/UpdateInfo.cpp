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
#include <optional>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/header/format.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/core/update/SignedText.h>
#include <dcpp/util/Util.h>

namespace dcpp {

const char* const UpdateInfo::ADDRESS = "https://github.com/iceman50/NoxDCPlusPlus/releases/latest/download/version.xml";
const char* const UpdateInfo::PUBLIC_KEY = "scBzgzsGgcwOP2LBqQtUrs8k1LzbElqMSeX+fB/WJ0A=";

namespace {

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

string childData(SimpleXML& xml, const string& name) {
	xml.resetCurrentChild();
	return xml.findChild(name) ? xml.getChildData() : Util::emptyString;
}

} // unnamed namespace

const UpdateInfo::Package* UpdateInfo::find(const string& system, const string& kind) const {
	const auto found = std::find_if(packages.begin(), packages.end(), [&](const Package& package) {
		return package.system == system && package.kind == kind;
	});
	return found != packages.end() ? &*found : nullptr;
}

UpdateInfo UpdateInfo::read(const string& text, const string& publicKey) {
	const auto parts = text.size() <= MAX_SIZE ? SignedText::split(text) : std::nullopt;
	if(!parts) {
		throw Exception(_("The version file has no signature"));
	}
	if(!parts->signedWith(publicKey)) {
		throw Exception(_("The signature of the version file is not that of NoxDC++"));
	}

	const auto refuse = [] { throw Exception(_("The version file is damaged")); };
	UpdateInfo info;
	SimpleXML xml;
	xml.fromXML(parts->body);
	if(!xml.findChild("NoxDCPlusPlus")) refuse();
	xml.stepIn();
	info.version = childData(xml, "Version");
	info.date = childData(xml, "Date");
	info.page = childData(xml, "Page");
	info.notes = childData(xml, "Notes");
	if(!numbers(info.version) || !RemoteFile::secure(info.page)) refuse();
	xml.resetCurrentChild();
	while(xml.findChild("Package")) {
		Package package;
		package.system = xml.getChildAttrib("System");
		package.kind = xml.getChildAttrib("Kind");
		package.size = xml.getLongLongChildAttrib("Size");
		package.sha256 = xml.getChildAttrib("SHA256");
		package.url = xml.getChildData();
		if(!package.valid(MAX_PACKAGE_SIZE)) refuse();
		info.packages.push_back(std::move(package));
	}
	return info;
}

bool UpdateInfo::newer(const string& version, const string& than) {
	const auto a = numbers(version), b = numbers(than);
	return a && b && *a > *b;
}

} // namespace dcpp
