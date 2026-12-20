/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "ChatView.h"

#include "ChatMarkup.h"
#include "Convert.h"
#include "LinkActions.h"
#include "settings/Icons.h"
#include "theme/Appearance.h"
#include "theme/EmoticonImages.h"

#include <algorithm>
#include <memory>

#include <QContextMenuEvent>
#include <QDateTime>
#include <QFile>
#include <QMenu>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace {

constexpr int maxChatLines = 5000;

QString linkedText(const QString& text) {
	static const QRegularExpression address(
		QStringLiteral("((?:https?|adcs?|nmdcs?|dchub|magnet|dchubs):(?://)?[^\\s<>\"]+)"));
	QString html;
	qsizetype last = 0;
	auto matches = address.globalMatch(text);
	while(matches.hasNext()) {
		const auto match = matches.next();
		html += text.mid(last, match.capturedStart() - last).toHtmlEscaped();
		QString link = match.captured(1);
		// A full stop or bracket at the end belongs to the sentence.
		QString after;
		while(!link.isEmpty() && QStringLiteral(".,;:!?)]}'").contains(link.back())) {
			after.prepend(link.back());
			link.chop(1);
		}
		html += QStringLiteral("<a href=\"") + link.toHtmlEscaped() + QStringLiteral("\">") + link.toHtmlEscaped()
			+ QStringLiteral("</a>") + after.toHtmlEscaped();
		last = match.capturedEnd();
	}
	html += text.mid(last).toHtmlEscaped();
	return html.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

} // namespace

ChatView::ChatView(QWidget* parent) : QTextBrowser(parent), maxLines(maxChatLines) {
	setOpenLinks(false);
	document()->setMaximumBlockCount(maxChatLines);
	setUndoRedoEnabled(false);
	// What was said is drawn again when the look of the chat changes: the colors and fonts are part of what was drawn.
	connect(&Appearance::instance(), &Appearance::changed, this, &ChatView::redraw);
}

MarkupOptions ChatView::markupOptions() const {
	MarkupOptions options;
	options.font = font();
	options.text = palette().color(QPalette::Text);
	options.background = palette().color(QPalette::Base);
	options.hubUrl = ss(hub);
	options.links = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CLICKABLE_CHAT_LINKS);
	// The icons of the program (the system log's levels) come from its own set; a window may offer what else it shows.
	options.icon = [](const std::string& name, int size) {
		return resIcon(name.c_str()).pixmap(size, size).toImage();
	};
	// The emoticons of the package in use, at the size and color depth of the settings.
	options.emoticon = [](const std::string& name, int size) {
		return emoticonImage(name, size, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::EMOTICON_BIT_DEPTH));
	};
	if(imageSource) {
		if(imageSource->emoticon) options.emoticon = imageSource->emoticon;
		if(imageSource->icon) options.icon = imageSource->icon;
		options.media = imageSource->media;
	}
	return options;
}

void ChatView::appendLine(const std::string& markup) {
	history.push_back(markup);
	while(static_cast<int>(history.size()) > maxLines) {
		history.pop_front();
	}
	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	paint(markup);
	if(atEnd) {
		bar->setValue(bar->maximum());
	}
}

void ChatView::paint(const std::string& markup) {
	QTextCursor cursor(document());
	cursor.movePosition(QTextCursor::End);
	if(document()->blockCount() > 1 || !document()->firstBlock().text().isEmpty()) {
		// A new block that has nothing of the format of the last one (its alignment, a table's cell).
		cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
	}
	insertMarkup(cursor, markup, markupOptions());
}

void ChatView::redraw() {
	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	const int position = bar->value();
	const auto kept = history;
	clear();
	document()->clear();
	for(const auto& markup: kept) {
		paint(markup);
	}
	bar->setValue(atEnd ? bar->maximum() : position);
}

void ChatView::clearChat() {
	history.clear();
	clear();
}

void ChatView::setImageSource(std::shared_ptr<ImageSource> source) {
	imageSource = std::move(source);
}

QString ChatView::searchText() const {
	const auto selected = textCursor().selectedText();
	if(!selected.isEmpty()) {
		return selected;
	}
	const auto link = anchorAt(menuPoint);
	if(!link.isEmpty()) {
		return link;
	}
	const auto cursor = cursorForPosition(menuPoint);
	return linkAt(cursor.block().text(), cursor.positionInBlock());
}

QMenu* ChatView::createMenu(const QPoint& at) {
	menuPoint = at;
	if(menuBuilder) {
		return menuBuilder(at);
	}
	auto* menu = createStandardContextMenu();
	if(menu && menuFiller) {
		menuFiller(menu);
	}
	return menu;
}

void ChatView::contextMenuEvent(QContextMenuEvent* event) {
	std::unique_ptr<QMenu> menu(createMenu(event->pos()));
	if(menu) {
		menu->exec(event->globalPos());
	}
}

std::string ChatView::markupOf(const ChatLine& line) {
	// What the core made of a message is what the Windows program shows; the lines the program makes itself are made the
	// way the Windows program makes them: a system message, with its time.
	if(!line.markup.isEmpty() && line.kind != ChatLine::Private) {
		return ss(line.markup);
	}
	std::string tmp;
	const auto text = [&tmp](const QString& value) {
		dcpp::Tagger tags(ss(value));
		dcpp::ChatMessage::format(tags, tmp);
		return tags.merge(tmp);
	};
	const auto stamp = [&tmp, &line](const char* id) {
		if(line.time <= 0) {
			return std::string();
		}
		return "<span id=\"" + std::string(id) + "\">" + dcpp::SimpleXML::escape("[" + dcpp::Util::getShortTimeString(static_cast<time_t>(line.time)) + "]", tmp, false) + "</span> ";
	};
	switch(line.kind) {
	case ChatLine::Message:
	case ChatLine::ThirdPerson: {
		const bool own = line.mine;
		const auto nick = line.kind == ChatLine::Message ? "<" + dcpp::SimpleXML::escape(ss(line.nick), tmp, false) + ">" : "* " + dcpp::SimpleXML::escape(ss(line.nick), tmp, false);
		return "<span id=\"message\" style=\"white-space: pre-wrap;\">" + stamp(own ? "ownTimestamp" : "timestamp") +
			"<span id=\"" + std::string(own ? "ownNick" : "nick") + "\">" + nick + "</span> <span id=\"" + std::string(own ? "ownText" : "text") + "\">" +
			text(line.text) + "</span></span>";
	}
	case ChatLine::Private:
		return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + stamp("timestamp") + "<span id=\"text\">" +
			dcpp::SimpleXML::escape("[" + ss(tr("private message from %1").arg(line.nick)) + "] ", tmp, false) + text(line.text) + "</span></span>";
	case ChatLine::Status:
	case ChatLine::Error:
	default:
		if(!line.link.isEmpty()) {
			return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + stamp("timestamp") + "<a href=\"" +
				dcpp::SimpleXML::escape(ss(line.link), tmp, true) + "\">" + dcpp::SimpleXML::escape(ss(line.text), tmp, false) + "</a></span>";
		}
		return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + stamp("timestamp") + "<span id=\"text\">" +
			text(line.text) + "</span></span>";
	}
}

void ChatView::add(const ChatLine& line) {
	appendLine(markupOf(line));
}

QString ChatView::linked(const QString& text) {
	return linkedText(text);
}

void ChatView::addHtml(const QString& html) {
	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	QTextBrowser::append(html);
	if(atEnd) {
		bar->setValue(bar->maximum());
	}
}

void ChatView::addMarkup(const std::string& markup) {
	appendLine(markup);
}

void ChatView::addLogTail(const QString& path, int lines) {
	if(lines <= 0 || path.isEmpty()) {
		return;
	}
	QFile file(path);
	if(!file.open(QIODevice::ReadOnly)) {
		return;
	}
	// Only the end of a big log is read, as in the Windows program (32 KB).
	constexpr qint64 maxBytes = 32 * 1024;
	if(file.size() > maxBytes) {
		file.seek(file.size() - maxBytes + 1);
	}
	auto text = QString::fromUtf8(file.read(maxBytes));
	auto all = text.split(QRegularExpression(QStringLiteral("\\r?\\n")));
	// The file ends with a line break: the last item is empty.
	if(!all.isEmpty() && all.last().isEmpty()) {
		all.removeLast();
	}
	// As the Windows program does: one block, in the style of the logs.
	std::string tmp, body;
	for(int i = std::max<int>(0, static_cast<int>(all.size()) - lines); i < all.size(); ++i) {
		body += dcpp::SimpleXML::escape(ss(all.at(i)), tmp, false) + "<br/>";
	}
	if(!body.empty()) {
		appendLine("<span id=\"log\" style=\"white-space: pre-wrap;\">" + body + "</span>");
	}
}

void ChatView::setMaxLines(int lines) {
	maxLines = lines;
	document()->setMaximumBlockCount(lines);
	while(static_cast<int>(history.size()) > maxLines) {
		history.pop_front();
	}
}

void ChatView::addNote(ChatLine::Kind kind, const QString& text) {
	ChatLine line;
	line.kind = kind;
	line.text = text;
	line.time = QDateTime::currentSecsSinceEpoch();
	add(line);
}

} // namespace nox
