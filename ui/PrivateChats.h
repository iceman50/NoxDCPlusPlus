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

class WorkQueue;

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
	rule as the older Windows program). */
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

	/** Sends Markdown as RTF0 (/rtf, /stats rtf): over the direct channel when the chat has one (a channel whose other end
	does not take RTF0 is a failure: it never goes through a hub), else through a hub that both ends take it in. Never
	saved in the message outbox. False, with the reason, when it was not sent. */
	static bool sendRich(const QString& cid, const QString& hub, const QString& text, QString& reason);

	/** Whether Markdown can be sent to the user now as RTF0, as sendRich would: it is switched on, and the direct channel of
	the chat (when `direct`) or one of the hubs both are in takes it. For the button of the window. */
	static bool richTextAvailable(const QString& cid, const QString& hub, bool direct);

	/** What became of a message that was typed in a chat. */
	struct Delivery {
		enum class Kind {
			/** It could not be sent or saved: `reason` says why. */
			Failed,
			/** It went to the user, over a direct channel or through a hub. */
			Sent,
			/** It was saved in the message outbox, to be sent when the route is ready: `id` is its number. */
			Queued
		};
		Kind kind = Kind::Failed;
		qint64 id = 0;
		/** Queued: it waits for a direct encrypted channel, not for the hub. */
		bool direct = false;
		QString reason;
	};
	/** Sends what was typed, or saves it in the message outbox (when that is switched on) while the user is offline, or
	while the direct channel that the chat had is not open: the same decisions as the older Windows program. `requireDirect`:
	the chat has had a direct channel, so a message to the user while offline waits for one. */
	static Delivery deliver(const QString& cid, const QString& hub, const QString& text, bool thirdPerson, bool requireDirect);
	/** Whether offline messages are switched on (View > Message outbox). */
	static bool outboxEnabled();

	/** Asks for a direct encrypted channel to the user (CCPM), so that the messages do not go through a hub. This only
	starts it: it is open when peer().direct says so. False, with the reason, when it cannot be tried (the user is
	offline or does not support it, or it is switched off in the settings). `token` gets what the attempt is known by. */
	bool openDirect(const QString& cid, const QString& hub, QString& reason, QString& token);
	/** Gives up an attempt to open a direct channel. */
	static void cancelDirect(const QString& cid, const QString& hub, const QString& token);
	/** Closes the direct channel to a user whose window stays open; the other client is told not to open it again by itself,
	and the ones it opens are not let in until openDirect() is asked for again (or accept() is). False when there is none. */
	bool closeDirect(const QString& cid);
	/** Direct channels that the other client opens are let in again. */
	void accept(const QString& cid);

	/** What the settings say of the channels the program opens by itself ("Always attempt ..."): how many attempts in a row,
	after how long a channel counts as stable (the count starts anew), and the wait before the next attempt after so many
	(longer each time, and not the same twice, so that two clients do not keep trying at the same moment). In milliseconds. */
	static unsigned maxAutomaticAttempts();
	static qint64 stableConnectionTime();
	static qint64 reconnectDelay(unsigned attempts);

	/** What the other client tells over a direct channel besides messages (private message information, CPMI). */
	enum class PeerEvent { Seen, TypingOn, TypingOff, NoAutoConnect, Quit };
	/** Whether the direct channel to the user in this hub can carry private message information. */
	static bool canSendInfo(const QString& cid, const QString& hub);
	/** Tells the other client something: "TP" "1"/"0" (typing), "SN" "1" (the messages were seen). False when there is no
	channel that does it. */
	static bool sendInfo(const QString& cid, const QString& hub, const char* name, const QString& value);

	/** Tells that the window of this user was opened or closed. Closing it also closes the direct channel to the user. */
	void setOpen(const QString& cid, bool open);

	/** Gives a line that starts with a slash, typed in a private chat, to the plugins; true when one of them took it. */
	static bool pluginCommand(const QString& cid, const QString& hub, const QString& line);

	/** Writes a line of a private chat to the log, when the settings ask for it. */
	static void log(const PmEvent& event);
	/** The file the log of a private chat is in (for /log). */
	static QString logPath(const QString& cid, const QString& nick, const QString& hub);

Q_SIGNALS:
	/** A message over a direct channel, from any user (or the user's own, sent that way). */
	void direct(const nox::PmEvent& event);
	/** The other client told something over a direct channel (the window of that user is open). */
	void peerEvent(const QString& cid, nox::PrivateChats::PeerEvent event);
	/** An attempt to open a direct channel failed. */
	void directFailed(const QString& cid, const QString& token, const QString& reason);
	/** The user of an open window came online, left or changed in a hub, or a direct channel to the user opened. */
	void peerChanged(const QString& cid);
	/** The direct channel to a user closed; `reason` is what went wrong, empty when nothing did. */
	void directClosed(const QString& cid, const QString& reason);
	/** So many messages of this user over a direct channel came faster than they can be shown, and are not. */
	void messagesLeftOut(const QString& cid, quint64 count);

private:
	class Listener;

	/** From the threads of the core to the one of the windows. */
	WorkQueue* queue;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
