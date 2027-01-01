/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Smoke.h"

#include "Clipboard.h"
#include "HubWidget.h"
#include "Language.h"
#include "MainWindow.h"
#include "ChatDrops.h"
#include "ChatInput.h"
#include "ChatView.h"
#include "PmWidget.h"
#include "StatusRow.h"
#include "RichTextEditorDialog.h"
#include "UserActions.h"
#include "UserModel.h"
#include "frames/FileListFrame.h"

#include <dcpp/settings/SettingsManager.h>

#include <cstdio>
#include <memory>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextBlock>
#include <QTextDocument>
#include <QTreeView>
#include <QUrl>

namespace nox {

Smoke::Smoke(MainWindow* window, const SmokeOptions& options, QObject* parent) :
	QObject(parent), window(window), options(options)
{
	timer.setInterval(100);
	connect(&timer, &QTimer::timeout, this, &Smoke::poll);
}

void Smoke::start() {
	clock.start();
	// A message that opens a chat is read at once when the chat comes to the front; the steps look at an unread one.
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::POPUNDER_PM, true);
	hub = window->openHub(options.hub);
	timer.start();
}

void Smoke::poll() {
	if(finishing || rtfBusy) {
		return;
	}
	if(!hub) {
		finish(false, QStringLiteral("the hub could not be opened"));
		return;
	}
	if(clock.elapsed() > options.timeoutSeconds * 1000LL) {
		finish(false, QStringLiteral("timed out: state %1, %2 users, %3 private chats, step %4").arg(hub->session()->state())
			.arg(hub->users()->userCount()).arg(window->privateChats().size()).arg(step));
		return;
	}
	// The conditions to start; once the steps run, the other side may leave without that being a failure.
	if(!started && (hub->session()->state() != HubSession::Connected || hub->users()->userCount() < options.minUsers)) {
		return;
	}
	started = true;
	if(!options.say.isEmpty() && !said) {
		said = true;
		hub->submit(options.say);
		return;
	}
	if(!options.say.isEmpty() && !hub->chatText().contains(options.say)) {
		return;
	}

	// The private chat steps, in order; each waits for what it needs, and the next starts when it is done.
	PmWidget* chat = window->privateChats().isEmpty() ? nullptr : window->privateChats().first();
	if(step == 0) {
		// Opening the chat with a user of the hub, as the menu does.
		if(!options.peer.isEmpty() && !chat) {
			const auto* user = hub->users()->findByNick(options.peer);
			if(!user) {
				return;
			}
			chat = window->openPrivate(user->cid, hub->url(), user->nick);
		}
		const bool wantsChat = !options.peer.isEmpty() || !options.menuNick.isEmpty() || options.direct || !options.pm.isEmpty()
			|| !options.expect.isEmpty() || !options.reply.isEmpty() || !options.type.isEmpty();
		if(wantsChat && !chat) {
			return;
		}
		// A chat that is to be answered or typed in is looked at, as a user would: that is when the other client is
		// told that its messages were seen and that this user is typing.
		if(chat && (options.direct || !options.reply.isEmpty() || !options.type.isEmpty())) {
			window->showPage(chat);
		}
		step = 1;
	}
	if(step == 1) {
		if(!options.menuNick.isEmpty()) {
			checkMenu();
		}
		step = 2;
		return;
	}
	if(step == 2) {
		if(options.direct) {
			if(!directAsked) {
				directAsked = true;
				chat->openDirect();
				return;
			}
			if(!chat->peer().direct) {
				return;
			}
		}
		step = 3;
	}
	if(step == 3) {
		if(!options.pm.isEmpty()) {
			if(!pmSaid) {
				pmSaid = true;
				chat->submit(options.pm);
				return;
			}
			if(!chat->chatText().contains(options.pm)) {
				return;
			}
		}
		step = 4;
	}
	if(step == 4) {
		if(!options.expect.isEmpty() && !chat->chatText().contains(options.expect)) {
			return;
		}
		step = 5;
	}
	if(step == 5) {
		if(!options.reply.isEmpty()) {
			if(!replied) {
				replied = true;
				chat->submit(options.reply);
				return;
			}
			if(!chat->chatText().contains(options.reply)) {
				return;
			}
		}
		step = 6;
	}
	if(step == 6) {
		// Typing, without sending: the other client is told over a direct channel.
		if(!options.type.isEmpty() && !typed) {
			typed = true;
			chat->typeText(options.type);
			return;
		}
		if(!options.rtf.isEmpty() && !pollRtf(chat)) {
			return;
		}
		if(!options.listNick.isEmpty() && !pollList()) {
			return;
		}
		if(!options.drop.isEmpty() && !pollDrop(chat)) {
			return;
		}
		if(!options.picture.isEmpty() && !pollPicture(chat)) {
			return;
		}
		step = 7;
		lingerFrom = clock.elapsed();
	}
	// What was sent last may still be on its way when the program ends; the other side may need it.
	if(clock.elapsed() - lingerFrom < options.lingerSeconds * 1000LL) {
		return;
	}
	finish(true, QString());
}

bool Smoke::pollRtf(PmWidget* chat) {
	const bool inChat = !options.peer.isEmpty();
	if(inChat && !chat) {
		return false;
	}
	QPushButton* button = inChat ? chat->richTextButton() : hub->richTextButton();
	ChatInput* input = inChat ? chat->inputBox() : hub->inputBox();
	if(rtfStage == 0) {
		// The button is there once the hub (or the user) is known to take RTF0.
		if(button->isHidden()) {
			return false;
		}
		rtfReport[QStringLiteral("button")] = true;
		rtfReport[QStringLiteral("buttonText")] = button->text();
		input->setText(QStringLiteral("/rtf draft kept"));
		rtfStage = 1;
		rtfBusy = true;
		QTimer::singleShot(100, this, &Smoke::driveRichEditor);
		button->click();
		rtfBusy = false;
		rtfReport[QStringLiteral("inputAfter")] = input->text();
		return false;
	}
	// What the editor sent comes back through the hub, as the chat shows it (the Markdown is made into the formatting).
	const auto& shown = inChat ? chat->chatText() : hub->chatText();
	return shown.contains(QStringLiteral("rtfbold"));
}

bool Smoke::pollDrop(PmWidget* chat) {
	const bool inChat = !options.peer.isEmpty();
	if(inChat && !chat) {
		return false;
	}
	ChatInput* input = inChat ? chat->inputBox() : hub->inputBox();
	if(dropStage == 0) {
		if((inChat ? chat->chatDrops() : hub->chatDrops())->dropFiles({ options.drop })) {
			dropStage = 1;
		}
		return false;
	}
	if(dropStage == 1) {
		// The link is in the box once the share has the hash of the file.
		const auto text = input->text();
		if(!text.contains(QStringLiteral("magnet:?"))) {
			return false;
		}
		dropStage = 2;
		pictureReport[QStringLiteral("sent")] = text;
		input->clear();
		if(inChat) {
			chat->submit(text);
		} else {
			hub->submit(text);
		}
	}
	return true;
}

bool Smoke::pollPicture(PmWidget* chat) {
	const bool inChat = options.picture == QStringLiteral("private");
	if(inChat && !chat) {
		return false;
	}
	// A chat that is not in front draws what is new when it gets there.
	if(inChat && !chat->isVisible()) {
		window->showPage(chat);
	}
	auto* view = inChat ? chat->chatView() : hub->chatView();
	QString image;
	for(auto block = view->document()->begin(); block.isValid(); block = block.next()) {
		for(auto i = block.begin(); !i.atEnd(); ++i) {
			const auto format = i.fragment().charFormat();
			if(format.isImageFormat() && format.toImageFormat().name().startsWith(QStringLiteral("nox-media:"))) {
				image = format.toImageFormat().name();
			} else if(!pictureAsked && ChatView::isPictureOffer(QUrl(format.anchorHref()))) {
				pictureAsked = true;
				pictureReport[QStringLiteral("offer")] = i.fragment().text();
				pictureReport[QStringLiteral("before")] = QJsonArray::fromStringList(view->toPlainText().split(QLatin1Char('\n')));
				Q_EMIT view->anchorClicked(QUrl(format.anchorHref()));
				return false;
			}
		}
	}
	if(image.isEmpty()) {
		return false;
	}
	const auto size = view->document()->resource(QTextDocument::ImageResource, QUrl(image)).value<QImage>().size();
	pictureReport[QStringLiteral("size")] = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
	pictureReport[QStringLiteral("after")] = QJsonArray::fromStringList(view->toPlainText().split(QLatin1Char('\n')));
	return true;
}

void Smoke::driveRichEditor() {
	auto* dialog = qobject_cast<RichTextEditorDialog*>(QApplication::activeModalWidget());
	if(!dialog) {
		if(++rtfTries < 50) {
			QTimer::singleShot(100, this, &Smoke::driveRichEditor);
		}
		return;
	}
	rtfReport[QStringLiteral("editor")] = true;
	rtfReport[QStringLiteral("initialText")] = dialog->sourceEdit()->toPlainText();
	rtfReport[QStringLiteral("sendCaption")] = dialog->useButton()->text();
	dialog->sourceEdit()->setPlainText(options.rtf);
	rtfReport[QStringLiteral("ready")] = dialog->isReady();
	rtfReport[QStringLiteral("validation")] = dialog->validationLabel()->text();
	dialog->useText();
	rtfReport[QStringLiteral("accepted")] = dialog->result() == QDialog::Accepted;
	if(dialog->result() != QDialog::Accepted) {
		rtfReport[QStringLiteral("afterSend")] = dialog->validationLabel()->text();
		dialog->reject();
	}
}

bool Smoke::pollList() {
	const auto* user = hub->users()->findByNick(options.listNick);
	if(!user) {
		return false;
	}
	if(listStage == 0) {
		listCid = user->cid;
		useractions::getList(user->cid, hub->url(), options.listBrowse);
		listStage = 1;
		return false;
	}
	auto* frame = window->fileListOf(listCid);
	if(!frame || !frame->isLoaded()) {
		return false;
	}
	if(listStage == 1) {
		listReport[QStringLiteral("title")] = frame->title();
		listReport[QStringLiteral("names")] = QJsonArray::fromStringList(frame->names());
		listReport[QStringLiteral("totalFiles")] = frame->statusText(2);
		listReport[QStringLiteral("message")] = frame->statusText(0);
		listReport[QStringLiteral("partial")] = options.listBrowse;
		listPicks = options.listPick.isEmpty() ? QStringList() : options.listPick.split(QLatin1Char('|'));
		listStage = 2;
	}
	if(listStage == 2) {
		// The folders, one after the other; one that was not there yet is asked for, and comes in a partial list.
		if(listPicked < listPicks.size()) {
			const auto pick = listPicks.at(listPicked);
			if(!listAsked) {
				listBefore = frame->names();
				if(!frame->selectDir(pick)) {
					listReport[QStringLiteral("pickMissing")] = pick;
					return true;
				}
				listAsked = true;
				return false;
			}
			if(frame->currentDir() != pick || frame->names().isEmpty() || frame->names() == listBefore) {
				return false;
			}
			listReport[QStringLiteral("pickNames")] = QJsonArray::fromStringList(frame->names());
			listReport[QStringLiteral("pickMessage")] = frame->statusText(0);
			listAsked = false;
			if(++listPicked < listPicks.size()) {
				return false;
			}
		}
		listStage = 3;
	}
	if(listStage == 3) {
		if(options.listGet.isEmpty()) {
			return true;
		}
		auto* view = frame->filesView();
		QModelIndex row;
		for(int i = 0; i < view->model()->rowCount(); ++i) {
			if(view->model()->index(i, 0).data().toString() == options.listGet) {
				row = view->model()->index(i, 0);
			}
		}
		listReport[QStringLiteral("getFound")] = row.isValid();
		if(!row.isValid()) {
			return true;
		}
		view->selectionModel()->clearSelection();
		view->selectionModel()->select(row, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		view->selectionModel()->setCurrentIndex(row, QItemSelectionModel::NoUpdate);
		frame->downloadChosen(options.listTo);
		listStage = 4;
		return false;
	}
	// The file is there when the core has moved it to its place, whole.
	const QFileInfo file(options.listTo + QLatin1Char('/') + options.listGet);
	if(!file.exists() || (options.listSize >= 0 && file.size() != options.listSize)) {
		return false;
	}
	listReport[QStringLiteral("gotSize")] = file.size();
	return true;
}

void Smoke::checkMenu() {
	const auto plain = [](QString text) { return text.remove(QLatin1Char('&')); };
	const auto find = [&plain](QMenu* menu, const QString& start) -> QAction* {
		for(auto* action: menu->actions()) {
			if(plain(action->text()).startsWith(start)) {
				return action;
			}
		}
		return nullptr;
	};
	const auto labels = [&plain](QMenu* menu) {
		QJsonArray list;
		for(auto* action: menu->actions()) {
			if(!action->isSeparator()) {
				list.append(plain(action->text()) + (action->isEnabled() ? QString() : QStringLiteral(" (off)")));
			}
		}
		return list;
	};

	// The message that opened the chat has not been looked at.
	menuReport[QStringLiteral("unreadBefore")] = window->privateChats().first()->unread();
	std::unique_ptr<QMenu> menu(hub->userMenuFor({ options.menuNick }));
	menuReport[QStringLiteral("actions")] = labels(menu.get());
	if(!options.extraShotPrefix.isEmpty()) {
		menu->adjustSize();
		menu->grab().save(options.extraShotPrefix + QStringLiteral("-menu.png"));
	}
	if(auto* copy = find(menu.get(), QStringLiteral("Copy")); copy && copy->menu()) {
		menuReport[QStringLiteral("copy")] = labels(copy->menu());
		if(auto* nick = find(copy->menu(), QStringLiteral("Nick"))) {
			menuReport[QStringLiteral("clipboard")] = copiedBy([nick] { nick->trigger(); });
		}
	}

	// What can be done and undone: the label says which one it is next. Each is done and undone, so that the
	// profile is as it was.
	const auto toggle = [&](const QString& key, const QString& doText, const QString& undoText) {
		QJsonArray seen;
		for(const auto& wanted: { doText, undoText }) {
			std::unique_ptr<QMenu> each(hub->userMenuFor({ options.menuNick }));
			auto* action = find(each.get(), wanted);
			if(!action) {
				seen.append(QStringLiteral("(missing: %1)").arg(wanted));
				break;
			}
			seen.append(plain(action->text()) + (action->isEnabled() ? QString() : QStringLiteral(" (off)")));
			action->trigger();
		}
		menuReport[key] = seen;
	};
	toggle(QStringLiteral("favorite"), QStringLiteral("Add To Favorites"), QStringLiteral("Remove From Favorites"));
	toggle(QStringLiteral("ignore"), QStringLiteral("Ignore chat"), QStringLiteral("Un-ignore chat"));

	// Sending a private message from the menu shows the chat that is open, not a second one.
	if(auto* send = find(menu.get(), QStringLiteral("Send private message"))) {
		send->trigger();
	}
	if(auto* grant = find(menu.get(), QStringLiteral("Grant extra slot"))) {
		grant->trigger();
		menuReport[QStringLiteral("grantEnabled")] = grant->isEnabled();
	}
}

void Smoke::finish(bool ok, const QString& why) {
	finishing = true;
	timer.stop();

	// Let the windows settle (column widths, scroll position) before the picture is taken.
	QTimer::singleShot(300, this, [this, ok, why] {
		QJsonObject report;
		report[QStringLiteral("ok")] = ok;
		report[QStringLiteral("why")] = why;
		report[QStringLiteral("platform")] = QGuiApplication::platformName();
		report[QStringLiteral("qt")] = QString::fromLatin1(qVersion());
		report[QStringLiteral("language")] = currentLanguage();
		report[QStringLiteral("rightToLeft")] = QGuiApplication::isRightToLeft();
		// Texts that the older Windows program has with something else around the words.
		QJsonArray texts;
		for(const auto* text: { "&Settings...", "Shared: %1" }) {
			texts.append(QCoreApplication::translate("Smoke", text));
		}
		report[QStringLiteral("texts")] = texts;
		QJsonArray menus;
		for(auto* each: window->menuBar()->actions()) {
			menus.append(each->text());
		}
		report[QStringLiteral("menuBar")] = menus;
		QJsonArray open;
		for(auto* each: window->hubs()) {
			open.append(each->url());
		}
		report[QStringLiteral("hubs")] = open;
		if(hub) {
			report[QStringLiteral("hubName")] = hub->title();
			report[QStringLiteral("rtfButtonVisible")] = !hub->richTextButton()->isHidden();
			report[QStringLiteral("state")] = static_cast<int>(hub->session()->state());
			report[QStringLiteral("summary")] = hub->summary();
			report[QStringLiteral("status")] = QJsonArray::fromStringList(hub->statusBarRow()->message()->history());
			report[QStringLiteral("encryption")] = hub->session()->encryption();
			report[QStringLiteral("myNick")] = hub->session()->myNick();
			QJsonArray users;
			for(int row = 0; row < hub->users()->rowCount(); ++row) {
				QJsonObject user;
				user[QStringLiteral("nick")] = hub->users()->index(row, UserModel::Nick).data().toString();
				user[QStringLiteral("shared")] = hub->users()->index(row, UserModel::Shared).data(UserModel::SortRole).toLongLong();
				user[QStringLiteral("tag")] = hub->users()->index(row, UserModel::Tag).data().toString();
				users.append(user);
			}
			report[QStringLiteral("users")] = users;
			QJsonArray listed;
			for(int row = 0; row < hub->listedUsers()->rowCount(); ++row) {
				listed.append(hub->listedUsers()->index(row, UserModel::Nick).data().toString());
			}
			report[QStringLiteral("listedUsers")] = listed;
			report[QStringLiteral("userCount")] = hub->users()->userCount();
			QJsonArray chat;
			for(const auto& line: hub->chatText().split(QLatin1Char('\n'))) {
				chat.append(line);
			}
			report[QStringLiteral("chat")] = chat;
		}
		QJsonArray chats;
		for(auto* each: window->privateChats()) {
			QJsonObject chat;
			chat[QStringLiteral("cid")] = each->cid();
			chat[QStringLiteral("nick")] = each->nick();
			chat[QStringLiteral("hub")] = each->hub();
			chat[QStringLiteral("online")] = each->peer().online;
			chat[QStringLiteral("unread")] = each->unread();
			chat[QStringLiteral("direct")] = each->peer().direct;
			chat[QStringLiteral("directMessages")] = each->directMessages();
			chat[QStringLiteral("typingEvents")] = each->typingEvents();
			chat[QStringLiteral("seenEvents")] = each->seenEvents();
			chat[QStringLiteral("summary")] = each->summary();
			chat[QStringLiteral("rtfButtonVisible")] = !each->richTextButton()->isHidden();
			chat[QStringLiteral("chat")] = QJsonArray::fromStringList(each->chatText().split(QLatin1Char('\n')));
			chats.append(chat);
		}
		report[QStringLiteral("privateChats")] = chats;
		report[QStringLiteral("windows")] = QJsonArray::fromStringList(window->windowSummary());
		report[QStringLiteral("balloons")] = QJsonArray::fromStringList(window->balloons());
		report[QStringLiteral("hubsText")] = window->hubsText();
		report[QStringLiteral("menu")] = menuReport;
		report[QStringLiteral("rtf")] = rtfReport;
		report[QStringLiteral("picture")] = pictureReport;
		report[QStringLiteral("fileList")] = listReport;
		report[QStringLiteral("log")] = QJsonArray::fromStringList(window->logText().split(QLatin1Char('\n')));

		if(!options.shotPath.isEmpty()) {
			report[QStringLiteral("screenshot")] = window->grab().save(options.shotPath);
		}
		if(!options.extraShotPrefix.isEmpty() && !window->privateChats().isEmpty()) {
			window->showPage(window->privateChats().first());
			QApplication::processEvents();
			window->grab().save(options.extraShotPrefix + QStringLiteral("-pm.png"));
		}
		if(!options.extraShotPrefix.isEmpty() && !window->frames().isEmpty()) {
			// the last window of the frames kind that --smoke-windows opened
			window->showPage(window->frames().last());
			QApplication::processEvents();
			window->grab().save(options.extraShotPrefix + QStringLiteral("-frame.png"));
		}
		const auto json = QJsonDocument(report).toJson(QJsonDocument::Indented);
		if(!options.reportPath.isEmpty()) {
			QFile file(options.reportPath);
			if(file.open(QIODevice::WriteOnly)) {
				file.write(json);
			}
		}
		std::fwrite(json.constData(), 1, static_cast<size_t>(json.size()), stdout);
		std::fflush(stdout);

		// Through the window, so that it closes as the user's click would (the hubs are remembered), without asking.
		window->closeNow();
		QApplication::exit(ok ? 0 : 1);
	});
}

} // namespace nox
