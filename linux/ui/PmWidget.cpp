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
		hubUrl = info.hub;
	}

	// The direct channel: what became of an attempt to open it, and when it closes.
	if(info.direct && !wasDirect) {
		note(ChatLine::Status, tr("A direct encrypted channel is open: the messages do not go through a hub."));
		directAttemptStarted = 0;
	} else if(!info.direct && wasDirect) {
		note(ChatLine::Status, tr("The direct channel is closed: the messages go through the hub again."));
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

void PmWidget::submit(const QString& text) {
	input->setText(text);
	onReturn();
}

void PmWidget::onReturn() {
	const QString line = input->take();
	if(line.isEmpty()) {
		return;
	}
	bool thirdPerson = false;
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
		} else if(is("help")) {
			note(ChatLine::Status, tr("Keyboard commands:") + QLatin1Char('\n') + (param.compare(QLatin1String("brief"), Qt::CaseInsensitive) == 0
				? ChatCommands::briefCommands() : ChatCommands::descriptiveCommands()));
			return;
		} else if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SEND_UNKNOWN_COMMANDS)) {
			text = line;
		} else {
			note(ChatLine::Status, tr("Unknown command: %1").arg(cmd));
			return;
		}
	}

	QString reason;
	if(!PrivateChats::send(userCid, hubUrl, text, thirdPerson, reason)) {
		note(ChatLine::Error, reason);
	}
	// What was sent comes back as any message of the chat does, and is shown then.
}

} // namespace nox
