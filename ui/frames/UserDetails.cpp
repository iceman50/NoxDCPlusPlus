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

#include "UserDetails.h"

#include "Core.h"
#include "Convert.h"

#include <algorithm>
#include <functional>
#include <vector>

#include <QCoreApplication>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/protocol/ProtocolFeatures.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

namespace userdetails {

namespace {

QString tr(const char* text) {
	return QCoreApplication::translate("UserDetails", text);
}

struct FieldName {
	const char* field;
	/** A label is translated when it is used, so it is kept as it is in the source until then. */
	const char* label;
	QString (*convert)(const std::string& value);
};

QString plain(const std::string& value) {
	return qs(value);
}

QString formatBytes(const std::string& value) {
	return qs(dcpp::Util::formatBytes(value));
}

QString formatSpeed(const std::string& value) {
	return qs(dcpp::Util::formatBytes(value) + "/s");
}

QString formatYes(const std::string&) {
	return tr("Yes");
}

QString formatAway(const std::string& value) {
	return value == "2" ? tr("Extended away") : tr("Yes");
}

QString formatClientType(const std::string& value) {
	const auto type = dcpp::Util::toInt(value);

	QString ret;
	const auto add = [&](dcpp::Identity::ClientType flag, const QString& name) {
		if(type & flag) {
			ret += (ret.isEmpty() ? QString() : QStringLiteral(", ")) + name;
		}
	};
	add(dcpp::Identity::CT_BOT, tr("Bot"));
	add(dcpp::Identity::CT_REGGED, tr("Registered"));
	add(dcpp::Identity::CT_OP, tr("Operator"));
	add(dcpp::Identity::CT_SU, tr("Super user"));
	add(dcpp::Identity::CT_OWNER, tr("Hub owner"));
	add(dcpp::Identity::CT_HUB, tr("Hub itself"));
	add(dcpp::Identity::CT_HIDDEN, tr("Hidden"));

	return ret.isEmpty() ? qs(value) : ret;
}

// What a hub says about a user, in the order it is shown; the first few come before what is worked out from them (see
// addHub). The features (SU) are shown one to a line, with what they mean.
const FieldName basicFields[] = {
	{ "NI", QT_TRANSLATE_NOOP("UserDetails", "Nick"), &plain },
	{ "AW", QT_TRANSLATE_NOOP("UserDetails", "Away"), &formatAway },
	{ "DE", QT_TRANSLATE_NOOP("UserDetails", "Description"), &plain },
	{ "EM", QT_TRANSLATE_NOOP("UserDetails", "E-Mail"), &plain }
};

const FieldName otherFields[] = {
	{ "SS", QT_TRANSLATE_NOOP("UserDetails", "Shared bytes"), &formatBytes },
	{ "SF", QT_TRANSLATE_NOOP("UserDetails", "Shared files"), &plain },
	{ "US", QT_TRANSLATE_NOOP("UserDetails", "Upload speed"), &formatSpeed },
	{ "DS", QT_TRANSLATE_NOOP("UserDetails", "Download speed"), &formatSpeed },
	{ "SL", QT_TRANSLATE_NOOP("UserDetails", "Total slots"), &plain },
	{ "FS", QT_TRANSLATE_NOOP("UserDetails", "Free slots"), &plain },
	{ "AS", QT_TRANSLATE_NOOP("UserDetails", "Speed limit for extra slots"), &formatSpeed },
	{ "AM", QT_TRANSLATE_NOOP("UserDetails", "Minimum slots"), &plain },
	{ "HN", QT_TRANSLATE_NOOP("UserDetails", "Hubs (normal)"), &plain },
	{ "HR", QT_TRANSLATE_NOOP("UserDetails", "Hubs (registered)"), &plain },
	{ "HO", QT_TRANSLATE_NOOP("UserDetails", "Hubs (op)"), &plain },
	{ "I4", QT_TRANSLATE_NOOP("UserDetails", "IP (v4)"), &plain },
	{ "I6", QT_TRANSLATE_NOOP("UserDetails", "IP (v6)"), &plain },
	{ "U4", QT_TRANSLATE_NOOP("UserDetails", "Search port (v4)"), &plain },
	{ "U6", QT_TRANSLATE_NOOP("UserDetails", "Search port (v6)"), &plain },
	{ "VE", QT_TRANSLATE_NOOP("UserDetails", "Application version"), &plain },
	{ "AP", QT_TRANSLATE_NOOP("UserDetails", "Application"), &plain },
	{ "KP", QT_TRANSLATE_NOOP("UserDetails", "TLS Keyprint"), &plain },
	{ "CO", QT_TRANSLATE_NOOP("UserDetails", "Connection"), &plain },
	{ "CT", QT_TRANSLATE_NOOP("UserDetails", "Client type"), &formatClientType },
	{ "OP", QT_TRANSLATE_NOOP("UserDetails", "Operator"), &formatYes },
	{ "RG", QT_TRANSLATE_NOOP("UserDetails", "Registered"), &formatYes },
	{ "BO", QT_TRANSLATE_NOOP("UserDetails", "Bot"), &formatYes },
	{ "HU", QT_TRANSLATE_NOOP("UserDetails", "Hub itself"), &formatYes },
	{ "HI", QT_TRANSLATE_NOOP("UserDetails", "Hidden"), &formatYes },
	{ "TA", QT_TRANSLATE_NOOP("UserDetails", "Tag"), &plain },
	{ "LC", QT_TRANSLATE_NOOP("UserDetails", "Locale"), &plain },
	{ "RF", QT_TRANSLATE_NOOP("UserDetails", "Referrer"), &plain }
};

// Fields that are not shown by name: the CID is in the section about the user, and the features follow.
bool isShownElsewhere(const std::string& field) {
	return field == "ID" || field == "SU";
}

void section(Lines& lines, const QString& title) {
	Line line;
	line.kind = Line::Section;
	line.label = title;
	lines.push_back(line);
}

void subheading(Lines& lines, const QString& title) {
	Line line;
	line.kind = Line::Subheading;
	line.label = title;
	lines.push_back(line);
}

void field(Lines& lines, const QString& label, const QString& value) {
	Line line;
	line.kind = Line::Field;
	line.label = label;
	line.value = value;
	lines.push_back(line);
}

void feature(Lines& lines, const std::string& name) {
	Line line;
	line.kind = Line::Feature;
	line.label = qs(dcpp::PeerProtocols::tidy(name, dcpp::PeerProtocols::maxSupport));
	line.value = qs(dcpp::ProtocolFeatures::describe(name));
	lines.push_back(line);
}

QString yesNo(bool value) {
	return value ? tr("Yes") : tr("No");
}

/** The comma list of an ADC INF's SU, in the order it came. */
std::vector<std::string> splitFeatures(const std::string& su) {
	std::vector<std::string> ret;
	size_t start = 0;
	while(start <= su.size()) {
		auto end = su.find(',', start);
		if(end == std::string::npos) {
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
QString reachability(const dcpp::Identity& identity) {
	const bool v4 = identity.isTcp4Active(), v6 = identity.isTcp6Active();
	if(v4 && v6) {
		return tr("Active (IPv4 and IPv6)");
	}
	if(v4) {
		return tr("Active (IPv4)");
	}
	if(v6) {
		return tr("Active (IPv6)");
	}
	return tr("Passive");
}

void addHub(Lines& lines, const QString& title, const dcpp::Identity& identity) {
	section(lines, title);

	const auto info = identity.getInfo();
	const auto add = [&](const FieldName& f) {
		const auto i = info.find(f.field);
		if(i != info.end() && !i->second.empty()) {
			field(lines, tr(f.label), f.convert(i->second));
		}
	};
	for(const auto& f: basicFields) {
		add(f);
	}

	// What follows from those fields, in plain words.
	const auto& user = identity.getUser();
	if(!identity.isHub()) {
		field(lines, tr("Connection mode"), reachability(identity));
		field(lines, tr("Encrypted connections"), yesNo(user->isSet(dcpp::User::TLS)));
		field(lines, tr("NAT traversal"), yesNo(user->isNMDC() ? user->isSet(dcpp::User::NAT) : identity.supports("NAT0")));
	}
	const auto country = identity.getCountry();
	if(!country.empty()) {
		field(lines, tr("Country"), qs(country));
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
		field(lines, qs(i.first), qs(i.second));
	}

	const auto features = splitFeatures(identity.get("SU"));
	if(!features.empty()) {
		subheading(lines, tr("Features announced to this hub (%1)").arg(features.size()));
		for(const auto& name: features) {
			feature(lines, name);
		}
	}
}

/** What the user's client said when it connected to us or we to it. */
void addPeer(Lines& lines, const dcpp::UserPtr& user) {
	section(lines, tr("Client connections"));

	dcpp::PeerProtocol peer;
	if(!dcpp::ConnectionManager::getInstance()->getPeerProtocol(user, peer)) {
		field(lines, tr("Protocol"), user->isNMDC() ? tr("NMDC") : tr("ADC"));
		field(lines, tr("Seen"), tr("Not yet. This is learned when the user's client connects to you or you to it."));
		return;
	}

	field(lines, tr("Protocol"), peer.adc ? tr("ADC") : tr("NMDC"));
	if(!peer.adc) {
		field(lines, tr("Lock"), qs(peer.lock));
		field(lines, tr("Pk"), qs(peer.pk));
		if(!peer.referrer.empty()) {
			field(lines, tr("Sent by hub"), qs(peer.referrer));
		}
	}
	if(peer.seen) {
		field(lines, tr("Last connection"), qs(dcpp::Util::formatTime("%Y-%m-%d %H:%M:%S", peer.seen)));
	}

	if(peer.supports.empty()) {
		field(lines, tr("Supports"), tr("Nothing was announced"));
		return;
	}
	subheading(lines, tr("Supports (%1)").arg(peer.supports.size()));
	for(const auto& name: peer.supports) {
		feature(lines, name);
	}
}

void addQueues(Lines& lines, const dcpp::UserPtr& user) {
	const auto queued = dcpp::QueueManager::getInstance()->getQueued(user);
	if(queued.first) {
		section(lines, tr("Pending downloads"));
		field(lines, tr("Queued files"), QString::number(queued.first));
		field(lines, tr("Queued bytes"), qs(dcpp::Util::formatBytes(queued.second)));
	}

	const auto files = dcpp::UploadManager::getInstance()->getWaitingUserFiles(user);
	if(!files.empty()) {
		section(lines, tr("Pending uploads"));
		if(const auto position = dcpp::UploadManager::getInstance()->getQueuePosition(user)) {
			field(lines, tr("Queue position"), QString::number(position));
		}
		for(const auto& file: files) {
			field(lines, tr("Filename"), qs(file));
		}
	}
}

} // namespace

Lines collect(const QString& cid) {
	Lines lines;
	auto* clients = dcpp::ClientManager::getInstance();
	const auto user = clients->findUser(dcpp::CID(ss(cid)));
	if(!user) {
		return lines;
	}

	// Every hub has its own nick, share, slots and address for a user, so they are kept apart.
	std::vector<std::pair<std::string, dcpp::Identity>> hubs;
	{
		auto lock = clients->lock();
		auto range = clients->getOnlineUsers().equal_range(user->getCID());
		for(auto i = range.first; i != range.second; ++i) {
			const auto& client = i->second->getClient();
			const auto name = client.getHubName();
			hubs.emplace_back(name.empty() ? client.getHubUrl() : name, i->second->getIdentity());
		}
	}

	const auto queued = dcpp::QueueManager::getInstance()->getQueued(user);
	const bool waiting = !dcpp::UploadManager::getInstance()->getWaitingUserFiles(user).empty();
	if(hubs.empty() && !queued.first && !waiting) {
		return lines;
	}

	std::stable_sort(hubs.begin(), hubs.end(), [](const std::pair<std::string, dcpp::Identity>& a, const std::pair<std::string, dcpp::Identity>& b) {
		return dcpp::Util::stricmp(a.first, b.first) < 0;
	});

	section(lines, tr("User"));
	field(lines, tr("Nick"), qs(dcpp::Text::toDisplayName(dcpp::Util::toString(clients->getNicks(user->getCID())))));
	field(lines, tr("CID"), qs(user->getCID().toBase32()));
	field(lines, tr("Protocol"), user->isNMDC() ? tr("NMDC") : tr("ADC"));
	if(hubs.empty()) {
		field(lines, tr("Status"), tr("Offline"));
	} else {
		field(lines, tr("Status"), hubs.size() == 1 ? tr("Online in %1 hub").arg(hubs.size()) : tr("Online in %1 hubs").arg(hubs.size()));
		const auto application = hubs.front().second.getApplication();
		if(!application.empty()) {
			field(lines, tr("Client"), qs(application));
		}
	}
	if(const auto favorite = dcpp::FavoriteManager::getInstance()->getFavoriteUser(user)) {
		field(lines, tr("Favorite"), tr("Yes"));
		field(lines, tr("Automatically grant a slot"), yesNo(favorite->isSet(dcpp::FavoriteUser::FLAG_GRANTSLOT)));
		if(!favorite->getDescription().empty()) {
			field(lines, tr("Favorite description"), qs(favorite->getDescription()));
		}
		if(hubs.empty() && favorite->getLastSeen() > 0) {
			field(lines, tr("Last seen"), qs(dcpp::Util::formatTime("%Y-%m-%d %H:%M", favorite->getLastSeen())));
		}
	}

	for(const auto& hub: hubs) {
		addHub(lines, tr("Hub: %1").arg(qs(hub.first)), hub.second);
	}

	addPeer(lines, user);
	addQueues(lines, user);
	return lines;
}

QString toText(const Lines& lines, const QList<int>& positions) {
	QString ret;
	for(const auto position: positions) {
		if(position < 0 || position >= lines.size()) {
			continue;
		}
		const auto& line = lines[position];
		if(!ret.isEmpty()) {
			ret += QLatin1Char('\n');
		}
		switch(line.kind) {
		case Line::Section:
			ret += QStringLiteral("--- ") + line.label + QStringLiteral(" ---");
			break;
		case Line::Subheading:
			ret += line.label;
			break;
		case Line::Field:
			ret += line.label + QStringLiteral(": ") + line.value;
			break;
		case Line::Feature:
			ret += line.value.isEmpty() ? line.label : line.label + QStringLiteral(": ") + line.value;
			break;
		}
	}
	return ret;
}

} // namespace userdetails

} // namespace nox
