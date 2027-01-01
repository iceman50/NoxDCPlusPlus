/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// One hub connection, seen from the windows. The core reports from its own threads; this turns every report
// into a signal on the thread the session lives on (the window thread), so that no window ever touches a core
// object. This class, PrivateChats and CoreHost are the places that listen to the core; a later "remote daemon" mode
// would be another implementation of what the windows ask of them.

#pragma once

#include "HubTypes.h"

#include <functional>
#include <memory>
#include <mutex>

#include <QHash>
#include <QObject>
#include <QString>

namespace dcpp { class Client; class UserCommand; }

namespace nox {

class WorkQueue;

class HubSession : public QObject {
	Q_OBJECT

public:
	enum State { Connecting, Connected, Disconnected };
	Q_ENUM(State)

	/** Makes the hub and starts connecting to it. `url` is what the user typed (adc://, adcs://, dchub://,
	nmdcs://, or a bare address, which means NMDC). */
	explicit HubSession(const QString& url, QObject* parent = nullptr);
	~HubSession() override;

	QString url() const { return address; }
	/** The address the core knows the hub by (the one attachments and rich text are checked against). */
	QString clientUrl() const;
	State state() const { return current; }
	QString hubName() const { return name; }
	QString hubDescription() const { return description; }
	/** What the user has: the nick in this hub. */
	QString myNick() const;
	/** The cipher of the connection, empty when it is not encrypted. */
	QString encryption() const;
	bool isTrusted() const;
	size_t userCount() const { return users; }

	/** Sends a line of chat (`thirdPerson` is the /me form). False when the hub is not connected. */
	bool say(const QString& text, bool thirdPerson = false);
	/** Whether the hub is connected and has agreed to RTF0 (CommonMark chat). */
	bool supportsRichText() const;
	/** What the user should know of emoji in this hub: the character set of an NMDC hub may not have them. Empty when they arrive. */
	QString emojiNote() const;
	/** The same for a hub that is open in another window; empty when there is none with this address. */
	static QString emojiNote(const QString& hubUrl);
	/** What became of a message sent as RTF0. */
	enum class RichResult {
		Sent,
		/** The hub is not connected, or does not take RTF0 (or it is switched off in the settings). */
		Unsupported,
		/** The text has no formatting, is too large, or has media or an attachment that can't be sent. */
		Invalid,
		/** The connection changed while it was sent. */
		Failed
	};
	/** Sends Markdown as RTF0: the hub must take it, and the text is checked as the older Windows program does (/rtf). */
	RichResult sayRich(const QString& text);
	void reconnect();
	/** Tells the window again of every user that is online, with the country looked up anew. */
	void refreshUsers();
	/** The answer to passwordNeeded(). */
	void sendPassword(const QString& password);
	/** The answer to passwordNeeded() with the nick to use in this hub. */
	void login(const QString& nick, const QString& password);
	/** What the user is in this hub: 0 for nothing special (or when it is not connected), 1 for registered, 2 for an operator. */
	int rank() const;
	/** Sends a command of the hub's menu (a user command of the context "hub"); `lineParams` holds what was asked for
	(the key is "line:" and the name). */
	void sendCommand(const dcpp::UserCommand& command, const QHash<QString, QString>& lineParams);
	/** Leaves the hub. The session stays, and can reconnect(). */
	void disconnectNow();
	/** Goes to another hub in this session (a redirect, or /join): the old connection is dropped and the address
	changes. False, with the reason, when it cannot (an empty address, a hub that is already open). */
	bool redirect(const QString& target, QString& reason);
	/** The core's object of the hub this session is in (it changes with a redirect); for the web API to find the window. */
	dcpp::Client* coreClient() const { return client; }
	/** The setting of the hub, with the favorite's and the program's defaults in it. */
	bool showJoins() const;
	bool favShowJoins() const;
	void setShowJoins(bool on);
	void setFavShowJoins(bool on);
	/** What the hub is, in lines for /info: the address, ip and port, users, share, and the user's own identity. */
	QStringList info(int users) const;
	/** The address with the hub's key print, for copying (adcs only); empty when there is none. */
	QString addressWithKeyprint() const;
	bool isAdc() const;
	/** Gives a line that starts with a slash to the plugins; true when one of them took it. */
	bool pluginCommand(const QString& line);
	/** What the user typed for the hub's password. */
	QString password() const;
	void setPassword(const QString& password);
	void setAutoReconnect(bool on);
	/** Where the chat or the status messages of the hub are logged, for the "open the log" commands. */
	QString logPath(bool status) const;
	/** Whether the main chat of this hub is logged (the hub's setting, with the favorite's and the program's defaults). */
	bool logsMainChat() const;
	void setLogMainChat(bool on);
	/** Writes a line to the log of the chat or, with `status`, of the status messages (the log adds the time itself).
	`text` is the line as the chat shows it: "<nick> text", "* nick text" or "*** text". */
	void log(bool status, const QString& text) const;

Q_SIGNALS:
	void stateChanged(nox::HubSession::State state, const QString& text);
	void infoChanged(const QString& name, const QString& description);
	void chat(const nox::ChatLine& line);
	/** A private message through this hub (the nick, and whether the other party is a hub or a bot, are filled in). */
	void privateMessage(const nox::PmEvent& event);
	/** The users that came, changed or went, in the order it happened. */
	void usersChanged(const QVector<nox::UserOp>& operations);
	void passwordNeeded();
	/** The hub asks to go to another address; `downgrade` is whether that address is not encrypted. */
	void redirectRequested(const QString& target, bool downgrade);

private:
	class Listener;

	/** What the listener gathered; delivered in one piece, so that a hub that lists ten thousand users makes a few
	signals, not ten thousand. */
	void deliverUsers();
	void deliverPrivate(PmEvent event);

	QString address;
	dcpp::Client* client = nullptr;
	/** From the threads of the core to the one of the window. */
	WorkQueue* queue;
	std::unique_ptr<Listener> listener;
	State current = Connecting;
	QString name, description;
	size_t users = 0;

	std::mutex pendingMutex;
	QVector<UserOp> pending;
	bool deliveryQueued = false;
};

} // namespace nox
