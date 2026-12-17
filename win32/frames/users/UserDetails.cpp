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

#include "stdafx.h"
#include <win32/frames/users/UserDetails.h>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/core/header/format.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/protocol/ProtocolFeatures.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/util/Util.h>

#include <win32/util/UserPresentation.h>

#include <algorithm>

namespace UserDetails {

using namespace dcpp;
using dwt::tstring;

namespace {

struct FieldName {
	const char* field;
	/** A label is translated when it's used, so it's kept as it is in the source until then. */
	const char* label;
	tstring (*convert)(const string& value);
};

tstring plain(const string& value) {
	return Text::toT(value);
}

tstring formatBytes(const string& value) {
	return Text::toT(Util::formatBytes(value));
}

tstring formatSpeed(const string& value) {
	return Text::toT(str(F_("%1%/s") % Util::formatBytes(value)));
}

tstring formatYes(const string&) {
	return T_("Yes");
}

tstring formatAway(const string& value) {
	return value == "2" ? T_("Extended away") : T_("Yes");
}

tstring formatClientType(const string& value) {
	const auto type = Util::toInt(value);

	tstring ret;
	auto add = [&](Identity::ClientType flag, const tstring& name) {
		if(type & flag) {
			ret += (ret.empty() ? Util::emptyStringT : _T(", ")) + name;
		}
	};
	add(Identity::CT_BOT, T_("Bot"));
	add(Identity::CT_REGGED, T_("Registered"));
	add(Identity::CT_OP, T_("Operator"));
	add(Identity::CT_SU, T_("Super user"));
	add(Identity::CT_OWNER, T_("Hub owner"));
	add(Identity::CT_HUB, T_("Hub itself"));
	add(Identity::CT_HIDDEN, T_("Hidden"));

	return ret.empty() ? Text::toT(value) : ret;
}

// What a hub says about a user, in the order it is shown; the first few come before what is worked out
// from them (see addHub). The features (SU) are shown one to a line, with what they mean.
const FieldName basicFields[] = {
	{ "NI", N_("Nick"), &plain },
	{ "AW", N_("Away"), &formatAway },
	{ "DE", N_("Description"), &plain },
	{ "EM", N_("E-Mail"), &plain }
};

const FieldName otherFields[] = {
	{ "SS", N_("Shared bytes"), &formatBytes },
	{ "SF", N_("Shared files"), &plain },
	{ "US", N_("Upload speed"), &formatSpeed },
	{ "DS", N_("Download speed"), &formatSpeed },
	{ "SL", N_("Total slots"), &plain },
	{ "FS", N_("Free slots"), &plain },
	{ "AS", N_("Speed limit for extra slots"), &formatSpeed },
	{ "AM", N_("Minimum slots"), &plain },
	{ "HN", N_("Hubs (normal)"), &plain },
	{ "HR", N_("Hubs (registered)"), &plain },
	{ "HO", N_("Hubs (op)"), &plain },
	{ "I4", N_("IP (v4)"), &plain },
	{ "I6", N_("IP (v6)"), &plain },
	{ "U4", N_("Search port (v4)"), &plain },
	{ "U6", N_("Search port (v6)"), &plain },
	{ "VE", N_("Application version"), &plain },
	{ "AP", N_("Application"), &plain },
	{ "KP", N_("TLS Keyprint"), &plain },
	{ "CO", N_("Connection"), &plain },
	{ "CT", N_("Client type"), &formatClientType },
	{ "OP", N_("Operator"), &formatYes },
	{ "RG", N_("Registered"), &formatYes },
	{ "BO", N_("Bot"), &formatYes },
	{ "HU", N_("Hub itself"), &formatYes },
	{ "HI", N_("Hidden"), &formatYes },
	{ "TA", N_("Tag"), &plain },
	{ "LC", N_("Locale"), &plain },
	{ "RF", N_("Referrer"), &plain }
};

// Fields that are not shown by name: the CID is in the section about the user, and the features follow.
bool isShownElsewhere(const string& field) {
	return field == "ID" || field == "SU";
}

void section(Lines& lines, const tstring& title) {
	lines.push_back({ Line::SECTION, title, tstring() });
}

void subheading(Lines& lines, const tstring& title) {
	lines.push_back({ Line::SUBHEADING, title, tstring() });
}

void field(Lines& lines, const tstring& label, const tstring& value) {
	lines.push_back({ Line::FIELD, label, value });
}

void feature(Lines& lines, const string& name) {
	lines.push_back({ Line::FEATURE, Text::toT(PeerProtocols::tidy(name, PeerProtocols::maxSupport)),
		Text::toT(ProtocolFeatures::describe(name)) });
}

tstring yesNo(bool value) {
	return value ? T_("Yes") : T_("No");
}

/** The comma list of an ADC INF's SU, in the order it came. */
vector<string> splitFeatures(const string& su) {
	vector<string> ret;
	size_t start = 0;
	while(start <= su.size()) {
		auto end = su.find(',', start);
		if(end == string::npos) {
			end = su.size();
		}
		if(end > start) {
			ret.push_back(su.substr(start, end - start));
		}
		start = end + 1;
	}
	return ret;
}

/** How the user can be reached for a connection, as the hub says it. */
tstring reachability(const Identity& identity) {
	const bool v4 = identity.isTcp4Active(), v6 = identity.isTcp6Active();
	if(v4 && v6) {
		return T_("Active (IPv4 and IPv6)");
	}
	if(v4) {
		return T_("Active (IPv4)");
	}
	if(v6) {
		return T_("Active (IPv6)");
	}
	return T_("Passive");
}

void addHub(Lines& lines, const tstring& title, const Identity& identity) {
	section(lines, title);

	const auto info = identity.getInfo();
	auto add = [&](const FieldName& f) {
		const auto i = info.find(f.field);
		if(i != info.end() && !i->second.empty()) {
			field(lines, Text::toT(gettext(f.label)), f.convert(i->second));
		}
	};
	for(const auto& f: basicFields) {
		add(f);
	}

	// What follows from those fields, in plain words.
	const auto& user = identity.getUser();
	if(!identity.isHub()) {
		field(lines, T_("Connection mode"), reachability(identity));
		field(lines, T_("Encrypted connections"), yesNo(user->isSet(User::TLS)));
		field(lines, T_("NAT traversal"), yesNo(user->isNMDC() ? user->isSet(User::NAT) : identity.supports("NAT0")));
	}
	const auto country = identity.getCountry();
	if(!country.empty()) {
		field(lines, T_("Country"), Text::toT(country));
	}

	for(const auto& f: otherFields) {
		add(f);
	}

	// Fields of other clients that there is no name for.
	for(const auto& i: info) {
		const auto known = [&](const FieldName* begin, const FieldName* end) {
			return std::any_of(begin, end, [&](const FieldName& f) { return i.first == f.field; });
		};
		if(isShownElsewhere(i.first) || i.second.empty() ||
			known(std::begin(basicFields), std::end(basicFields)) || known(std::begin(otherFields), std::end(otherFields)))
		{
			continue;
		}
		field(lines, Text::toT(i.first), Text::toT(i.second));
	}

	const auto features = splitFeatures(identity.get("SU"));
	if(!features.empty()) {
		subheading(lines, str(TF_("Features announced to this hub (%1%)") % features.size()));
		for(const auto& name: features) {
			feature(lines, name);
		}
	}
}

/** What the user's client said when it connected to us or we to it. */
void addPeer(Lines& lines, const UserPtr& user) {
	section(lines, T_("Client connections"));

	PeerProtocol peer;
	if(!ConnectionManager::getInstance()->getPeerProtocol(user, peer)) {
		field(lines, T_("Protocol"), user->isNMDC() ? T_("NMDC") : T_("ADC"));
		field(lines, T_("Seen"), T_("Not yet. This is learned when the user's client connects to you or you to it."));
		return;
	}

	field(lines, T_("Protocol"), peer.adc ? T_("ADC") : T_("NMDC"));
	if(!peer.adc) {
		field(lines, T_("Lock"), Text::toT(peer.lock));
		field(lines, T_("Pk"), Text::toT(peer.pk));
		if(!peer.referrer.empty()) {
			field(lines, T_("Sent by hub"), Text::toT(peer.referrer));
		}
	}
	if(peer.seen) {
		field(lines, T_("Last connection"), Text::toT(Util::formatTime("%Y-%m-%d %H:%M:%S", peer.seen)));
	}

	if(peer.supports.empty()) {
		field(lines, T_("Supports"), T_("Nothing was announced"));
		return;
	}
	subheading(lines, str(TF_("Supports (%1%)") % peer.supports.size()));
	for(const auto& name: peer.supports) {
		feature(lines, name);
	}
}

void addQueues(Lines& lines, const UserPtr& user) {
	const auto queued = QueueManager::getInstance()->getQueued(user);
	if(queued.first) {
		section(lines, T_("Pending downloads"));
		field(lines, T_("Queued files"), Text::toT(std::to_string(queued.first)));
		field(lines, T_("Queued bytes"), Text::toT(Util::formatBytes(queued.second)));
	}

	const auto files = UploadManager::getInstance()->getWaitingUserFiles(user);
	if(!files.empty()) {
		section(lines, T_("Pending uploads"));
		if(const auto position = UploadManager::getInstance()->getQueuePosition(user)) {
			field(lines, T_("Queue position"), Text::toT(std::to_string(position)));
		}
		for(const auto& file: files) {
			field(lines, T_("Filename"), Text::toT(file));
		}
	}
}

}

Lines collect(const UserPtr& user) {
	Lines lines;
	if(!user) {
		return lines;
	}

	// Every hub has its own nick, share, slots and address for a user, so they're kept apart.
	vector<pair<string, Identity>> hubs;
	{
		auto lock = ClientManager::getInstance()->lock();
		auto range = ClientManager::getInstance()->getOnlineUsers().equal_range(user->getCID());
		for(auto i = range.first; i != range.second; ++i) {
			const auto& client = i->second->getClient();
			const auto name = client.getHubName();
			hubs.emplace_back(name.empty() ? client.getHubUrl() : name, i->second->getIdentity());
		}
	}

	const auto queued = QueueManager::getInstance()->getQueued(user);
	const bool waiting = !UploadManager::getInstance()->getWaitingUserFiles(user).empty();
	if(hubs.empty() && !queued.first && !waiting) {
		return lines;
	}

	std::stable_sort(hubs.begin(), hubs.end(), [](const pair<string, Identity>& a, const pair<string, Identity>& b) {
		return Util::stricmp(a.first, b.first) < 0;
	});

	section(lines, T_("User"));
	field(lines, T_("Nick"), UserPresentation::getNicks(user->getCID()));
	field(lines, T_("CID"), Text::toT(user->getCID().toBase32()));
	field(lines, T_("Protocol"), user->isNMDC() ? T_("NMDC") : T_("ADC"));
	if(hubs.empty()) {
		field(lines, T_("Status"), T_("Offline"));
	} else {
		field(lines, T_("Status"), str(TFN_("Online in %1% hub", "Online in %1% hubs", hubs.size()) % hubs.size()));
		const auto application = hubs.front().second.getApplication();
		if(!application.empty()) {
			field(lines, T_("Client"), Text::toT(application));
		}
	}
	if(const auto favorite = FavoriteManager::getInstance()->getFavoriteUser(user)) {
		field(lines, T_("Favorite"), T_("Yes"));
		field(lines, T_("Automatically grant a slot"), yesNo(favorite->isSet(FavoriteUser::FLAG_GRANTSLOT)));
		if(!favorite->getDescription().empty()) {
			field(lines, T_("Favorite description"), Text::toT(favorite->getDescription()));
		}
		if(hubs.empty() && favorite->getLastSeen() > 0) {
			field(lines, T_("Last seen"), Text::toT(Util::formatTime("%Y-%m-%d %H:%M", favorite->getLastSeen())));
		}
	}

	for(const auto& hub: hubs) {
		addHub(lines, str(TF_("Hub: %1%") % Text::toT(hub.first)), hub.second);
	}

	addPeer(lines, user);
	addQueues(lines, user);
	return lines;
}

tstring toText(const Lines& lines, const std::vector<size_t>& positions) {
	tstring ret;
	for(const auto position: positions) {
		if(position >= lines.size()) {
			continue;
		}
		const auto& line = lines[position];
		if(!ret.empty()) {
			ret += _T("\r\n");
		}
		switch(line.kind) {
		case Line::SECTION:
			ret += _T("--- ") + line.label + _T(" ---");
			break;
		case Line::SUBHEADING:
			ret += line.label;
			break;
		case Line::FIELD:
			ret += line.label + _T(": ") + line.value;
			break;
		case Line::FEATURE:
			ret += line.value.empty() ? line.label : line.label + _T(": ") + line.value;
			break;
		}
	}
	return ret;
}

}
