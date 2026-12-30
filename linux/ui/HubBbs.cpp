/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "HubBbs.h"

#include "ChatMarkup.h"
#include "Convert.h"
#include "HubSession.h"
#include "HubWidget.h"
#include "WorkQueue.h"

#include <QDateTime>
#include <QPointer>
#include <QPushButton>

#include <algorithm>
#include <unordered_set>

#include <dcpp/bbs/BBSManager.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/hub/AdcHub.h>
#include <dcpp/message/RichText.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::BBSManager;

namespace {

dcpp::AdcHub* adcOf(HubWidget* widget) {
	return widget->session() ? dynamic_cast<dcpp::AdcHub*>(widget->session()->coreClient()) : nullptr;
}

QString clean(const std::string& text, size_t limit = 512) {
	return qs(BBSManager::sanitizeDisplayText(text, limit));
}

} // namespace

struct HubBbs::Data {
	/** The posts that /bbs read asked for: they are written in the chat when they arrive. */
	std::unordered_set<std::string> chatReads;
};

/** What the manager says of the boards of this hub: told to the window on its own thread. */
class HubBbs::Listener : public dcpp::BBSManagerListener {
public:
	Listener(HubBbs* owner, HubWidget* widget) : owner(owner), widget(widget), url(ss(widget->url())) {
		BBSManager::getInstance()->addListener(this);
	}
	~Listener() override {
		BBSManager::getInstance()->removeListener(this);
	}

	void on(BoardUpdated, const std::string& hubUrl, const std::string&) noexcept override {
		if(!mine(hubUrl)) {
			return;
		}
		post([this] {
			Q_EMIT widget->activity();
			owner->updateAvailability();
		});
	}
	void on(EntryUpdated, const std::string& hubUrl, const std::string& board, const std::string& tth) noexcept override {
		if(!mine(hubUrl)) {
			return;
		}
		post([this, board, tth] {
			Q_EMIT widget->activity();
			const auto entry = BBSManager::getInstance()->getEntry(url, board, tth);
			const auto document = BBSManager::getInstance()->getDocument(tth);
			auto* adc = adcOf(widget);
			const auto now = static_cast<uint64_t>(time(nullptr));
			// The hub gave the post of this user back: it is published.
			if(entry && document && !entry->withdrawn && adc && adc->getMyIdentity().getUser() &&
				entry->authorId == adc->getMyIdentity().getUser()->getCID().toBase32() &&
				entry->timestamp <= now + 120 && entry->timestamp + 120 >= now)
			{
				widget->note(ChatLine::Status, QObject::tr("BBS post accepted and published: %1").arg(qs(tth)));
			}
		});
	}
	void on(DocumentUpdated, const std::string& hubUrl, const std::string& board, const std::string& tth) noexcept override {
		if(!mine(hubUrl)) {
			return;
		}
		post([this, board, tth] {
			if(owner->data->chatReads.erase(board + '\n' + tth) != 0) {
				owner->showDocument(qs(board), qs(tth));
			}
		});
	}
	void on(Status, const std::string& hubUrl, const std::string& line) noexcept override {
		if(mine(hubUrl)) {
			post([this, line] { widget->note(ChatLine::Status, qs(line)); });
		}
	}
	void on(SupportUpdated, const std::string& hubUrl, bool) noexcept override {
		if(mine(hubUrl)) {
			post([this] { owner->updateAvailability(); });
		}
	}

private:
	bool mine(const std::string& hubUrl) const {
		return dcpp::hubHintsEqual(hubUrl, url);
	}

	template<typename F>
	void post(F&& work) {
		owner->queue->addLine(std::string(), 0, std::forward<F>(work));
	}

	HubBbs* owner;
	HubWidget* widget;
	std::string url;
};

HubBbs::HubBbs(HubWidget* widget) : widget(widget), data(new Data), queue(std::make_unique<WorkQueue>(nullptr)) {
	listener = std::make_unique<Listener>(this, widget);
	updateAvailability();
}

HubBbs::~HubBbs() {
	listener.reset();
}

void HubBbs::updateAvailability() {
	auto* adc = adcOf(widget);
	const bool supported = adc && adc->supportsBBS();
	const bool cached = !BBSManager::getInstance()->getBoards(ss(widget->url())).empty();
	const bool available = supported || cached;
	auto* button = widget->bbsButton();
	button->setVisible(available);
	button->setToolTip(supported ? QObject::tr("Open bulletin boards") : cached ? QObject::tr("Open cached bulletin boards") : QObject::tr("Bulletin boards are unavailable"));
	Q_EMIT widget->bbsChanged();
}

bool HubBbs::canOpen() {
	auto* adc = adcOf(widget);
	if((!adc || !adc->supportsBBS()) && BBSManager::getInstance()->getBoards(ss(widget->url())).empty()) {
		widget->note(ChatLine::Status, QObject::tr("This hub has no available BBS0 boards."));
		return false;
	}
	return true;
}

void HubBbs::command(const QString& parameter) {
	auto* adc = adcOf(widget);
	if(!adc) {
		widget->note(ChatLine::Status, QObject::tr("BBS0 is available only on ADC hubs."));
		return;
	}

	std::string input = ss(parameter);
	dcpp::Util::trim(input);
	const auto takeWord = [](std::string& value) {
		const auto end = value.find_first_of(" \t\r\n");
		std::string word = end == std::string::npos ? value : value.substr(0, end);
		value = end == std::string::npos ? std::string() : value.substr(end + 1);
		dcpp::Util::trim(value);
		return word;
	};
	const auto splitPost = [](const std::string& value, std::string& subject, std::string& body) {
		const auto separator = value.find('|');
		if(separator == std::string::npos) {
			return false;
		}
		subject = value.substr(0, separator);
		body = value.substr(separator + 1);
		dcpp::Util::trim(subject);
		while(!body.empty() && (body.front() == ' ' || body.front() == '\t')) {
			body.erase(body.begin());
		}
		return true;
	};
	const auto status = [this](const QString& text) { widget->note(ChatLine::Status, text); };

	const std::string action = input.empty() ? "list" : takeWord(input);
	if(action == "help") {
		const auto text = QObject::tr("*** BBS0 commands:\n") +
			QStringLiteral("/bbs — list boards\n") +
			QStringLiteral("/bbs <board> — list the board's cached index\n") +
			QStringLiteral("/bbs read <board> <TTH> — fetch and verify a post on demand\n") +
			QStringLiteral("/bbs post <board> <subject> | <body> — start a plain-text thread\n") +
			QStringLiteral("/bbs rtfpost <board> <subject> | <body> — start an RTF0 thread\n") +
			QStringLiteral("/bbs reply <board> <parent-TTH> <subject> | <body> — reply\n") +
			QStringLiteral("/bbs rtfreply <board> <parent-TTH> <subject> | <body> — rich-text reply\n") +
			QStringLiteral("/bbs withdraw <board> <TTH> — withdraw an indexed post\n") +
			QStringLiteral("/bbs subscribe <board> [timestamp] — replace the subscription cursor\n") +
			QStringLiteral("/bbs leave <board> — cancel the live subscription");
		widget->addDocument(text, qs(plainMarkup(ss(text))), QDateTime::currentSecsSinceEpoch());
		return;
	}
	if(action == "list") {
		showBoards();
		return;
	}

	const bool knownAction = action == "read" || action == "post" || action == "rtfpost" || action == "reply" || action == "rtfreply" ||
		action == "withdraw" || action == "subscribe" || action == "leave" || action == "entry";
	if(!knownAction) {
		showBoard(qs(action));
		return;
	}
	if(!adc->supportsBBS()) {
		status(QObject::tr("This connection has not negotiated BBS0. Cached indexes remain available with /bbs <board>."));
		return;
	}

	std::string error;
	if(action == "read") {
		const auto board = takeWord(input);
		const auto tth = takeWord(input);
		if(board.empty() || tth.empty()) {
			status(QObject::tr("Usage: /bbs read <board> <TTH>"));
			return;
		}
		if(adc->fetchBBS(board, tth, error)) {
			data->chatReads.insert(board + '\n' + tth);
			status(QObject::tr("Looking for the post by exact TTH. Reading may be visible to peers that serve it."));
		}
	} else if(action == "entry") {
		const auto board = takeWord(input);
		const auto tth = takeWord(input);
		if(board.empty() || tth.empty()) {
			status(QObject::tr("Usage: /bbs entry <board> <TTH>"));
			return;
		}
		adc->requestBBSEntry(board, tth, error);
	} else if(action == "post" || action == "rtfpost") {
		const auto board = takeWord(input);
		std::string subject, body;
		if(board.empty() || !splitPost(input, subject, body) || subject.empty()) {
			status(QObject::tr("Usage: /bbs post <board> <subject> | <body>"));
			return;
		}
		if(adc->postBBS(board, std::string(), subject, body, action == "rtfpost", error)) {
			status(QObject::tr("BBS post submitted; it is not published until the hub returns its IBBL entry."));
			if(body.find("magnet:?") != std::string::npos) {
				status(QObject::tr("BBS attachments may be requested long after their original source leaves."));
			}
		}
	} else if(action == "reply" || action == "rtfreply") {
		const auto board = takeWord(input);
		const auto parent = takeWord(input);
		std::string subject, body;
		if(board.empty() || parent.empty() || !splitPost(input, subject, body)) {
			status(QObject::tr("Usage: /bbs reply <board> <parent-TTH> <subject> | <body>"));
			return;
		}
		if(adc->postBBS(board, parent, subject, body, action == "rtfreply", error)) {
			status(QObject::tr("BBS reply submitted; it is not published until the hub returns its IBBL entry."));
			if(body.find("magnet:?") != std::string::npos) {
				status(QObject::tr("BBS attachments may be requested long after their original source leaves."));
			}
		}
	} else if(action == "withdraw") {
		const auto board = takeWord(input);
		const auto tth = takeWord(input);
		if(board.empty() || tth.empty()) {
			status(QObject::tr("Usage: /bbs withdraw <board> <TTH>"));
			return;
		}
		if(adc->withdrawBBS(board, tth, error)) {
			status(QObject::tr("Withdrawal requested. Existing peer copies cannot be deleted."));
		}
	} else if(action == "subscribe") {
		const auto board = takeWord(input);
		const auto timestampText = takeWord(input);
		uint64_t timestamp = 0;
		if(!timestampText.empty()) {
			if(!std::all_of(timestampText.begin(), timestampText.end(), [](char ch) { return ch >= '0' && ch <= '9'; })) {
				status(QObject::tr("The BBS subscription timestamp must be a non-negative integer."));
				return;
			}
			timestamp = static_cast<uint64_t>(dcpp::Util::toInt64(timestampText));
		}
		adc->subscribeBBS(board, timestamp, error);
	} else if(action == "leave") {
		adc->unsubscribeBBS(takeWord(input), error);
	}

	if(!error.empty()) {
		status(qs(error));
	}
}

void HubBbs::showBoards() {
	const auto boards = BBSManager::getInstance()->getBoards(ss(widget->url()));
	if(boards.empty()) {
		widget->note(ChatLine::Status, QObject::tr("No cached BBS0 boards are available for this hub."));
		return;
	}
	QString output = QObject::tr("*** Bulletin boards:");
	for(const auto& board : boards) {
		output += QStringLiteral("\n") + qs(board.name) + QStringLiteral(" — ") + clean(board.title.empty() ? board.name : board.title);
		output += board.subscribed ? QObject::tr(" [subscribed]") : QObject::tr(" [not subscribed]");
		if(board.gap) {
			output += QObject::tr(" [history gap]");
		}
		if(board.postCount >= 0) {
			output += QObject::tr(" — %1 posts").arg(board.postCount);
		}
	}
	output += QObject::tr("\nUse /bbs <board> to list its cached index or /bbs help for commands.");
	widget->addDocument(output, qs(plainMarkup(ss(output))), QDateTime::currentSecsSinceEpoch());
}

void HubBbs::showBoard(const QString& name) {
	const auto url = ss(widget->url());
	const auto board = BBSManager::getInstance()->getBoard(url, ss(name));
	if(!board) {
		widget->note(ChatLine::Status, QObject::tr("No such cached BBS board."));
		return;
	}
	const auto entries = BBSManager::getInstance()->getEntries(url, ss(name));
	QString output = QStringLiteral("*** ") + clean(board->title.empty() ? board->name : board->title);
	if(!board->description.empty()) {
		output += QStringLiteral(" — ") + clean(board->description, 1024);
	}
	if(entries.empty()) {
		output += QObject::tr("\nNo posts are cached in this board's index.");
		widget->addDocument(output, qs(plainMarkup(ss(output))), QDateTime::currentSecsSinceEpoch());
		return;
	}

	const size_t first = entries.size() > 50 ? entries.size() - 50 : 0;
	for(size_t i = first; i < entries.size(); ++i) {
		const auto& entry = entries[i];
		const auto document = BBSManager::getInstance()->getDocument(entry.tth);
		const auto subject = BBSManager::sanitizeDisplayText(document ? document->subject : entry.subject);
		const auto nick = clean(entry.nick.empty() ? entry.authorId : entry.nick, 128);
		output += QStringLiteral("\n") + (entry.parent.empty() ? QStringLiteral("• ") : QStringLiteral("↳ ")) + (subject.empty() ? QObject::tr("(no subject)") : qs(subject));
		output += QStringLiteral(" — ") + nick + QStringLiteral(" — ") + qs(entry.tth);
		if(!document) {
			output += QObject::tr(" [unverified metadata]");
		}
	}
	if(first != 0) {
		output += QObject::tr("\n(%1 older entries omitted from this view)").arg(first);
	}
	output += QObject::tr("\nUse /bbs read <board> <TTH> to fetch and verify a post.");
	widget->addDocument(output, qs(plainMarkup(ss(output))), QDateTime::currentSecsSinceEpoch());
}

void HubBbs::showDocument(const QString& boardName, const QString& tthText) {
	const auto url = ss(widget->url());
	const auto board = ss(boardName);
	const auto tth = ss(tthText);
	const auto entry = BBSManager::getInstance()->getEntry(url, board, tth);
	const auto document = BBSManager::getInstance()->getDocument(tth);
	if(!entry || !document || entry->withdrawn) {
		return;
	}

	const auto subject = BBSManager::sanitizeDisplayText(document->subject.empty() ? entry->subject : document->subject);
	const auto nick = BBSManager::sanitizeDisplayText(entry->nick.empty() ? entry->authorId : entry->nick, 128);
	std::string attribution = nick + " [hub CID " + entry->authorId + "]";
	if(document->authorId != entry->authorId) {
		attribution += " — document claims CID " + document->authorId;
	} else {
		attribution += " — document claim matches the hub submitter CID";
	}

	std::string indexedTime = "unknown time";
	const auto now = static_cast<uint64_t>(time(nullptr));
	if(entry->timestamp <= now + 24 * 60 * 60) {
		indexedTime = dcpp::Util::formatTime("%Y-%m-%d %H:%M:%S", static_cast<time_t>(entry->timestamp));
	} else {
		indexedTime = "unknown time (implausible hub timestamp)";
	}

	std::string tmp;
	std::string boardHtml = board;
	dcpp::SimpleXML::escape(boardHtml, false);
	std::string subjectHtml = subject;
	dcpp::SimpleXML::escape(subjectHtml, false);
	std::string attributionHtml = indexedTime + " — " + attribution;
	dcpp::SimpleXML::escape(attributionHtml, false);
	std::string html = "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\"><b>[BBS " + boardHtml + "] " + subjectHtml +
		"</b><br/>" + attributionHtml + "<br/><br/>";
	auto* settings = dcpp::SettingsManager::getInstance();
	if(document->richText == 1 && settings->get(dcpp::SettingsManager::ENABLE_RICH_TEXT)) {
		const auto rich = dcpp::RichText::parse(document->body, static_cast<size_t>(std::max(1, settings->get(dcpp::SettingsManager::CHAT_LINK_MAX_LENGTH))));
		html += rich.valid ? rich.html : dcpp::SimpleXML::escape(document->body, tmp, false);
	} else {
		html += dcpp::SimpleXML::escape(document->body, tmp, false);
	}
	html += "</span>";

	const auto plain = QStringLiteral("[BBS ") + boardName + QStringLiteral("] ") + qs(subject) + QStringLiteral("\n") +
		qs(indexedTime + " — " + attribution) + QStringLiteral("\n\n") + qs(document->body);
	widget->addDocument(plain, qs(html), static_cast<qint64>(entry->timestamp));
}

} // namespace nox
