/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a hub tells the windows, as plain values: the core's objects (OnlineUser and the like) live only for the
// length of the call that hands them out, and the core calls from its own threads.

#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>

namespace nox {

struct UserRow {
	quint32 sid = 0;
	QString nick, description, tag, connection, email, ip, country, cid;
	/** Slots, and how many of them are free, as the user's client tells (empty when it does not). */
	QString slots, freeSlots;
	qint64 shared = 0;
	bool op = false, bot = false, away = false, self = false, hidden = false;
	/** On the list of favorite users (the list sorts these first when the setting says so). */
	bool favorite = false;
	/** For the icon: we are passive and the user is too, so no connection can be made to them; the user has no free slot. */
	bool noConnect = false, noSlot = false;
	/** The country of the user's IP, a two-letter code in upper case, for the flag; empty when it is not known. */
	QString countryCode;
	/** What the rules of the user matching say about how the user is shown: colors as 0xRRGGBB (-1 for none) and a font
	in the form of the older Windows program's font settings (empty for none). */
	int textColor = -1, bgColor = -1;
	QString font;
};

struct UserOp {
	enum Kind { Upsert, Remove, Clear };
	Kind kind = Upsert;
	/** For Remove only the cid counts. */
	UserRow row;
	/** A single report of the hub (a user came or went), which the window may announce; not one of a list of users. */
	bool announce = false;
};

struct ChatLine {
	enum Kind {
		/** <nick> text */
		Message,
		/** * nick text (the /me form) */
		ThirdPerson,
		/** What the client says about the hub: connecting, disconnected, ... */
		Status,
		/** A problem. */
		Error,
		/** A private message that came through the hub. */
		Private
	};
	Kind kind = Message;
	/** Seconds since the epoch; zero for none. */
	qint64 time = 0;
	QString nick;
	QString text;
	bool mine = false;
	/** Makes the whole text of a status line a link to this (a redirect the user may follow). */
	QString link;
	/** What the core made of the message for a display (ChatMessage::htmlMessage); empty for a line the program made. */
	QString markup;
	/** A status line the hub sent that is spam (kicks, debug messages): "Filter spam messages" keeps it out of the chat. */
	bool spam = false;
	/** A line of the hub that passes itself off as something else (a line of the protocol): shown as it is, without links. */
	bool inert = false;
};

/** A private message, with who it is with. */
struct PmEvent {
	/** The other party's CID. */
	QString cid;
	/** Their nick; empty until PrivateChats::complete() has filled it in. */
	QString nick;
	/** The hub it came through, or where the other party was seen; the address a reply is first tried with. */
	QString hub;
	/** The other party is a hub or a bot (set by PrivateChats::complete()). */
	bool fromHub = false, fromBot = false;
	/** It came over a direct channel between the two clients, not through a hub. */
	bool direct = false;
	/** Message or ThirdPerson; `mine` says who wrote it. */
	ChatLine line;
};

/** What the core knows of the other party of a private chat. */
struct PeerInfo {
	QString nick;
	/** The hub the next message goes through, or empty when the user is in none of the hubs that are open. */
	QString hub;
	/** The hubs both are in: their names, and in the same order their addresses. */
	QStringList hubNames;
	QStringList hubUrls;
	bool online = false;
	/** A direct channel to the user is open, so that a message does not go through a hub. */
	bool direct = false;
	/** An NMDC user (no direct channel is queued for these, and one that was asked for is waited for). */
	bool nmdc = false;
};

/** What a user's menu needs to know. */
struct UserState {
	bool online = false;
	bool favorite = false;
	bool ignored = false;
	/** An NMDC user: the ignore list matches these by nick and hub, so the user must be in the hub to be ignored. */
	bool nmdc = false;
};

} // namespace nox

Q_DECLARE_METATYPE(nox::UserRow)
Q_DECLARE_METATYPE(nox::UserOp)
Q_DECLARE_METATYPE(nox::ChatLine)
Q_DECLARE_METATYPE(nox::PmEvent)
