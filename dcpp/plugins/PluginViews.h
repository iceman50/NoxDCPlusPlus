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

/** What plugins are told about hubs, users, peer connections and queue items: one struct of the API
filled from the program's own objects, with the strings it points to kept beside it. A view is built on the
caller's stack, then either packed into a block that observers share, or copied into a buffer of the plugin. */

#ifndef DCPLUSPLUS_DCPP_PLUGIN_VIEWS_H
#define DCPLUSPLUS_DCPP_PLUGIN_VIEWS_H

#include <string>

#include <dcpp/forward.h>
#include <dcpp/plugins/PluginEvents.h>

namespace dcpp {

using std::string;

class PluginHubView {
public:
	explicit PluginHubView(const Client& hub);
	PluginHubView(const PluginHubView&) = delete;
	PluginHubView& operator=(const PluginHubView&) = delete;

	static constexpr size_t FieldCount = 4;
	static const PluginField* fields() noexcept;
	dcapi2_hub_info info {};
private:
	string url, ip, name, nick;
};

class PluginUserView {
public:
	/** `id` is the ID the plugin API uses for this user; `hubId` that of its hub. */
	PluginUserView(const OnlineUser& user, uint64_t id, uint64_t hubId);
	PluginUserView(const PluginUserView&) = delete;
	PluginUserView& operator=(const PluginUserView&) = delete;

	static constexpr size_t FieldCount = 4;
	static const PluginField* fields() noexcept;
	dcapi2_user_info info {};
private:
	string nick, cid, hubUrl, ip;
};

class PluginPeerView {
public:
	/** `user` is the ID of the identified user (0 if unknown). */
	PluginPeerView(const UserConnection& connection, uint64_t user);
	PluginPeerView(const PluginPeerView&) = delete;
	PluginPeerView& operator=(const PluginPeerView&) = delete;

	static constexpr size_t FieldCount = 1;
	static const PluginField* fields() noexcept;
	dcapi2_peer_info info {};
private:
	string ip;
};

class PluginQueueView {
public:
	explicit PluginQueueView(QueueItem& item, const string& source = string());
	PluginQueueView(const PluginQueueView&) = delete;
	PluginQueueView& operator=(const PluginQueueView&) = delete;

	static constexpr size_t FieldCount = 4;
	static const PluginField* fields() noexcept;
	dcapi2_queue_info info {};
private:
	string target, location, tth, source;
};

/** A block holding a copy of a view's struct and strings, for events. Null if memory is short. */
template<class View> PluginBlob* pluginBlobOf(const View& view) noexcept {
	return PluginBlob::create(&view.info, sizeof(view.info), View::fields(), View::FieldCount);
}

/** Copy a view into a buffer of the plugin: DCAPI2_OK, DCAPI2_E_BUFFER (needed is set), or DCAPI2_E_ARG. */
template<class View> dcapi2_status pluginFillBuffer(const View& view, void* buffer, size_t capacity, size_t* needed) noexcept {
	const auto need = PluginBlob::bodySize(&view.info, sizeof(view.info), View::fields(), View::FieldCount);
	if(needed) *needed = need;
	if(capacity < need || !buffer) return DCAPI2_E_BUFFER;
	if(reinterpret_cast<uintptr_t>(buffer) % 8 != 0) return DCAPI2_E_ARG;
	PluginBlob::packBody(buffer, &view.info, sizeof(view.info), View::fields(), View::FieldCount);
	return DCAPI2_OK;
}

/** A dcapi2_str of a string (valid as long as the string). */
inline dcapi2_str pluginStr(const string& s) noexcept { return { s.data(), s.size() }; }

} // namespace dcpp

#endif
