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
#include <dcpp/web/modules/PrivateChatService.h>

#include <dcpp/hub/ClientManager.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/web/WebServerManager.h>

#include <stdexcept>

namespace dcpp {
namespace web {

PrivateChatEntry::PrivateChatEntry(const UserPtr& user, const std::string& hubUrl) :
	user(user), id(user->getCID().toBase32()), hubUrl(hubUrl) { }

std::string PrivateChatEntry::getHubUrl() const {
	std::lock_guard<std::mutex> l(mutex);
	return hubUrl;
}

void PrivateChatEntry::setHubUrl(const std::string& url) {
	std::lock_guard<std::mutex> l(mutex);
	hubUrl = url;
}

PrivateChatService::PrivateChatService(WebServerManager* server) : server(server) { }

PrivateChatService::~PrivateChatService() {
	stop();
}

void PrivateChatService::start() {
	if(!running.exchange(true)) {
		server->getHubService().addListener(this);

		// The private chat windows that are open already have their chats from the start.
		server->runOnCore([this] {
			const auto windows = server->getWindowHandlers();
			if(running && windows.privateChats) {
				for(const auto& user: windows.privateChats()) {
					windowOpened(user);
				}
			}
		});
	}
}

void PrivateChatService::stop() {
	if(running.exchange(false)) {
		server->getHubService().removeListener(this);

		std::lock_guard<std::mutex> l(mutex);
		chats.clear();
	}
}

std::vector<PrivateChatEntry::Ptr> PrivateChatService::getChats() const {
	std::vector<PrivateChatEntry::Ptr> ret;
	std::lock_guard<std::mutex> l(mutex);
	for(const auto& c: chats) {
		ret.push_back(c.second);
	}
	return ret;
}

PrivateChatEntry::Ptr PrivateChatService::find(const std::string& cid) const {
	std::lock_guard<std::mutex> l(mutex);
	auto i = chats.find(cid);
	return i == chats.end() ? nullptr : i->second;
}

PrivateChatEntry::Ptr PrivateChatService::open(const UserPtr& user, const std::string& hubUrl, bool* created) {
	PrivateChatEntry::Ptr chat;
	{
		std::lock_guard<std::mutex> l(mutex);
		auto cid = user->getCID().toBase32();
		auto i = chats.find(cid);
		if(i != chats.end()) {
			if(created) *created = false;
			return i->second;
		}

		if(chats.size() >= maxChats) {
			return nullptr;
		}

		chat = std::make_shared<PrivateChatEntry>(user, hubUrl);
		chat->getChat().setLimit([server = server] {
			return static_cast<size_t>(server->getSettings().get(WebServerSettings::PRIVATE_CHAT_KEPT).num());
		});
		chats.emplace(cid, chat);
	}

	if(created) *created = true;

	{
		HistoryStore::Recent recent;
		const auto cid = user->getCID().toBase32();
		const auto nicks = ClientManager::getInstance()->getNicks(user->getCID());
		recent.name = nicks.empty() ? cid : nicks.front();
		recent.hubUrl = hubUrl;
		recent.cid = cid;
		recent.lastOpened = GET_TIME();
		server->getHistory().addRecent(HistoryStore::RECENT_PRIVATE_CHAT, recent);
	}

	fire(PrivateChatServiceListener::ChatCreated(), chat);
	return chat;
}

bool PrivateChatService::close(const std::string& cid) {
	PrivateChatEntry::Ptr chat;
	{
		std::lock_guard<std::mutex> l(mutex);
		auto i = chats.find(cid);
		if(i == chats.end()) {
			return false;
		}

		chat = i->second;
		chats.erase(i);
	}

	fire(PrivateChatServiceListener::ChatRemoved(), chat);
	return true;
}

bool PrivateChatService::setHubUrl(const std::string& cid, const std::string& hubUrl) {
	auto chat = find(cid);
	if(!chat) {
		return false;
	}

	chat->setHubUrl(hubUrl);
	fire(PrivateChatServiceListener::ChatUpdated(), chat, std::set<std::string>{ "user" });
	return true;
}

void PrivateChatService::windowOpened(const HintedUser& user) {
	if(!running || !user.user) {
		return;
	}

	bool created = false;
	auto chat = open(user.user, user.hint, &created);
	if(chat && !created && !user.hint.empty() && !hubHintsEqual(chat->getHubUrl(), user.hint)) {
		setHubUrl(chat->getId(), user.hint);
	}
}

void PrivateChatService::sendMessage(const std::string& cid, const std::string& text, bool thirdPerson) {
	auto chat = find(cid);
	if(!chat) {
		throw std::runtime_error("The chat was not found");
	}

	sendMessage(HintedUser(chat->getUser(), chat->getHubUrl()), text, thirdPerson);
}

void PrivateChatService::sendMessage(const HintedUser& user, const std::string& text, bool thirdPerson) {
	// The window sends it as if it was typed there: over its direct connection when it has one, and the
	// message comes back to the chat as the window's own messages do.
	const auto windows = server->getWindowHandlers();
	if(windows.sendPrivateMessage && windows.sendPrivateMessage(user, text, thirdPerson)) {
		return;
	}

	server->getHubService().sendPrivateMessage(user.user->getCID().toBase32(), user.hint, text, thirdPerson);
}

ChatEntryPtr PrivateChatService::addStatus(const PrivateChatEntry::Ptr& chat, const std::string& text,
	LogMessage::Severity severity, const std::string& type, const std::string& label, const std::string& owner)
{
	auto e = chat->getChat().addStatus(text, severity, type, label, time(nullptr), owner.empty());
	fire(PrivateChatServiceListener::StatusMessageAdded(), chat, e, owner);
	return e;
}

void PrivateChatService::on(HubServiceListener::PrivateMessage, const HubEntry::Ptr& hub, const ChatMessage& message) noexcept {
	handleMessage(hub, message);
}

void PrivateChatService::directMessage(const ChatMessage& message, const HintedUser& user) {
	if(!running || !user.user) {
		return;
	}

	// The users of a chat are described as a hub lists them: the hub of the connection, or another one the
	// user is on. With the user on none of the API's hubs, the message can't be shown.
	auto& hubs = server->getHubService();
	auto hub = user.hint.empty() ? nullptr : hubs.findByUrl(user.hint);
	if(!hub) {
		if(auto cm = ClientManager::getInstance()) {
			for(const auto& url: cm->getHubUrls(user.user->getCID())) {
				if((hub = hubs.findByUrl(url))) {
					break;
				}
			}
		}
	}
	if(hub) {
		handleMessage(hub, message);
	}
}

void PrivateChatService::handleMessage(const HubEntry::Ptr& hub, const ChatMessage& message) {
	// The other party: who wrote it, or for what we wrote, who it went to.
	const bool fromSelf = message.from == ClientManager::getInstance()->getMe();
	const auto& other = fromSelf ? message.to : message.replyTo;
	if(!other || !message.from) {
		return;
	}

	bool fromUser = true;
	if(auto u = hub->findUserByCid(message.from->getCID().toBase32())) {
		auto d = u->getData();
		fromUser = !d->bot && !d->hub;
	}

	const auto from = HubService::serializeUserForChat(hub, message.from, message.nick);
	const auto to = HubService::serializeUserForChat(hub, message.to, std::string());
	const auto replyTo = HubService::serializeUserForChat(hub, message.replyTo, std::string());
	const auto myNick = hub->getSnapshot().myNick;

	auto e = ChatCache::makeChat(HubService::messageBody(message), from, to, replyTo, message.thirdPerson,
		fromUser, message.timestamp, fromSelf ? std::string() : myNick, fromSelf);

	// The chat is opened (and the message shown) when the clients that take part in the hook have let it through.
	server->getHubService().deliverIncoming(hub, e, "private_chat_incoming_message_hook", [this, hub, other, fromSelf, e] {
		auto chat = open(other, hub->getUrl());
		if(!chat) {
			return;
		}

		// A message that comes through another hub moves the conversation there.
		if(!fromSelf && Util::stricmp(chat->getHubUrl(), hub->getUrl()) != 0) {
			chat->setHubUrl(hub->getUrl());
			fire(PrivateChatServiceListener::ChatUpdated(), chat, std::set<std::string>{ "user" });
		}

		chat->getChat().add(e);
		fire(PrivateChatServiceListener::ChatMessageAdded(), chat, e);
	});
}

void PrivateChatService::userChanged(const std::string& cid) {
	if(auto chat = find(cid)) {
		fire(PrivateChatServiceListener::ChatUpdated(), chat, std::set<std::string>{ "user" });
	}
}

void PrivateChatService::on(HubServiceListener::UserAdded, const HubEntry::Ptr&, const HubUserPtr& user) noexcept {
	userChanged(user->getData()->cid);
}

void PrivateChatService::on(HubServiceListener::UserRemoved, const HubEntry::Ptr&, const HubUserPtr& user) noexcept {
	userChanged(user->getData()->cid);
}

}
}
