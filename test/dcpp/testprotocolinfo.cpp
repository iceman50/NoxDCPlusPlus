/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"

#include <algorithm>
#include <chrono>
#include <filesystem>

#include <dcpp/events/LogManager.h>
#include <dcpp/protocol/PeerProtocol.h>
#include <dcpp/protocol/ProtocolFeatures.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/core/timer/TimerManager.h>

using namespace dcpp;

namespace {

bool has(const ProtocolFeatures::List& list, const string& feature) {
	return std::find(list.begin(), list.end(), feature) != list.end();
}

CID cidOf(int number) {
	uint8_t data[CID::SIZE] = { 0 };
	for(size_t i = 0; i < sizeof(number); ++i) {
		data[i] = static_cast<uint8_t>(number >> (8 * i));
	}
	return CID(data);
}

class ProtocolFeaturesTest : public ::testing::Test {
public:
	void SetUp() override {
		const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
		configPath = (std::filesystem::temp_directory_path() /
			("dcpp-protocolfeatures-test-" + std::to_string(ticks))).string() + PATH_SEPARATOR;

		Util::PathsMap paths;
		paths[Util::PATH_USER_CONFIG] = configPath;
		paths[Util::PATH_USER_LOCAL] = configPath;
		paths[Util::PATH_GLOBAL_CONFIG] = configPath;
		paths[Util::PATH_RESOURCES] = configPath;
		paths[Util::PATH_LOCALE] = configPath;
		paths[Util::PATH_DOWNLOADS] = configPath;
		paths[Util::PATH_FILE_LISTS] = configPath;
		paths[Util::PATH_HUB_LISTS] = configPath;
		paths[Util::PATH_NOTEPAD] = configPath + "Notepad.txt";
		Util::initialize(paths);

		SettingsManager::newInstance();
		LogManager::newInstance();
		TimerManager::newInstance();
	}

	void TearDown() override {
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		std::filesystem::remove_all(configPath);
	}

	static void set(SettingsManager::BoolSetting setting, bool value) {
		SettingsManager::getInstance()->set(setting, value);
	}

private:
	string configPath;
};

}

TEST_F(ProtocolFeaturesTest, TheHubFeaturesFollowTheSettingsAndCarryNoPrefix) {
	set(SettingsManager::HUB_USER_COMMANDS, true);
	set(SettingsManager::SEND_BLOOM, true);
	set(SettingsManager::ENABLE_RICH_TEXT, true);
	auto all = ProtocolFeatures::adcHub();
	for(const auto& feature: { "BAS0", "BASE", "TIGR", "UCM0", "BLO0", "ZLIF", "HBRI", "RTF0", "BBS0" }) {
		EXPECT_TRUE(has(all, feature)) << feature;
	}
	for(const auto& feature: all) {
		EXPECT_EQ(4u, feature.size()) << feature;
		EXPECT_NE("AD", feature.substr(0, 2)) << feature;
	}

	set(SettingsManager::HUB_USER_COMMANDS, false);
	set(SettingsManager::SEND_BLOOM, false);
	set(SettingsManager::ENABLE_RICH_TEXT, false);
	const auto some = ProtocolFeatures::adcHub();
	EXPECT_FALSE(has(some, "UCM0"));
	EXPECT_FALSE(has(some, "BLO0"));
	EXPECT_FALSE(has(some, "RTF0"));
	EXPECT_TRUE(has(some, "BASE"));
}

TEST_F(ProtocolFeaturesTest, TheInfoFeaturesTellHowTheUserCanBeReached) {
	set(SettingsManager::ENABLE_RICH_TEXT, true);
	// No certificate in the test: no encryption features either.
	auto passive = ProtocolFeatures::adcInfo(false, false, false, true);
	EXPECT_TRUE(has(passive, "SEGA"));
	EXPECT_TRUE(has(passive, "RTF0"));
	EXPECT_TRUE(has(passive, "NAT0"));
	EXPECT_FALSE(has(passive, "TCP4"));
	EXPECT_FALSE(has(passive, "TCP6"));

	auto active = ProtocolFeatures::adcInfo(false, true, true, false);
	for(const auto& feature: { "TCP4", "UDP4", "TCP6", "UDP6" }) {
		EXPECT_TRUE(has(active, feature)) << feature;
	}
	EXPECT_FALSE(has(active, "NAT0"));

	// The SU of an INF is a comma list.
	EXPECT_EQ("SEGA,RTF0,TCP4,UDP4", ProtocolFeatures::join(ProtocolFeatures::adcInfo(false, true, false, false), ","));
	EXPECT_EQ("", ProtocolFeatures::join({}));
	// A typical connection can be told without a connectivity manager.
	EXPECT_TRUE(has(ProtocolFeatures::adcInfoTypical(), "SEGA"));
}

TEST_F(ProtocolFeaturesTest, TheUserFeaturesFollowTheSettings) {
	set(SettingsManager::COMPRESS_TRANSFERS, true);
	set(SettingsManager::ENABLE_RICH_TEXT, true);
	const auto adc = ProtocolFeatures::adcClient(false);
	for(const auto& feature: { "BAS0", "BASE", "TIGR", "BZIP", "MCN1", "CPMI", "ZLIG", "ZST1", "RTF0" }) {
		EXPECT_TRUE(has(adc, feature)) << feature;
	}
	EXPECT_FALSE(has(adc, "PFT1")) << "private transfers need the secure connection";

	set(SettingsManager::COMPRESS_TRANSFERS, false);
	EXPECT_FALSE(has(ProtocolFeatures::adcClient(true), "ZLIG"));

	const auto nmdc = ProtocolFeatures::nmdcClient(false);
	EXPECT_EQ((ProtocolFeatures::List { "MiniSlots", "XmlBZList", "ADCGet", "TTHL", "TTHF" }), nmdc);
	const auto channel = ProtocolFeatures::nmdcClient(true);
	EXPECT_EQ("CCPM", channel.back());
	set(SettingsManager::COMPRESS_TRANSFERS, true);
	EXPECT_TRUE(has(ProtocolFeatures::nmdcClient(false), "ZLIG"));
	EXPECT_TRUE(has(ProtocolFeatures::nmdcClient(false), "ZST1"));
}

TEST_F(ProtocolFeaturesTest, TheNmdcHubFeaturesStartWithTheFixedOnes) {
	const auto hub = ProtocolFeatures::nmdcHub();
	const ProtocolFeatures::List fixed { "UserCommand", "NoGetINFO", "NoHello", "UserIP2", "TTHSearch", "ZPipe0", "FailOver" };
	ASSERT_GE(hub.size(), fixed.size());
	EXPECT_TRUE(std::equal(fixed.begin(), fixed.end(), hub.begin()));
	// Without a crypto manager, there is nothing to give out.
	EXPECT_EQ("", ProtocolFeatures::nmdcLock());
	EXPECT_EQ("", ProtocolFeatures::nmdcPk());
}

TEST_F(ProtocolFeaturesTest, FeaturesAreExplainedInPlainWordsOnlyWhenKnown) {
	for(const auto& feature: { "BASE", "TIGR", "ZLIG", "ZST1", "CCPM", "TLS", "MiniSlots", "TCP4", "NAT0", "SUDP", "CPMI", "HBRI" }) {
		EXPECT_FALSE(ProtocolFeatures::describe(feature).empty()) << feature;
	}
	EXPECT_EQ("", ProtocolFeatures::describe("NOSUCH"));
	EXPECT_EQ("", ProtocolFeatures::describe(""));
	// Everything this program announces is explained, whatever the settings.
	set(SettingsManager::COMPRESS_TRANSFERS, true);
	set(SettingsManager::HUB_USER_COMMANDS, true);
	set(SettingsManager::SEND_BLOOM, true);
	set(SettingsManager::ENABLE_RICH_TEXT, true);
	set(SettingsManager::ENABLE_PRIVATE_SEND, true);
	for(const auto& list: { ProtocolFeatures::adcHub(), ProtocolFeatures::adcClient(true), ProtocolFeatures::nmdcHub(),
		ProtocolFeatures::nmdcClient(true), ProtocolFeatures::adcInfo(true, true, true, true) })
	{
		for(const auto& feature: list) {
			EXPECT_FALSE(ProtocolFeatures::describe(feature).empty()) << feature;
		}
	}
	// What a user's client announces to a peer is explained the same way.
	EXPECT_TRUE(has(ProtocolFeatures::adcClient(true), "CPMI"));
	EXPECT_TRUE(has(ProtocolFeatures::adcClient(true), "PFT1"));
}

TEST_F(ProtocolFeaturesTest, EveryFeatureOfTheProtocolCatalogIsExplained) {
	// What the Protocol Analyzer's catalog lists (what other clients and hubs announce), then what only this program does.
	const char* adc[] = {
		"BASE", "BAS0", "TIGR", "BZIP", "ZLIF", "ZLIG", "PING", "DFAV", "UCMD", "UCM0", "RTF0", "BBS0", "BLOM", "BLO0", "NATT",
		"NAT0", "PFSR", "KEYP", "SUDP", "SUD1", "TYPE", "FEED", "SEGA", "ADCS", "ADC0", "ONID", "ASCH", "RDEX", "TCP4", "TCP6",
		"UDP4", "UDP6", "HBRI", "MCN1", "CPMI", "CCPM", "UBN1", "PFT1", "ZST1"
	};
	const char* nmdc[] = {
		"ADCGet", "BotList", "UserIP2", "BotINFO", "HubINFO", "HubTopic", "IN", "MCTo", "NickChange", "ClientNick",
		"FeaturedNetworks", "ZLine", "ZPipe0", "GetZBlock", "ClientID", "UserCommand", "NoHello", "ChatOnly", "QuickList",
		"TTHSearch", "XmlBZList", "MiniSlots", "TTHL", "TTHF", "TTHS", "ZLIG", "ACTM", "NoGetINFO", "BZList", "CHUNK", "OpPlus",
		"Feed", "SaltPass", "IPv4", "IP64", "TLS", "NAT", "DHT0", "FailOver", "NickRule", "SearchRule", "HubURL", "CCPM"
	};
	for(const auto feature: adc) {
		EXPECT_FALSE(ProtocolFeatures::describe(feature).empty()) << "ADC " << feature;
	}
	for(const auto feature: nmdc) {
		EXPECT_FALSE(ProtocolFeatures::describe(feature).empty()) << "NMDC " << feature;
	}

	// Names are matched exactly, so that NMDC's "Feed" and ADC's "FEED" keep their own meanings.
	EXPECT_NE(ProtocolFeatures::describe("Feed"), ProtocolFeatures::describe("FEED"));
	EXPECT_EQ("", ProtocolFeatures::describe("feed"));
	// The versions are told apart where they differ on the wire.
	EXPECT_NE(ProtocolFeatures::describe("ADCS"), ProtocolFeatures::describe("ADC0"));
	EXPECT_NE(ProtocolFeatures::describe("BASE"), ProtocolFeatures::describe("BAS0"));
}

TEST(PeerProtocolsTest, TheLockAndThePkAreKeptWithTheHubThatSentTheUser) {
	PeerProtocols peers;
	PeerProtocol peer;
	EXPECT_FALSE(peers.get(cidOf(1), peer));

	peers.setLock(cidOf(1), "EXTENDEDPROTOCOLABC", "DCPLUSPLUS0.883Ref=dchub://hub.example:411");
	ASSERT_TRUE(peers.get(cidOf(1), peer));
	EXPECT_FALSE(peer.adc);
	EXPECT_EQ("EXTENDEDPROTOCOLABC", peer.lock);
	EXPECT_EQ("DCPLUSPLUS0.883", peer.pk);
	EXPECT_EQ("dchub://hub.example:411", peer.referrer);
	EXPECT_NE(0, peer.seen);
	EXPECT_FALSE(peers.get(cidOf(2), peer));

	peers.setLock(cidOf(1), "LOCK", "Plain");
	ASSERT_TRUE(peers.get(cidOf(1), peer));
	EXPECT_EQ("Plain", peer.pk);
	EXPECT_EQ("", peer.referrer);
}

TEST(PeerProtocolsTest, WhatTheOtherSideSaysIsMadePrintableAndBounded) {
	PeerProtocols peers;
	PeerProtocol peer;
	peers.setLock(cidOf(1), string("A\r\nB\x01") + string(500, 'x'), "Pk\t\xc3\xa9");
	ASSERT_TRUE(peers.get(cidOf(1), peer));
	EXPECT_EQ(PeerProtocols::maxText, peer.lock.size());
	EXPECT_EQ(string::npos, peer.lock.find_first_of("\r\n\x01"));
	EXPECT_EQ("Pk???", peer.pk);

	vector<string> many;
	for(int i = 0; i < 200; ++i) {
		many.push_back("F" + std::to_string(i));
	}
	many.push_back(string(100, 'y'));
	peers.setSupports(cidOf(2), true, many);
	ASSERT_TRUE(peers.get(cidOf(2), peer));
	EXPECT_TRUE(peer.adc);
	EXPECT_EQ(PeerProtocols::maxSupports, peer.supports.size());

	peers.setSupports(cidOf(2), true, { "", "ADCGet", string(100, 'y') });
	ASSERT_TRUE(peers.get(cidOf(2), peer));
	ASSERT_EQ(2u, peer.supports.size());
	EXPECT_EQ("ADCGet", peer.supports[0]);
	EXPECT_EQ(PeerProtocols::maxSupport, peer.supports[1].size());
}

TEST(PeerProtocolsTest, ANewConnectionReplacesWhatTheLastOneSaid) {
	PeerProtocols peers;
	PeerProtocol peer;
	peers.setLock(cidOf(1), "LOCK", "Pk");
	peers.setSupports(cidOf(1), false, { "TTHF", "ADCGet" });
	ASSERT_TRUE(peers.get(cidOf(1), peer));
	EXPECT_EQ(2u, peer.supports.size());
	peers.setSupports(cidOf(1), false, { "TTHF" });
	ASSERT_TRUE(peers.get(cidOf(1), peer));
	EXPECT_EQ(1u, peer.supports.size());
	EXPECT_EQ("Pk", peer.pk);
	// A new lock begins a new connection, which has said nothing about its features yet.
	peers.setLock(cidOf(1), "LOCK", "Pk2");
	ASSERT_TRUE(peers.get(cidOf(1), peer));
	EXPECT_TRUE(peer.supports.empty());
	// The other protocol starts over.
	peers.setSupports(cidOf(1), true, { "BASE" });
	ASSERT_TRUE(peers.get(cidOf(1), peer));
	EXPECT_TRUE(peer.adc);
	EXPECT_EQ("", peer.pk);
}

TEST(PeerProtocolsTest, OnlyAFewUsersAreKeptAndTheOldestGoFirst) {
	PeerProtocols peers;
	for(size_t i = 0; i < PeerProtocols::maxPeers + 10; ++i) {
		peers.setSupports(cidOf(static_cast<int>(i)), true, { "BASE" });
		EXPECT_LE(peers.size(), PeerProtocols::maxPeers);
	}
	EXPECT_EQ(PeerProtocols::maxPeers, peers.size());
	PeerProtocol peer;
	EXPECT_TRUE(peers.get(cidOf(static_cast<int>(PeerProtocols::maxPeers) + 9), peer));
	peers.clear();
	EXPECT_EQ(0u, peers.size());
}
