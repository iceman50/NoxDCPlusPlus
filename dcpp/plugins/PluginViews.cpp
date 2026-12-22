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
#include <dcpp/plugins/PluginViews.h>

#include <cstddef>

#include <dcpp/connection/UserConnection.h>
#include <dcpp/hub/AdcHub.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueItem.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/util/Util.h>

namespace dcpp {

namespace {
int32_t protocolOf(const Client& hub) noexcept {
	return dynamic_cast<const AdcHub*>(&hub) ? DCAPI2_PROTO_ADC : DCAPI2_PROTO_NMDC;
}
}

// ---- hubs ----------------------------------------------------------------------------------------

PluginHubView::PluginHubView(const Client& hub) :
	url(hub.getHubUrl()), ip(hub.getIp()), name(hub.getHubName()), nick(hub.getMyNick())
{
	info.size = sizeof(info);
	info.id = hub.pluginId;
	info.flags = (hub.isOp() ? DCAPI2_HUBF_OP : 0u) | (hub.isSecure() ? DCAPI2_HUBF_SECURE : 0u) |
		(hub.isConnected() ? DCAPI2_HUBF_CONNECTED : 0u);
	info.protocol = protocolOf(hub);
	info.port = static_cast<uint32_t>(std::max(0, Util::toInt(hub.getPort())));
	info.users = static_cast<uint32_t>(std::min<size_t>(hub.getUserCount(), UINT32_MAX));
	info.url = pluginStr(url);
	info.ip = pluginStr(ip);
	info.name = pluginStr(name);
	info.nick = pluginStr(nick);
}

const PluginField* PluginHubView::fields() noexcept {
	static const PluginField table[FieldCount] = {
		{ static_cast<uint32_t>(offsetof(dcapi2_hub_info, url)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_hub_info, ip)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_hub_info, name)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_hub_info, nick)) },
	};
	return table;
}

// ---- users ---------------------------------------------------------------------------------------

PluginUserView::PluginUserView(const OnlineUser& user, uint64_t id, uint64_t hubId) :
	nick(user.getIdentity().getNick()), cid(user.getUser()->getCID().toBase32()),
	hubUrl(user.getClient().getHubUrl()), ip(user.getIdentity().getIp())
{
	const auto& identity = user.getIdentity();
	info.size = sizeof(info);
	info.id = id;
	info.hub = hubId;
	info.flags = (identity.isOp() ? DCAPI2_USERF_OP : 0u) | (identity.isBot() ? DCAPI2_USERF_BOT : 0u) |
		(user.getUser() == ClientManager::getInstance()->getMe() ? DCAPI2_USERF_SELF : 0u);
	info.protocol = protocolOf(user.getClient());
	info.sid = info.protocol == DCAPI2_PROTO_ADC ? identity.getSID() : 0;
	info.nick = pluginStr(nick);
	info.cid = pluginStr(cid);
	info.hub_url = pluginStr(hubUrl);
	info.ip = pluginStr(ip);
}

const PluginField* PluginUserView::fields() noexcept {
	static const PluginField table[FieldCount] = {
		{ static_cast<uint32_t>(offsetof(dcapi2_user_info, nick)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_user_info, cid)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_user_info, hub_url)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_user_info, ip)) },
	};
	return table;
}

// ---- peer connections ----------------------------------------------------------------------------

PluginPeerView::PluginPeerView(const UserConnection& connection, uint64_t user) : ip(connection.getRemoteIp()) {
	info.size = sizeof(info);
	info.id = connection.pluginId;
	info.user = user;
	info.flags = connection.isSecure() ? DCAPI2_NETF_TLS : 0u;
	info.protocol = connection.isSet(UserConnection::FLAG_NMDC) ? DCAPI2_PROTO_NMDC : DCAPI2_PROTO_ADC;
	info.port = static_cast<uint32_t>(std::max(0, Util::toInt(connection.getPort())));
	info.ip = pluginStr(ip);
}

const PluginField* PluginPeerView::fields() noexcept {
	static const PluginField table[FieldCount] = {
		{ static_cast<uint32_t>(offsetof(dcapi2_peer_info, ip)) },
	};
	return table;
}

// ---- queue items ---------------------------------------------------------------------------------

PluginQueueView::PluginQueueView(QueueItem& item, const string& previousTarget) :
	target(item.getTarget()), source(previousTarget)
{
	const bool list = item.isSet(QueueItem::FLAG_USER_LIST);
	if(!list) {
		location = item.getTempTarget();
		tth = item.getTTH().toBase32();
	}
	info.size = sizeof(info);
	info.flags = list ? DCAPI2_QUEUEF_FILE_LIST : 0u;
	info.file_size = static_cast<uint64_t>(std::max<int64_t>(0, item.getSize()));
	info.downloaded = static_cast<uint64_t>(std::max<int64_t>(0, item.getDownloadedBytes()));
	const auto priority = item.getPriority();
	info.priority = priority == QueueItem::DEFAULT ? static_cast<int32_t>(QueueItem::NORMAL) : static_cast<int32_t>(priority);
	info.sources = static_cast<uint32_t>(std::min<size_t>(item.getSources().size(), UINT32_MAX));
	info.target = pluginStr(target);
	info.location = pluginStr(location);
	info.tth = pluginStr(tth);
	info.source = pluginStr(source);
}

const PluginField* PluginQueueView::fields() noexcept {
	static const PluginField table[FieldCount] = {
		{ static_cast<uint32_t>(offsetof(dcapi2_queue_info, target)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_queue_info, location)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_queue_info, tth)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_queue_info, source)) },
	};
	return table;
}

} // namespace dcpp
