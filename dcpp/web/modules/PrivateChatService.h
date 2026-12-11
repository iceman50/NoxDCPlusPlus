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

#ifndef DCPLUSPLUS_DCPP_WEB_PRIVATE_CHAT_SERVICE_H
#define DCPLUSPLUS_DCPP_WEB_PRIVATE_CHAT_SERVICE_H

#include <dcpp/core/Speaker.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/web/modules/HubService.h>

#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace dcpp {
namespace web {

/** One conversation with one user, for the API. */
class PrivateChatEntry {
public:
	typedef std::shared_ptr<PrivateChatEntry> Ptr;

	PrivateChatEntry(const UserPtr& user, const std::string& hubUrl);

	const UserPtr& getUser() const noexcept { return user; }
	/** The id in the API: the user's CID. */
	const std::string& getId() const noexcept { return id; }
	std::string getHubUrl() const;
	void setHubUrl(const std::string& url);
	ChatCache& getChat() noexcept { return chat; }

private:
	const UserPtr user;
	const std::string id;
	ChatCache chat;
	mutable std::mutex mutex;
	std::string hubUrl;
};

class PrivateChatServiceListener {
public:
	virtual ~PrivateChatServiceListener() { }
	template<int I> struct X { enum { TYPE = I }; };

	typedef X<0> ChatCreated;
	typedef X<1> ChatRemoved;
	/** The names of the fields of the chat (as the API has them) that changed. */
	typedef X<2> ChatUpdated;
	typedef X<3> ChatMessageAdded;
	typedef X<4> StatusMessageAdded;
	/** A chat text starting with a slash was posted: the command (see chatCommandEvent), not sent. */
	typedef X<5> ChatCommand;

	virtual void on(ChatCreated, const PrivateChatEntry::Ptr&) noexcept { }
	virtual void on(ChatRemoved, const PrivateChatEntry::Ptr&) noexcept { }
	virtual void on(ChatUpdated, const PrivateChatEntry::Ptr&, const std::set<std::string>&) noexcept { }
	virtual void on(ChatMessageAdded, const PrivateChatEntry::Ptr&, const ChatEntryPtr&) noexcept { }
	/** The last argument is the owner: when set, only the session with that owner id is to get the message. */
	virtual void on(StatusMessageAdded, const PrivateChatEntry::Ptr&, const ChatEntryPtr&, const std::string&) noexcept { }
	virtual void on(ChatCommand, const PrivateChatEntry::Ptr&, const json&) noexcept { }
};

/**
 * The private chats of the web API. A chat starts when somebody sends a private message, when the API opens one,
 * or when the client opens a private chat window; it stays until the API or that window closes it. With the
 * client's windows (WebServerManager::WindowHandlers) the API's chats and the windows go together: opening or
 * closing one opens or closes the other, and messages go out as the window sends them. Messages over a direct
 * (CCPM) connection come in through directMessage, from the client that shows them.
 */
class PrivateChatService : public Speaker<PrivateChatServiceListener>, private HubServiceListener {
public:
	/** The most chats kept; messages from further users are dropped until the API closes some. */
	static constexpr size_t maxChats = 500;

	PrivateChatService(WebServerManager* server);
	~PrivateChatService();

	void start();
	void stop();

	std::vector<PrivateChatEntry::Ptr> getChats() const;
	PrivateChatEntry::Ptr find(const std::string& cid) const;

	/** Open a chat with the user, or return the one there is (created says which); null when there are too many. */
	PrivateChatEntry::Ptr open(const UserPtr& user, const std::string& hubUrl, bool* created = nullptr);
	bool close(const std::string& cid);
	/** Change the hub the messages go through. */
	bool setHubUrl(const std::string& cid, const std::string& hubUrl);

	/** The client opened a private chat window (or moved one to another hub): the API has the chat too. */
	void windowOpened(const HintedUser& user);
	/** A private message that came or went over a direct (CCPM) connection; any thread. */
	void directMessage(const ChatMessage& message, const HintedUser& user);

	/** Send a message to the user of the chat, on the core thread. @throws std::runtime_error with the reason */
	void sendMessage(const std::string& cid, const std::string& text, bool thirdPerson);
	/** Send a message to the user (on the core thread) as their private chat window does when one is open, else
	 * through the hub. @throws std::runtime_error with the reason */
	void sendMessage(const HintedUser& user, const std::string& text, bool thirdPerson);
	void postCommand(const PrivateChatEntry::Ptr& chat, const json& command) { fire(PrivateChatServiceListener::ChatCommand(), chat, command); }
	/** @param owner for a message to one session only (not kept in the chat): its owner id (see chatOwnerId) */
	ChatEntryPtr addStatus(const PrivateChatEntry::Ptr& chat, const std::string& text, LogMessage::Severity severity,
		const std::string& type, const std::string& label, const std::string& owner = std::string());

private:
	void on(HubServiceListener::PrivateMessage, const HubEntry::Ptr& hub, const ChatMessage& message) noexcept override;
	void on(HubServiceListener::UserAdded, const HubEntry::Ptr& hub, const HubUserPtr& user) noexcept override;
	void on(HubServiceListener::UserRemoved, const HubEntry::Ptr& hub, const HubUserPtr& user) noexcept override;

	/** A private message of the hub, or one over a direct connection the hub's user list describes. */
	void handleMessage(const HubEntry::Ptr& hub, const ChatMessage& message);
	void userChanged(const std::string& cid);

	WebServerManager* const server;
	std::atomic<bool> running { false };

	mutable std::mutex mutex;
	std::map<std::string, PrivateChatEntry::Ptr> chats;
};

}
}

#endif
