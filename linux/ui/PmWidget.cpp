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
#include "Convert.h"
#include "LinkActions.h"
#include "PrivateChats.h"
#include "RichTextEditorDialog.h"
#include "UserActions.h"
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

#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/private/DirectTransferManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>

namespace nox {

PmWidget::PmWidget(const QString& cid, const QString& hub, const QString& nick, QWidget* parent) :
	QWidget(parent), userCid(cid), hubUrl(hub), userNick(nick)
{
	header = new QLabel(this);
	header->setTextFormat(Qt::PlainText);
	header->setWordWrap(true);
	chat = new ChatView(this);
	// A double click on the name of the other user: their file list, as the setting says (the other choices of it are
	// about a hub, where the user is among others).
	chat->setNickHandler([this](const QString&) {
		const int action = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::USER_DOUBLE_CLICK);
		if(action != dcpp::SettingsManager::USER_DOUBLE_CLICK_GET_LIST && action != dcpp::SettingsManager::USER_DOUBLE_CLICK_BROWSE_LIST) {
			return false;
		}
		useractions::getList(userCid, hubUrl, action == dcpp::SettingsManager::USER_DOUBLE_CLICK_BROWSE_LIST);
		return true;
	});
	// The window starts with the last lines of the log of the chat.
	chat->addLogTail(PrivateChats::logPath(cid, nick, hub), dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::PM_LAST_LOG_LINES));
	chat->setMenuFiller([this](QMenu* menu) {
		if(privateSendReady()) {
			menu->addSeparator();
			menu->addAction(resIcon("File"), tr("Private Send..."), this, &PmWidget::requestPrivateSend);
			menu->addSeparator();
		}
		addSearchMenu(menu, chat->searchText(), info.hub.isEmpty() ? hubUrl : info.hub,
			[this](const QString& what, int type, const QString& where) { Q_EMIT searchTextRequested(what, type, where); });
		addCommands(menu);
	});
	input = new ChatInput(this);

	directButton = new QPushButton(tr("Open a direct channel"), this);
	directButton->setToolTip(tr("Connects to the user's client, so that the messages do not go through the hub. Both clients must support it."));
	sendButton = new QPushButton(resIcon("File"), tr("Private Send..."), this);
	sendButton->setToolTip(tr("Sends a file to the user, or receives one, over a direct encrypted channel. The user has to accept it."));
	sendButton->setVisible(privateSendReady());
	auto* top = new QHBoxLayout;
	top->addWidget(header, 1);
	top->addWidget(sendButton, 0, Qt::AlignTop);
	top->addWidget(directButton, 0, Qt::AlignTop);

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(6, 6, 6, 6);
	layout->addLayout(top);
	layout->addWidget(chat, 1);
	// The box, and the button of the editor of rich text (there while the user can be sent RTF0), as in the Windows program.
	rtfButton = new QPushButton(tr("RTF..."), this);
	rtfButton->setObjectName(QStringLiteral("rtfButton"));
	rtfButton->setToolTip(tr("Writes a message with formatting (ADC RTF0, CommonMark) in an editor with buttons for bold, lists, tables and attachments, and a preview."));
	rtfButton->setVisible(false);
	auto* inputRow = new QHBoxLayout;
	inputRow->setContentsMargins(0, 0, 0, 0);
	inputRow->addWidget(input, 1);
	inputRow->addWidget(rtfButton, 0, Qt::AlignBottom);
	layout->addLayout(inputRow);

	connect(input, &ChatInput::returnPressed, this, &PmWidget::onReturn);
	typingTimer = new QTimer(this);
	typingTimer->setSingleShot(true);
	connect(typingTimer, &QTimer::timeout, this, [this] { updateTyping(false); });
	connect(input, &ChatInput::textEdited, this, [this] { updateTyping(); });
	input->installEventFilter(this);
	connect(chat, &QTextBrowser::anchorClicked, this, &PmWidget::linkActivated);
	connect(directButton, &QPushButton::clicked, this, &PmWidget::openDirect);
	connect(sendButton, &QPushButton::clicked, this, &PmWidget::requestPrivateSend);
	connect(rtfButton, &QPushButton::clicked, this, &PmWidget::openRichEditor);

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
	// The window also sets up the approval of the contact, so it is there before a channel is.
	sendButton->setVisible(privateSendReady());
	rtfButton->setVisible(info.online && PrivateChats::richTextAvailable(userCid, info.hub.isEmpty() ? hubUrl : info.hub, info.direct));
	header->setText(userNick + QLatin1Char('\n') + summary());
	if(before.online != info.online || before.direct != info.direct || before.nick != info.nick) {
		Q_EMIT changed();
	}
}

void PmWidget::fillTabMenu(QMenu* menu) {
	menu->addAction(resIcon("TrayPM"), tr("Message outbox..."), this, &PmWidget::outboxRequested);
	if(privateSendReady()) {
		menu->addSeparator();
		menu->addAction(resIcon("File"), tr("Private Send..."), this, &PmWidget::requestPrivateSend);
		menu->addSeparator();
	}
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

bool PmWidget::privateSendReady() {
	return dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ENABLE_PRIVATE_SEND) && dcpp::DirectTransferManager::available();
}

void PmWidget::requestPrivateSend() {
	// Looked at again now, in case the setting just changed.
	sendButton->setVisible(privateSendReady());
	if(!privateSendReady()) {
		return;
	}
	// Private Send does not go over the chat channels of NMDC hubs.
	if(info.online && !info.direct && directAttemptStarted == 0) {
		const auto user = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(userCid)));
		if(user && !user->isNMDC()) {
			openDirect();
		}
	}
	Q_EMIT privateSendRequested(userCid, hubUrl);
}

void PmWidget::privateSendNotice(const QString& text) {
	note(ChatLine::Status, text);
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
	lastMessageTime = event.line.time > 0 ? event.line.time : QDateTime::currentSecsSinceEpoch();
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

bool PmWidget::sendFromWeb(const QString& text, bool thirdPerson) {
	return deliverText(text, thirdPerson, false, true);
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
		// The plugins come first, as in the Windows window.
		if(PrivateChats::pluginCommand(userCid, hubUrl, line)) {
			return;
		}
		const auto result = ChatCommands::check(line, hubUrl);
		if(result.handled) {
			if(!result.search.isEmpty()) {
				Q_EMIT searchRequested(result.search, hubUrl);
			}
			if(result.lock) {
				Q_EMIT lockRequested();
			}
			if(!result.frame.isEmpty()) {
				Q_EMIT frameRequested(result.frame);
			}
			if(!result.status.isEmpty()) {
				note(ChatLine::Status, result.status);
			}
			if(result.message.isEmpty()) {
				return;
			}
			if(result.richText) {
				// A report written in Markdown (/stats rtf): the same route checks as /rtf, and never queued.
				if(!deliverRichText(result.message)) {
					input->setText(line);
				}
				return;
			}
			text = result.message;
			thirdPerson = result.thirdPerson;
			fromCommand = true;
		} else if(is("clear")) {
			const int keep = param.toInt();
			if(keep <= 0) {
				chat->clearChat();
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
		} else if(is("rtf")) {
			if(param.trimmed().isEmpty()) {
				note(ChatLine::Status, tr("Usage: /rtf <message>"));
			} else if(!deliverRichText(param)) {
				input->setText(line);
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
		} else if(is("grant")) {
			useractions::grantSlot(userCid, hubUrl);
			note(ChatLine::Status, tr("Slot granted"));
			return;
		} else if(is("favorite") || is("fav")) {
			useractions::setFavorite(userCid, true);
			note(ChatLine::Status, tr("Favorite user added"));
			return;
		} else if(is("getlist")) {
			useractions::getList(userCid, hubUrl, false);
			return;
		} else if(is("ignore") || is("unignore")) {
			useractions::setIgnored(userCid, hubUrl, is("ignore"));
			return;
		} else if(is("lastmessage")) {
			note(ChatLine::Status, tr("Last message occured %1").arg(qs(dcpp::Util::getTimeString(static_cast<time_t>(lastMessageTime), "%c"))));
			return;
		} else if(is("help")) {
			const bool brief = param.compare(QLatin1String("brief"), Qt::CaseInsensitive) == 0;
			note(ChatLine::Status, tr("Keyboard commands:") + QLatin1Char('\n') + (brief
				? ChatCommands::briefCommands() + tr(", /direct, /encrypted, /outbox, /rtf <message>, /getlist, /grant, /close, /favorite, /ignore, /unignore, /log <system, downloads, uploads>, /lastmessage")
				: ChatCommands::descriptiveCommands() + QLatin1Char('\n') + tr("/direct\n/encrypted\n\tStarts a direct encrypted communication channel to avoid spying on your private messages.\n"
					"/rtf <message>\n\tSends a CommonMark ADC RTF0 message only when the active route and recipient support it. Unsupported messages are left unsent. Attachments and inline media must use an ADC magnet URI containing a TTH and exact size, and the matching file must be available in the share exposed to that hub.\n"
					"/outbox\n\tShows the messages that are saved to be sent when the user is back, or the direct channel is open.\n"
					"/getlist\n\tAdds the current user's list to the Download Queue.\n"
					"/grant\n\tGrants the remote user a slot. Once they connect, or if they don't connect in 10 minutes, the granted slot is removed.\n"
					"/favorite\n/fav\n\tAdds the current user to the list of Favorite Users.\n"
					"/ignore\n\tAdds a user matching definition (or modifies an existing one, if possible) to ignore chat messages from the current user.\n"
					"/unignore\n\tAdds a user matching definition (or modifies an existing one, if possible) to stop ignoring chat messages from the current user.\n"
					"/lastmessage\n\tLists the date and time when the last message was sent or received."))
				+ ChatCommands::pluginCommands(brief));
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

void PmWidget::openRichEditor() {
	// Hidden is what the button was made: it is not shown while its tab is behind another one.
	if(rtfButton->isHidden()) {
		return;
	}
	RichTextEditorDialog::editAndSend(this, input, info.hub.isEmpty() ? hubUrl : info.hub, userCid, [this](const QString& text, QString& reason) {
		const auto now = PrivateChats::peer(userCid, hubUrl);
		if(!now.online && !now.direct) {
			reason = tr("User offline: The message cannot be delivered because the user is offline.");
			return false;
		}
		return PrivateChats::sendRich(userCid, hubUrl, text, reason);
	});
}

bool PmWidget::deliverRichText(const QString& text) {
	const auto now = PrivateChats::peer(userCid, hubUrl);
	if(!now.online && !now.direct) {
		note(ChatLine::Error, tr("User offline: The message cannot be delivered because the user is offline."));
		return false;
	}
	QString reason;
	if(!PrivateChats::sendRich(userCid, hubUrl, text, reason)) {
		note(ChatLine::Status, reason);
		return false;
	}
	return true;
}

bool PmWidget::deliverText(const QString& text, bool thirdPerson, bool fromCommand, bool fromWeb) {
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
	note(ChatLine::Error, fromWeb ? tr("A message from the web interface could not be sent or queued.")
		: fromCommand ? tr("The message could not be sent because the active route changed.")
		: tr("The message could not be sent or queued. It is still in the input box."));
	return false;
}

} // namespace nox
