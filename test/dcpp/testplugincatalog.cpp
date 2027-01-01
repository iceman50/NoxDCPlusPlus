/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"
#include "signer.h"

#include <dcpp/core/classes/Exception.h>
#include <dcpp/plugins/PluginCatalog.h>
#include <dcpp/plugins/PluginPackage.h>
#include <dcpp/plugins/PluginTypes.h>

#include <map>
#include <string>

using namespace dcpp;

namespace {

const std::string HASH(64, 'a');
const std::string UUID = "{6dff9936-8c34-4eee-b098-fc4520149ada}";

/** The element of a plugin; `changes` are the lines that another one has in the place of its own (an empty one is not there). */
std::string plugin(const std::map<std::string, std::string>& changes = {}) {
	std::map<std::string, std::string> lines {
		{ "UUID", "<UUID>" + UUID + "</UUID>" }, { "Name", "<Name>Buddy &amp; Alert</Name>" }, { "Version", "<Version>1.00</Version>" },
		{ "ApiVersion", "<ApiVersion>2.0</ApiVersion>" }, { "Author", "<Author>iceman50</Author>" },
		{ "Description", "<Description>Tells you.\n\nA second line.</Description>" }, { "Website", "<Website>https://example.org/buddy</Website>" },
		{ "Capabilities", "<Capabilities><Capability>hub.read</Capability><Capability>ui.menu</Capability></Capabilities>" },
		{ "Platforms", std::string("<Platforms><Platform>") + PluginPackage::hostPlatform() + "</Platform><Platform>elf-riscv64</Platform></Platforms>" },
		{ "Package", "<Package Size=\"1234\" SHA256=\"" + HASH + "\">https://example.org/get/BuddyAlert.dcext2</Package>" }
	};
	std::string text = "\t<Plugin>\n";
	for(const auto& change: changes) lines[change.first] = change.second;
	for(const auto& line: lines) text += "\t\t" + line.second + "\n";
	return text + "\t</Plugin>\n";
}

std::string list(const std::string& plugins = plugin(), const std::string& format = "1") {
	return "<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\"?>\n<PluginList Format=\"" + format + "\">\n\t<Name>A list</Name>\n"
		"\t<Date>2027-01-01</Date>\n\t<Website>https://example.org/</Website>\n" + plugins + "</PluginList>\n";
}

/** What is said when it is not taken; nothing when it is. */
std::string refusal(const std::string& text, bool official = false, const std::string& key = PluginCatalog::PUBLIC_KEY) {
	try {
		PluginCatalog::read(text, official, key);
		return {};
	} catch(const Exception& e) {
		return e.getError();
	}
}

std::string package(const std::string& url, const std::string& size = "1234", const std::string& hash = HASH) {
	return "<Package Size=\"" + size + "\" SHA256=\"" + hash + "\">" + url + "</Package>";
}

} // namespace

TEST(testplugincatalog, a_list_of_anyone_is_read_and_is_not_official) {
	const auto catalog = PluginCatalog::read(list(), false);
	EXPECT_FALSE(catalog.official);
	EXPECT_EQ(catalog.name, "A list");
	EXPECT_EQ(catalog.date, "2027-01-01");
	EXPECT_EQ(catalog.website, "https://example.org/");
	EXPECT_EQ(catalog.refused, 0u);
	ASSERT_EQ(catalog.plugins.size(), 1u);
	const auto& one = catalog.plugins[0];
	EXPECT_EQ(one.uuid, UUID);
	EXPECT_EQ(one.name, "Buddy & Alert");
	EXPECT_EQ(one.version, "1.00");
	EXPECT_EQ(one.author, "iceman50");
	EXPECT_EQ(one.description, "Tells you.\n\nA second line.");
	EXPECT_EQ(one.website, "https://example.org/buddy");
	EXPECT_EQ(one.capabilities, pluginCapabilityBit("hub.read") | pluginCapabilityBit("ui.menu"));
	EXPECT_EQ(one.url, "https://example.org/get/BuddyAlert.dcext2");
	EXPECT_EQ(one.fileName(), "BuddyAlert.dcext2");
	EXPECT_EQ(one.size, 1234);
	EXPECT_EQ(one.sha256, HASH);
	EXPECT_TRUE(one.apiOffered);
	EXPECT_TRUE(one.forThisSystem());
	EXPECT_TRUE(PluginCatalog::read(list(""), false).plugins.empty());
}

TEST(testplugincatalog, only_the_signature_of_NoxDC_makes_it_official) {
	const Signer signer, other;
	const auto key = signer.publicKey();
	const auto good = signer.sign(list());
	EXPECT_TRUE(PluginCatalog::read(good, true, key).official);
	EXPECT_TRUE(PluginCatalog::read(good, false, key).official);
	EXPECT_EQ(PluginCatalog::read(good, true, key).plugins.size(), 1u);

	// Where the list of NoxDC++ is expected, nothing else is taken; elsewhere it is a list like any other.
	auto changed = good;
	changed.replace(changed.find("BuddyAlert.dcext2"), 5, "Devil");
	for(const auto& text: { list(), other.sign(list()), changed, good + "<!-- -->\n", good + good }) {
		EXPECT_NE(refusal(text, true, key).find("signature"), std::string::npos) << text;
	}
	EXPECT_FALSE(PluginCatalog::read(other.sign(list()), false, key).official);
	EXPECT_FALSE(PluginCatalog::read(changed, false, key).official);
	// The key that is in the program is not that of the test.
	EXPECT_NE(refusal(good, true), "");
}

TEST(testplugincatalog, what_is_no_list_is_refused) {
	for(const auto& text: { "", "\n", "PK\x03\x04", "<!DOCTYPE html><html><body>Not found</body></html>", "<dcext2/>", "<PluginList Format=\"1\">",
		"<PluginList Format=\"1\"><Plugin>", "<Other><PluginList Format=\"1\"/></Other>" }) {
		EXPECT_NE(refusal(text), "") << text;
	}
	EXPECT_EQ(refusal(list("", "1")), "");
	// (Text that is not UTF-8 is no XML.)
	EXPECT_NE(refusal(list(plugin({ { "Description", "<Description>\xFF\xFE</Description>" } }))), "");
	for(const auto& format: { "", "0", "2", "1.1" }) {
		EXPECT_NE(refusal(list(plugin(), format)), "") << format;
	}
	EXPECT_NE(refusal(list(plugin() + std::string(PluginCatalog::MAX_SIZE, ' '))), "");
	std::string many;
	for(size_t i = 0; i <= PluginCatalog::MAX_PLUGINS; ++i) many += "<Plugin/>";
	EXPECT_NE(refusal(list(many)), "");
}

TEST(testplugincatalog, a_plugin_with_something_wrong_is_left_out_and_the_others_are_there) {
	const auto other = plugin({ { "UUID", "<UUID>{00000000-0000-0000-0000-000000000001}</UUID>" } });
	const auto leftOut = [&other](const std::map<std::string, std::string>& changes) {
		const auto catalog = PluginCatalog::read(list(plugin(changes) + other), false);
		return catalog.refused == 1 && catalog.plugins.size() == 1 && catalog.plugins[0].uuid != UUID;
	};
	EXPECT_FALSE(leftOut({}));
	for(const auto& tag: { "UUID", "Name", "Version", "ApiVersion", "Package" }) {
		EXPECT_TRUE(leftOut({ { tag, "" } })) << tag;
	}
	for(const auto& change: std::vector<std::pair<std::string, std::string>> {
		{ "UUID", "<UUID>6dff9936</UUID>" }, { "UUID", "<UUID>..\\..\\x</UUID>" }, { "Version", "<Version>1.0-beta</Version>" }, { "ApiVersion", "<ApiVersion>2</ApiVersion>" },
		{ "ApiVersion", "<ApiVersion>2.0.1</ApiVersion>" }, { "ApiVersion", "<ApiVersion>-2.0</ApiVersion>" },
		// A name that is drawn as another one, and one that goes on below.
		{ "Name", "<Name>Good\xE2\x80\xAE" "drowssaP</Name>" }, { "Name", "<Name>One\nTwo</Name>" }, { "Name", "<Name>" + std::string(401, 'x') + "</Name>" },
		{ "Author", "<Author>A\nB</Author>" }, { "Description", "<Description>" + std::string(16001, 'x') + "</Description>" },
		{ "Website", "<Website>javascript:alert(1)</Website>" }, { "Website", "<Website>https://a\"b.org/</Website>" },
		{ "Capabilities", "<Capabilities><Capability>everything</Capability></Capabilities>" },
		{ "Package", package("http://example.org/a.dcext2") }, { "Package", package("file:///C:/a.dcext2") }, { "Package", package("https://example.org/") },
		{ "Package", package("https://example.org/..%5Ca.dcext2") }, { "Package", package("https://user@example.org/a.dcext2") }, { "Package", package("https://example.org/a.dcext2", "0") },
		{ "Package", package("https://example.org/a.dcext2", "-1") }, { "Package", package("https://example.org/a.dcext2", "999999999999") },
		{ "Package", package("https://example.org/a.dcext2", "1", std::string(63, 'a')) }, { "Package", package("https://example.org/a.dcext2", "1", std::string(64, 'A')) }
	}) {
		EXPECT_TRUE(leftOut({ change })) << change.second;
	}
	// The same plugin twice: the first one counts.
	const auto twice = PluginCatalog::read(list(plugin() + plugin({ { "Version", "<Version>9.0</Version>" }, { "UUID", "<UUID>{6DFF9936-8C34-4EEE-B098-FC4520149ADA}</UUID>" } })), false);
	EXPECT_EQ(twice.refused, 1u);
	ASSERT_EQ(twice.plugins.size(), 1u);
	EXPECT_EQ(twice.plugins[0].version, "1.00");
}

TEST(testplugincatalog, what_this_program_cannot_run_is_in_the_list_and_says_so) {
	const auto read = [](const std::map<std::string, std::string>& changes) {
		const auto catalog = PluginCatalog::read(list(plugin(changes)), false);
		return catalog.plugins.size() == 1 ? catalog.plugins[0] : PluginCatalog::Plugin();
	};
	EXPECT_TRUE(read({}).apiOffered);
	// (A newer plugin API may have abilities that this program does not know.)
	for(const auto& version: { "2.1", "3.0", "1.0" }) {
		const auto newer = read({ { "ApiVersion", std::string("<ApiVersion>") + version + "</ApiVersion>" }, { "Capabilities", "<Capabilities><Capability>time.travel</Capability></Capabilities>" } });
		EXPECT_EQ(newer.uuid, UUID) << version;
		EXPECT_FALSE(newer.apiOffered) << version;
	}
	for(const auto& platforms: { "", "<Platforms/>", "<Platforms><Platform>elf-riscv64</Platform></Platforms>" }) {
		const auto other = read({ { "Platforms", platforms } });
		EXPECT_EQ(other.uuid, UUID) << platforms;
		EXPECT_FALSE(other.forThisSystem()) << platforms;
	}
}

TEST(testplugincatalog, a_package_has_to_be_what_the_list_says) {
	const auto one = PluginCatalog::read(list(), false).plugins.at(0);
	PluginPackageInfo package;
	package.uuid = UUID;
	package.version = "1.0";
	package.requested = pluginCapabilityBit("hub.read");
	EXPECT_NO_THROW(one.check(package));
	auto other = package;
	other.uuid = "{00000000-0000-0000-0000-000000000001}";
	EXPECT_THROW(one.check(other), Exception);
	other = package;
	other.version = "1.1";
	EXPECT_THROW(one.check(other), Exception);
	other = package;
	other.requested |= pluginCapabilityBit("chat.read");
	EXPECT_THROW(one.check(other), Exception);
}
