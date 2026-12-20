/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ChatConvert.h"

#include "Core.h"
#include "Convert.h"

#include <dcpp/hub/ClientManager.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/user/User.h>
#include <dcpp/util/text/Text.h>

namespace nox {

using namespace dcpp;

ChatLine chatLine(const ChatMessage& message, bool mine) {
	ChatLine line;
	line.time = static_cast<qint64>(message.messageTimestamp ? message.messageTimestamp : message.timestamp);
	const auto nick = Text::toDisplayName(message.nick);
	line.nick = qs(nick);
	line.mine = mine;
	const auto prefix = message.thirdPerson ? "* " + nick + " " : "<" + nick + "> ";
	const auto pos = message.message.find(prefix);
	line.text = qs(pos == std::string::npos ? message.message : message.message.substr(pos + prefix.size()));
	line.kind = message.thirdPerson ? ChatLine::ThirdPerson : ChatLine::Message;
	line.markup = qs(message.htmlMessage);
	return line;
}

PmEvent pmEvent(const ChatMessage& message, const std::string& hub, bool direct) {
	const auto me = ClientManager::getInstance()->getMe();
	const bool mine = message.from == me;
	// Whoever wrote it, the other party is the one that is not the user: for what the user wrote, the one it went
	// to; for the rest, the one it came from.
	const auto& other = message.replyTo == me ? message.to : message.replyTo;

	PmEvent event;
	event.line = chatLine(message, mine);
	event.hub = qs(hub);
	event.direct = direct;
	if(other && other != me) {
		event.cid = qs(other->getCID().toBase32());
	}
	if(!mine) {
		event.nick = event.line.nick;
	}
	return event;
}

} // namespace nox
