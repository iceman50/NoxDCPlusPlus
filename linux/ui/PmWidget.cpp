/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "PmWidget.h"

#include "Core.h"
#include "ChatCommands.h"
#include "ChatInput.h"
#include "ChatView.h"
#include "LinkActions.h"
#include "PrivateChats.h"
#include "UserCommands.h"
#include "UserMenu.h"
#include "settings/Icons.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

PmWidget::PmWidget(const QString& cid, const QString& hub, const QString& nick, QWidget* parent) :
	QWidget(parent), userCid(cid), hubUrl(hub), userNick(nick)
{
	header = new QLabel(this);
	header->setTextFormat(Qt::PlainText);
	header->setWordWrap(true);
	chat = new ChatView(this);
	// The window starts with the last lines of the log of the chat.
	chat->addLogTail(PrivateChats::logPath(cid, nick, hub), dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::PM_LAST_LOG_LINES));
	chat->setMenuFiller([this](QMenu* menu) {
		addSearchMenu(menu, chat->searchText(), info.hub.isEmpty() ? hubUrl : info.hub,
			[this](const QString& what, int type, const QString& where) { Q_EMIT searchTextRequested(what, type, where); });
		addCommands(menu);
	});
	input = new ChatInput(this);

	directButton = new QPushButton(tr("Open a direct channel"), this);
	directButton->setToolTip(tr("Connects to the user's client, so that the messages do not go through the hub. Both clients must support it."));
	auto* top = new QHBoxLayout;
	top->addWidget(header, 1);
	top->addWidget(directButton, 0, Qt::AlignTop);

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(6, 6, 6, 6);
	layout->addLayout(top);
	layout->addWidget(chat, 1);
	layout->addWidget(input);

	connect(input, &QLineEdit::returnPressed, this, &PmWidget::onReturn);
	typingTimer = new QTimer(this);
	typingTimer->setSingleShot(true);
	connect(typingTimer, &QTimer::timeout, this, [this] { updateTyping(false); });
	connect(input, &QLineEdit::textEdited, this, [this] { updateTyping(); });
	input->installEventFilter(this);
	connect(chat, &QTextBrowser::anchorClicked, this, &PmWidget::linkActivated);
	connect(directButton, &QPushButton::clicked, this, &PmWidget::openDirect);

	// Who is online, and where, changes without a signal that reaches here: look now and then.
	timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &PmWidget::refresh);
	timer->start(3000);
	refresh();
}

PmWidget::~PmWidget() = default;

QString PmWidget::summary() const {
	QStringList parts;
	if(remoteTyping) {
		parts << tr("User is typing...");
	}
	if(!info.online) {
		parts << tr("Offline: messages cannot be sent until the user is back in one of your hubs");
	} else if(info.direct) {
		parts << tr("Online, direct channel open (the hubs do not see the messages)");
	} else {
		parts << tr("Online, messages go through the hub");
	}
	if(!info.hubNames.isEmpty()) {
		parts << tr("Hubs: %1").arg(info.hubNames.join(QStringLiteral(", ")));
	}
	return parts.join(QStringLiteral(" - "));
}

QString PmWidget::chatText() const {
	return chat->toPlainText();
}

void PmWidget::refresh() {
	const auto before = info;
	info = PrivateChats::peer(userCid, hubUrl);
	if(!info.nick.isEmpty() && info.nick != userNick) {
		userNick = info.nick;
	}
	// A chat goes on in the hub the user is in now.
	if(info.online && !info.hub.isEmpty()) {
		// Messages that wait for a direct channel wait for the one with the hub they were typed for.
		if(hubUrl.compare(info.hub, Qt::CaseInsensitive) != 0) {
			requireDirect = false;
		}
		hubUrl = info.hub;
	}

	// The direct channel: what became of an attempt to open it, and when it closes.
	if(info.direct && !wasDirect) {
		note(ChatLine::Status, tr("A direct encrypted channel is open: the messages do not go through a hub."));
		directAttemptStarted = 0;
		// From now on a message to the user, when offline, waits for the channel instead of going through a hub.
		requireDirect = true;
		localTyping = false;
		remoteTyping = false;
		updateTyping();
		sendSeenIfActive();
	} else if(!info.direct && wasDirect) {
		note(ChatLine::Status, tr("The direct channel is closed: the messages go through the hub again."));
		localTyping = false;
		remoteTyping = false;
	} else if(directAttemptStarted != 0 && !info.direct && QDateTime::currentMSecsSinceEpoch() - directAttemptStarted > 30000) {
		note(ChatLine::Error, tr("The direct channel could not be opened: no answer in 30 seconds."));
		directAttemptStarted = 0;
	}
	wasDirect = info.direct;
	timer->setInterval(directAttemptStarted != 0 ? 500 : 3000);

	directButton->setEnabled(info.online && !info.direct && directAttemptStarted == 0);
	header->setText(userNick + QLatin1Char('\n') + summary());
	if(before.online != info.online || before.direct != info.direct || before.nick != info.nick) {
		Q_EMIT changed();
	}
}

void PmWidget::fillTabMenu(QMenu* menu) {
	menu->addAction(resIcon("TrayPM"), tr("Message outbox..."), this, &PmWidget::outboxRequested);
	UserRow row;
	row.cid = userCid;
	row.nick = userNick;
	UserMenuActions actions;
	auto* userMenu = makeUserMenu(menu, info.hub.isEmpty() ? hubUrl : info.hub, { row }, actions);
	for(auto* action: userMenu->actions()) {
		menu->addAction(action);
	}
	addCommands(menu);
}

void PmWidget::addCommands(QMenu* menu) {
	const auto hub = info.hub.isEmpty() ? hubUrl : info.hub;
	addUserCommands(menu, dcpp::UserCommand::CONTEXT_USER, QStringList(hub), this,
		[this, hub](const dcpp::UserCommand& command, const LineParams& params) { sendUserCommand(userCid, hub, command, params); });
}

void PmWidget::openDirect() {
	QString reason;
	if(!PrivateChats::openDirect(userCid, hubUrl, reason)) {
		note(ChatLine::Error, tr("The direct channel cannot be opened: %1").arg(reason));
		return;
	}
	note(ChatLine::Status, tr("Opening a direct encrypted channel..."));
	directAttemptStarted = QDateTime::currentMSecsSinceEpoch();
	refresh();
}

void PmWidget::markRead() {
	if(unreadCount != 0) {
		unreadCount = 0;
		Q_EMIT changed();
	}
	sendSeenIfActive();
}

void PmWidget::peerEvent(PrivateChats::PeerEvent event) {
	switch(event) {
	case PrivateChats::PeerEvent::Seen:
		++seens;
		note(ChatLine::Status, tr("Message seen"));
		break;
	case PrivateChats::PeerEvent::TypingOn:
		++typings;
		remoteTyping = true;
		break;
	case PrivateChats::PeerEvent::TypingOff:
		remoteTyping = false;
		break;
	case PrivateChats::PeerEvent::NoAutoConnect:
		break;
	case PrivateChats::PeerEvent::Quit:
		remoteTyping = false;
		note(ChatLine::Status, tr("User closed the private message window"));
		break;
	}
	header->setText(userNick + QLatin1Char('\n') + summary());
}

void PmWidget::typeText(const QString& text) {
	input->setFocus();
	input->setText(text);
	updateTyping();
}

void PmWidget::updateTyping(bool refreshTimeout) {
	const bool ready = info.direct && PrivateChats::canSendInfo(userCid, info.hub.isEmpty() ? hubUrl : info.hub);
	const bool typing = ready && refreshTimeout && !input->text().isEmpty() && input->hasFocus() && isVisible() && window()->isActiveWindow();
	if(typing != localTyping) {
		localTyping = typing;
		PrivateChats::sendInfo(userCid, info.hub.isEmpty() ? hubUrl : info.hub, "TP", typing ? QStringLiteral("1") : QStringLiteral("0"));
	}
	if(typing) {
		typingTimer->start(5000);
	} else {
		typingTimer->stop();
	}
}

void PmWidget::sendSeenIfActive() {
	if(seenPending && isVisible() && window()->isActiveWindow()) {
		if(PrivateChats::sendInfo(userCid, info.hub.isEmpty() ? hubUrl : info.hub, "SN", QStringLiteral("1"))) {
			seenPending = false;
		}
	}
}

bool PmWidget::eventFilter(QObject* watched, QEvent* event) {
	if(watched == input) {
		if(event->type() == QEvent::FocusOut) {
			updateTyping(false);
		} else if(event->type() == QEvent::FocusIn) {
			sendSeenIfActive();
			updateTyping();
		}
	}
	return QWidget::eventFilter(watched, event);
}

void PmWidget::hideEvent(QHideEvent* event) {
	updateTyping(false);
	QWidget::hideEvent(event);
}

void PmWidget::add(const PmEvent& event) {
	if(!event.hub.isEmpty() && !event.line.mine) {
		// What the user writes through another hub moves the chat there.
		hubUrl = event.hub;
	}
	if(!event.nick.isEmpty() && !event.line.mine) {
		userNick = event.nick;
	}
	chat->add(event.line);
	PrivateChats::log(event);
	if(!event.line.mine) {
		++unreadCount;
		// The other client is told, over the direct channel, that the message was looked at.
		if(event.direct) {
			seenPending = true;
			sendSeenIfActive();
		}
	}
	if(event.direct) {
		++directCount;
	}
	refresh();
	Q_EMIT changed();
	Q_EMIT activity();
}

void PmWidget::note(ChatLine::Kind kind, const QString& text) {
	chat->addNote(kind, text);
	Q_EMIT activity();
}

bool PmWidget::sendText(const QString& text) {
	QString reason;
	if(!PrivateChats::send(userCid, hubUrl, text, false, reason)) {
		note(ChatLine::Error, reason);
		return false;
	}
	return true;
}

void PmWidget::submit(const QString& text) {
	input->setText(text);
	onReturn();
}

void PmWidget::onReturn() {
	const QString line = input->take();
	// The box is empty: the other client is told that the typing stopped.
	updateTyping();
	if(line.isEmpty()) {
		return;
	}
	bool thirdPerson = false;
	// The text is the output of a command (/me, /stats ...), not what was typed: no "user offline" question for it.
	bool fromCommand = false;
	QString text = line;
	if(line.startsWith(QLatin1Char('/'))) {
		QString cmd, param;
		ChatCommands::split(line, cmd, param);
		auto is = [&cmd](const char* name) { return cmd.compare(QLatin1String(name), Qt::CaseInsensitive) == 0; };
		const auto result = ChatCommands::check(line, hubUrl);
		if(result.handled) {
			if(!result.search.isEmpty()) {
				Q_EMIT searchRequested(result.search, hubUrl);
			}
			if(!result.status.isEmpty()) {
				note(ChatLine::Status, result.status);
			}
			if(result.message.isEmpty()) {
				return;
			}
			text = result.message;
			thirdPerson = result.thirdPerson;
			fromCommand = true;
		} else if(is("clear")) {
			const int keep = param.toInt();
			if(keep <= 0) {
				chat->clear();
			} else {
				auto* document = chat->document();
				const int blocks = document->blockCount();
				if(keep < blocks) {
					QTextCursor cursor(document);
					cursor.movePosition(QTextCursor::Start);
					cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor, blocks - keep);
					cursor.removeSelectedText();
				}
			}
			return;
		} else if(is("f")) {
			if(!param.isEmpty() && !chat->find(param, QTextDocument::FindBackward)) {
				note(ChatLine::Status, tr("%1 was not found").arg(param));
			}
			return;
		} else if(is("close")) {
			Q_EMIT closeRequested();
			return;
		} else if(is("log")) {
			Q_EMIT logRequested();
			return;
		} else if(is("outbox")) {
			Q_EMIT outboxRequested();
			return;
		} else if(is("direct") || is("encrypted")) {
			openDirect();
			return;
		} else if(is("help")) {
			note(ChatLine::Status, tr("Keyboard commands:") + QLatin1Char('\n') + (param.compare(QLatin1String("brief"), Qt::CaseInsensitive) == 0
				? ChatCommands::briefCommands() + tr(", /direct, /encrypted, /outbox")
				: ChatCommands::descriptiveCommands() + QLatin1Char('\n') + tr("/direct\n/encrypted\n\tStarts a direct encrypted communication channel to avoid spying on your private messages.\n/outbox\n\tShows the messages that are saved to be sent when the user is back, or the direct channel is open.")));
			return;
		} else if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SEND_UNKNOWN_COMMANDS)) {
			text = line;
		} else {
			note(ChatLine::Status, tr("Unknown command: %1").arg(cmd));
			return;
		}
	}

	// What was sent comes back as any message of the chat does, and is shown then. What could not be sent stays in the
	// box, to be sent when the way to the user is back.
	if(!deliverText(text, thirdPerson, fromCommand)) {
		input->setText(line);
	}
}

bool PmWidget::deliverText(const QString& text, bool thirdPerson, bool fromCommand) {
	const auto now = PrivateChats::peer(userCid, hubUrl);
	// Having asked for a direct channel with an NMDC user, nothing goes through the hub until that succeeds or fails.
	if(now.nmdc && directAttemptStarted != 0 && !now.direct) {
		note(ChatLine::Status, tr("Waiting for the direct encrypted channel; the message was not sent"));
		return false;
	}
	if(!fromCommand && !now.online && !now.direct && !PrivateChats::outboxEnabled()) {
		note(ChatLine::Error, tr("User offline: Enable offline messages in View > Message outbox to save this message for later."));
		return false;
	}
	const auto delivery = PrivateChats::deliver(userCid, hubUrl, text, thirdPerson, requireDirect);
	switch(delivery.kind) {
	case PrivateChats::Delivery::Kind::Sent:
		return true;
	case PrivateChats::Delivery::Kind::Queued:
		note(ChatLine::Status, (delivery.direct
			? tr("Message queued locally (#%1). Waiting for a direct encrypted channel; manage it in View > Message outbox.")
			: tr("Message queued locally (#%1). Waiting for the original hub route; manage it in View > Message outbox.")).arg(delivery.id));
		return true;
	case PrivateChats::Delivery::Kind::Failed:
		break;
	}
	if(!delivery.reason.isEmpty()) {
		note(ChatLine::Error, delivery.reason);
	}
	note(ChatLine::Error, fromCommand ? tr("The message could not be sent because the active route changed.")
		: tr("The message could not be sent or queued. It is still in the input box."));
	return false;
}

} // namespace nox
