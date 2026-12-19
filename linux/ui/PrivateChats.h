/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Private chats, seen from the windows: who the other party is, how a message reaches them, what the settings say
// of showing the ones that come in, and the messages that arrive over direct channels (CCPM) between two clients.
// The ones that come through a hub are HubSession's; both end up as PmEvents. This class and HubSession, CoreHost and
// UserActions are what the windows reach the core through.

#pragma once

#include "HubTypes.h"

#include <memory>

#include <QObject>
#include <QString>

namespace nox {

class PrivateChats : public QObject {
	Q_OBJECT

public:
	/** What to do with a message from a hub that has no window yet. */
	enum class Where {
		/** Drop it (the settings ask to ignore hub or bot messages). */
		Ignore,
		/** Open a window. */
		Window,
		/** Show it in the chat of the hub it came through. */
		HubChat
	};

	/** Starts listening to the core's direct channels, and lets them in for the users that have a window (the same
	rule as the Windows program). */
	explicit PrivateChats(QObject* parent = nullptr);
	/** Everything that listens to the core goes here, before the core stops. */
	~PrivateChats() override;

	/** Fills in what the core knows of the other party: the nick, when the message did not carry it, and whether it
	is a hub or a bot. On the windows' thread. */
	static void complete(PmEvent& event);
	/** What the settings say about a message that came through a hub. */
	static Where whereTo(const PmEvent& event, bool windowOpen);
	/** The most windows to open for private chats (a setting). */
	static int maxWindows();

	static PeerInfo peer(const QString& cid, const QString& hub);
	/** Sends a message: over the direct channel to the user when there is one, else through a hub (the given one, or
	another where the user is). What comes back is the same as for what others write: a PmEvent with `mine` set, so the
	window shows nothing before it does. False, with the reason, when it could not be sent. */
	static bool send(const QString& cid, const QString& hub, const QString& text, bool thirdPerson, QString& reason);

	/** Asks for a direct encrypted channel to the user (CCPM), so that the messages do not go through a hub. This only
	starts it: it is open when peer().direct says so. False, with the reason, when it cannot be tried (the user is
	offline or does not support it, or it is switched off in the settings). */
	static bool openDirect(const QString& cid, const QString& hub, QString& reason);

	/** Tells that the window of this user was opened or closed. Closing it also closes the direct channel to the user. */
	void setOpen(const QString& cid, bool open);

	/** Writes a line of a private chat to the log, when the settings ask for it. */
	static void log(const PmEvent& event);
	/** The file the log of a private chat is in (for /log). */
	static QString logPath(const QString& cid, const QString& nick, const QString& hub);

Q_SIGNALS:
	/** A message over a direct channel, from any user (or the user's own, sent that way). */
	void direct(const nox::PmEvent& event);

private:
	class Listener;

	std::unique_ptr<Listener> listener;
};

} // namespace nox
