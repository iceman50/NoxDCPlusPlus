/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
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
#include <dcpp/protocol/ProtocolFeatures.h>

#include <dcpp/connection/UserConnection.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/core/header/format.h>
#include <dcpp/hub/AdcHub.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/private/PrivateTransferProtocol.h>

namespace dcpp {

namespace {

/** A name that the hub constants have with the "AD" that adds it in a SUP, without it. */
string bare(const string& supportName) {
	return supportName.compare(0, 2, "AD") == 0 ? supportName.substr(2) : supportName;
}

struct Meaning {
	const char* feature;
	const char* text;
};

// What the features mean, in a few words each. Only those that are known for sure are here: the ones this program
// announces, and every ADC and NMDC feature of the Protocol Analyzer's catalog (its protocol-definitions.xml),
// which also lists what other clients and hubs announce. Names are matched exactly: NMDC's "Feed" is not ADC's "FEED".
const Meaning meanings[] = {
	// ADC: the base protocol and what the hub and the clients can do
	{ "BASE", N_("ADC base protocol") },
	{ "BAS0", N_("Legacy ADC/0.10 base protocol") },
	{ "TIGR", N_("Tiger tree hashes") },
	{ "BZIP", N_("Compressed file lists (bzip2)") },
	{ "ZLIF", N_("Compressed hub traffic (zlib)") },
	{ "PING", N_("Hub pinger information") },
	{ "DFAV", N_("Distributed favorites") },
	{ "UCMD", N_("Hub commands for users") },
	{ "UCM0", N_("Hub commands for users") },
	{ "BLOM", N_("Bloom filters for searches") },
	{ "BLO0", N_("Bloom filters for searches") },
	{ "BBS0", N_("Bulletin boards") },
	{ "MCN1", N_("Several connections with the same user") },
	{ "SEGA", N_("Searches by groups of file types") },
	{ "ASCH", N_("Advanced search") },
	{ "ONID", N_("Online-service identities") },
	{ "RDEX", N_("Extended redirects") },
	{ "FEED", N_("RSS feed notifications") },
	{ "TYPE", N_("Typing-state notifications") },
	{ "PFSR", N_("Partial-file sharing") },
	{ "UBN1", N_("Upload-bundle notifications (revision 1)") },
	{ "PFT1", N_("Private file transfers") },
	{ "HBRI", N_("Checks IPv4 and IPv6 connectivity through the hub") },
	{ "CPMI", N_("Typing and message-seen notices in private chat") },
	// ADC: encryption and addresses
	{ "ADCS", N_("Encrypted connections (ADCS/1.0)") },
	{ "ADC0", N_("Encrypted connections (ADCS/0.10)") },
	{ "KEYP", N_("TLS certificate keyprints") },
	{ "SUDP", N_("Encrypted search results") },
	{ "SUD1", N_("Encrypted UDP traffic (revision 1)") },
	{ "TCP4", N_("Accepts connections over IPv4") },
	{ "UDP4", N_("Gets search results over IPv4") },
	{ "TCP6", N_("Accepts connections over IPv6") },
	{ "UDP6", N_("Gets search results over IPv6") },
	{ "NATT", N_("NAT traversal") },
	{ "NAT0", N_("NAT traversal") },
	// Both
	{ "CCPM", N_("Direct encrypted private chat") },
	{ "RTF0", N_("Rich text in chat") },
	{ "ZLIG", N_("Compressed downloads (zlib)") },
	{ "ZST1", N_("Compressed downloads (Zstandard)") },
	// NMDC
	{ "TLS", N_("Encrypted connections") },
	{ "UserCommand", N_("Hub commands for users") },
	{ "NoGetINFO", N_("The hub sends everyone's information without being asked") },
	{ "NoHello", N_("No $Hello messages") },
	{ "UserIP2", N_("User addresses from the hub") },
	{ "TTHSearch", N_("Searches by TTH") },
	{ "ZPipe0", N_("Compressed hub traffic (zlib)") },
	{ "FailOver", N_("Failover hub addresses") },
	{ "MiniSlots", N_("Slots for small files") },
	{ "XmlBZList", N_("Compressed XML file lists") },
	{ "ADCGet", N_("ADC-style file requests") },
	{ "TTHL", N_("Tiger tree leaves on request") },
	{ "TTHF", N_("Files by TTH") },
	{ "TTHS", N_("Short TTH searches") },
	{ "BotList", N_("Bot list") },
	{ "BotINFO", N_("Hub-list bot information") },
	{ "HubINFO", N_("Hub-list information") },
	{ "HubTopic", N_("Hub topic") },
	{ "HubURL", N_("Connected hub URL reporting") },
	{ "IN", N_("Incremental user information") },
	{ "MCTo", N_("Main-chat-style private messages") },
	{ "NickChange", N_("Runtime nickname changes") },
	{ "ClientNick", N_("Nickname-change confirmation") },
	{ "ClientID", N_("Client identifiers") },
	{ "FeaturedNetworks", N_("Multi-hub chat prefixes") },
	{ "ZLine", N_("Compressed command lines") },
	{ "GetZBlock", N_("Compressed block transfers") },
	{ "BZList", N_("Legacy bzip2 file lists") },
	{ "CHUNK", N_("Chunked legacy transfers") },
	{ "ChatOnly", N_("Chat-only client") },
	{ "QuickList", N_("Quick user-list handshake") },
	{ "ACTM", N_("Advanced connection requests") },
	{ "OpPlus", N_("Extended operator commands") },
	{ "Feed", N_("Operator activity feed") },
	{ "SaltPass", N_("Salted password authentication") },
	{ "NickRule", N_("Nickname rules") },
	{ "SearchRule", N_("Search rules") },
	{ "IPv4", N_("IPv4 support over an IPv6 hub connection") },
	{ "IP64", N_("IPv6 capability and dual-address reporting") },
	{ "NAT", N_("NAT traversal") },
	{ "DHT0", N_("Distributed hash table") }
};

}

ProtocolFeatures::List ProtocolFeatures::adcHub() {
	List ret {
		bare(AdcHub::BAS0_SUPPORT),
		bare(AdcHub::BASE_SUPPORT),
		bare(AdcHub::TIGR_SUPPORT)
	};
	if(SETTING(HUB_USER_COMMANDS)) {
		ret.push_back(bare(AdcHub::UCM0_SUPPORT));
	}
	if(SETTING(SEND_BLOOM)) {
		ret.push_back(bare(AdcHub::BLO0_SUPPORT));
	}
	ret.push_back(bare(AdcHub::ZLIF_SUPPORT));
	ret.push_back(bare(AdcHub::HBRI_SUPPORT));
	if(SETTING(ENABLE_RICH_TEXT)) {
		ret.push_back(bare(AdcHub::RTF0_SUPPORT));
	}
	ret.push_back(bare(AdcHub::BBS0_SUPPORT));
	return ret;
}

ProtocolFeatures::List ProtocolFeatures::adcInfo(bool secureHub, bool activeV4, bool activeV6, bool natTraversal) {
	List ret { AdcHub::SEGA_FEATURE };
	const auto crypto = CryptoManager::getInstance();
	if(crypto && crypto->TLSOk()) {
		ret.push_back(AdcHub::ADCS_FEATURE);
		if(SETTING(ENABLE_CCPM)) {
			ret.push_back(AdcHub::CCPM_FEATURE);
			if(SETTING(ENABLE_PRIVATE_SEND) && secureHub) {
				ret.push_back(pft::FEATURE);
			}
		}
	}
	if(SETTING(ENABLE_SUDP) && secureHub) {
		ret.push_back(AdcHub::SUDP_FEATURE);
	}
	if(SETTING(ENABLE_RICH_TEXT)) {
		ret.push_back(AdcHub::RTF0_FEATURE);
	}
	if(activeV4) {
		ret.push_back(AdcHub::TCP4_FEATURE);
		ret.push_back(AdcHub::UDP4_FEATURE);
	}
	if(activeV6) {
		ret.push_back(AdcHub::TCP6_FEATURE);
		ret.push_back(AdcHub::UDP6_FEATURE);
	}
	if(natTraversal) {
		ret.push_back(AdcHub::NAT0_FEATURE);
	}
	return ret;
}

ProtocolFeatures::List ProtocolFeatures::adcInfoTypical() {
	const auto crypto = CryptoManager::getInstance();
	const auto connectivity = ConnectivityManager::getInstance();
	int v4 = SettingsManager::INCOMING_PASSIVE, v6 = SettingsManager::INCOMING_DISABLED;
	if(connectivity) {
		v4 = CONNSETTING(INCOMING_CONNECTIONS);
		v6 = CONNSETTING(INCOMING_CONNECTIONS6);
	}
	const auto active = [](int mode) { return mode != SettingsManager::INCOMING_PASSIVE && mode != SettingsManager::INCOMING_DISABLED; };
	return adcInfo(crypto && crypto->TLSOk(), active(v4), active(v6),
		v4 == SettingsManager::INCOMING_PASSIVE || v6 == SettingsManager::INCOMING_PASSIVE);
}

ProtocolFeatures::List ProtocolFeatures::adcClient(bool privateTransferSecure) {
	List ret {
		UserConnection::FEATURE_ADC_BAS0,
		UserConnection::FEATURE_ADC_BASE,
		UserConnection::FEATURE_ADC_TIGR,
		UserConnection::FEATURE_ADC_BZIP,
		UserConnection::FEATURE_ADC_MCN1,
		UserConnection::FEATURE_ADC_CPMI
	};
	if(SETTING(ENABLE_PRIVATE_SEND) && privateTransferSecure) {
		ret.push_back(UserConnection::FEATURE_ADC_PFT1);
	}
	if(SETTING(COMPRESS_TRANSFERS)) {
		ret.push_back(UserConnection::FEATURE_ZLIB_GET);
		ret.push_back(UserConnection::FEATURE_ZSTD_GET);
	}
	if(SETTING(ENABLE_RICH_TEXT)) {
		ret.push_back(UserConnection::FEATURE_ADC_RTF0);
	}
	return ret;
}

ProtocolFeatures::List ProtocolFeatures::nmdcHub() {
	List ret {
		"UserCommand",
		"NoGetINFO",
		"NoHello",
		"UserIP2",
		"TTHSearch",
		"ZPipe0",
		"FailOver"
	};
	// Both need the keys that the crypto manager has.
	if(CryptoManager::getInstance()) {
		if(NmdcHub::useTls()) {
			ret.push_back("TLS");
		}
		if(NmdcHub::useChannels()) {
			ret.push_back("CCPM");
		}
	}
	return ret;
}

ProtocolFeatures::List ProtocolFeatures::nmdcClient(bool channel) {
	List ret {
		UserConnection::FEATURE_MINISLOTS,
		UserConnection::FEATURE_XML_BZLIST,
		UserConnection::FEATURE_ADCGET,
		UserConnection::FEATURE_TTHL,
		UserConnection::FEATURE_TTHF
	};
	if(SETTING(COMPRESS_TRANSFERS)) {
		ret.push_back(UserConnection::FEATURE_ZLIB_GET);
		ret.push_back(UserConnection::FEATURE_ZSTD_GET);
	}
	if(channel) {
		ret.push_back("CCPM");
	}
	return ret;
}

string ProtocolFeatures::nmdcLock() {
	const auto crypto = CryptoManager::getInstance();
	return crypto ? crypto->getLock() : string();
}

string ProtocolFeatures::nmdcPk() {
	const auto crypto = CryptoManager::getInstance();
	return crypto ? crypto->getPk() : string();
}

string ProtocolFeatures::describe(const string& feature) {
	for(const auto& m: meanings) {
		if(feature == m.feature) {
			return _(m.text);
		}
	}
	return string();
}

string ProtocolFeatures::join(const List& list, const char* separator) {
	string ret;
	for(const auto& item: list) {
		if(!ret.empty()) {
			ret += separator;
		}
		ret += item;
	}
	return ret;
}

} // namespace dcpp
