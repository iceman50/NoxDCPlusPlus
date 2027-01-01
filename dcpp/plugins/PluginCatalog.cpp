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
#include <dcpp/plugins/PluginCatalog.h>

#include <algorithm>
#include <charconv>
#include <set>
#include <utility>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/header/format.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/core/update/SignedText.h>
#include <dcpp/plugins/PluginPackage.h>
#include <dcpp/plugins/PluginTypes.h>
#include <dcpp/util/Util.h>

namespace dcpp {

const char* const PluginCatalog::ADDRESS = "https://github.com/iceman50/Plugin-DCAPI2/releases/latest/download/plugins.xml";
const char* const PluginCatalog::PUBLIC_KEY = "NTlEZGopWDlunbyl7UaDPJfIdcsdH80As40SoBCpz60=";

namespace {

/** Something is wrong with one of the plugins. */
struct Refused { };

void need(bool good) {
	if(!good) throw Refused();
}

string childData(SimpleXML& xml, const string& name) {
	xml.resetCurrentChild();
	return xml.findChild(name) ? xml.getChildData() : Util::emptyString;
}

/** Text that the user reads: as in a package, nothing that draws as something else, and not longer than it can be there. */
bool readable(const string& text, size_t size, bool multiline = false) {
	return text.size() <= size && validPluginLabel(text.data(), text.size(), multiline);
}

bool validDate(const string& date) {
	return date.size() == 10 && std::all_of(date.begin(), date.end(), [&date](const char& c) {
		const auto at = &c - date.data();
		return at == 4 || at == 7 ? c == '-' : c >= '0' && c <= '9';
	});
}

/** Whether this program has the plugin API of this version (x.y). */
bool offered(const string& version) {
	const char* const end = version.data() + version.size();
	unsigned major = 0, minor = 0;
	const auto first = std::from_chars(version.data(), end, major);
	need(first.ec == std::errc() && first.ptr != end && *first.ptr == '.');
	const auto second = std::from_chars(first.ptr + 1, end, minor);
	need(second.ec == std::errc() && second.ptr == end);
	return major == DCAPI2_MAJOR && minor <= DCAPI2_MINOR;
}

vector<string> group(SimpleXML& xml, const string& name, const string& each) {
	xml.resetCurrentChild();
	auto values = xml.findChild(name) ? xml.getChildDataList(each) : vector<string>();
	need(values.size() <= 64);
	return values;
}

PluginCatalog::Plugin readPlugin(SimpleXML& xml) {
	PluginCatalog::Plugin plugin;
	plugin.uuid = canonicalPluginUuid(childData(xml, "UUID"));
	plugin.name = childData(xml, "Name");
	plugin.version = childData(xml, "Version");
	plugin.author = childData(xml, "Author");
	plugin.description = childData(xml, "Description");
	plugin.website = childData(xml, "Website");
	plugin.apiVersion = childData(xml, "ApiVersion");
	need(!plugin.uuid.empty() && !plugin.name.empty() && validPluginVersion(plugin.version));
	need(readable(plugin.name, 400) && readable(plugin.author, 800) && readable(plugin.description, 16000, true));
	need(plugin.website.empty() || validPluginWebsite(plugin.website));
	plugin.apiOffered = offered(plugin.apiVersion);
	for(const auto& name: group(xml, "Capabilities", "Capability")) {
		const auto bit = pluginCapabilityBit(name);
		// (A newer plugin API may have others.)
		need(bit || !plugin.apiOffered);
		plugin.capabilities |= bit;
	}
	plugin.platforms = group(xml, "Platforms", "Platform");
	xml.resetCurrentChild();
	need(xml.findChild("Package"));
	plugin.size = xml.getLongLongChildAttrib("Size");
	plugin.sha256 = xml.getChildAttrib("SHA256");
	plugin.url = xml.getChildData();
	need(plugin.valid(PluginCatalog::MAX_PACKAGE_SIZE));
	return plugin;
}

} // unnamed namespace

bool PluginCatalog::Plugin::forThisSystem() const {
	return std::find(platforms.begin(), platforms.end(), PluginPackage::hostPlatform()) != platforms.end();
}

void PluginCatalog::Plugin::check(const PluginPackageInfo& package) const {
	if(package.uuid != uuid || comparePluginVersions(package.version, version) != 0) {
		throw Exception(str(F_("The package has another plugin in it than the list says: %1% %2%") % package.name % package.version));
	}
	if(package.requested & ~capabilities) {
		throw Exception(_("The plugin asks to be allowed to do more than the list says"));
	}
}

PluginCatalog PluginCatalog::read(const string& text, bool mustBeOfficial, const string& publicKey) {
	if(text.size() > MAX_SIZE) throw Exception(_("The plugin list is too large"));
	PluginCatalog catalog;
	const auto parts = SignedText::split(text);
	catalog.official = parts && parts->signedWith(publicKey);
	if(mustBeOfficial && !catalog.official) throw Exception(_("The plugin list does not have the signature of NoxDC++"));

	SimpleXML xml;
	const auto refuse = [] { throw Exception(_("There is no plugin list at this address")); };
	try {
		if(!xml.fromXML(parts ? parts->body : text) || !xml.findChild("PluginList")) refuse();
	} catch(const SimpleXMLException&) {
		refuse();
	}
	if(xml.getChildAttrib("Format") != "1") throw Exception(_("The plugin list is for a newer version of NoxDC++"));
	xml.stepIn();
	if(auto title = childData(xml, "Name"); readable(title, 200)) catalog.name = std::move(title);
	if(auto date = childData(xml, "Date"); validDate(date)) catalog.date = std::move(date);
	if(auto website = childData(xml, "Website"); validPluginWebsite(website)) catalog.website = std::move(website);

	std::set<string> known;
	xml.resetCurrentChild();
	for(size_t count = 0; xml.findChild("Plugin"); ++count) {
		if(count >= MAX_PLUGINS) throw Exception(_("The plugin list is too large"));
		xml.stepIn();
		try {
			auto plugin = readPlugin(xml);
			need(known.insert(plugin.uuid).second);
			catalog.plugins.push_back(std::move(plugin));
		} catch(const Refused&) {
			++catalog.refused;
		}
		xml.stepOut();
	}
	return catalog;
}

} // namespace dcpp
