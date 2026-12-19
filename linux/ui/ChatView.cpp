/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ChatView.h"

#include "LinkActions.h"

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

namespace nox {

namespace {

constexpr int maxChatLines = 5000;

QString timeText(const ChatLine& line) {
	if(line.time <= 0) {
		return QString();
	}
	return QDateTime::fromSecsSinceEpoch(line.time).toString(QStringLiteral("[HH:mm:ss] "));
}

/** The text as HTML, with the addresses that the program can open made into links. */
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

ChatView::ChatView(QWidget* parent) : QTextBrowser(parent) {
	setOpenLinks(false);
	document()->setMaximumBlockCount(maxChatLines);
	setUndoRedoEnabled(false);
}

QString ChatView::searchText() const {
	const auto selected = textCursor().selectedText();
	if(!selected.isEmpty()) {
		return selected;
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

void ChatView::add(const ChatLine& line) {
	const QString stamp = QStringLiteral("<span style=\"color:gray\">") + timeText(line).toHtmlEscaped() + QStringLiteral("</span>");
	QString html;
	switch(line.kind) {
	case ChatLine::Message: {
		const auto color = line.mine ? palette().color(QPalette::Link).name() : palette().color(QPalette::Text).name();
		html = stamp + QStringLiteral("<b style=\"color:") + color + QStringLiteral("\">&lt;") + line.nick.toHtmlEscaped()
			+ QStringLiteral("&gt;</b> ") + linked(line.text);
		break;
	}
	case ChatLine::ThirdPerson:
		html = stamp + QStringLiteral("<i>* ") + line.nick.toHtmlEscaped() + QLatin1Char(' ') + linked(line.text)
			+ QStringLiteral("</i>");
		break;
	case ChatLine::Private:
		html = stamp + QStringLiteral("<span style=\"color:#b36bd6\">[") + tr("private message from %1").arg(line.nick).toHtmlEscaped()
			+ QStringLiteral("] ") + linked(line.text) + QStringLiteral("</span>");
		break;
	case ChatLine::Status:
		if(!line.link.isEmpty()) {
			html = stamp + QStringLiteral("*** <a href=\"") + line.link.toHtmlEscaped() + QStringLiteral("\">") + line.text.toHtmlEscaped() + QStringLiteral("</a>");
		} else {
			html = stamp + QStringLiteral("<i style=\"color:gray\">*** ") + linked(line.text) + QStringLiteral("</i>");
		}
		break;
	case ChatLine::Error:
		html = stamp + QStringLiteral("<span style=\"color:#d9534f\">*** ") + linked(line.text) + QStringLiteral("</span>");
		break;
	}

	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	append(html);
	if(atEnd) {
		bar->setValue(bar->maximum());
	}
}

QString ChatView::linked(const QString& text) {
	return linkedText(text);
}

void ChatView::addHtml(const QString& html) {
	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	append(html);
	if(atEnd) {
		bar->setValue(bar->maximum());
	}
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
	for(int i = std::max<int>(0, static_cast<int>(all.size()) - lines); i < all.size(); ++i) {
		addHtml(QStringLiteral("<span style=\"white-space:pre-wrap\">") + all.at(i).toHtmlEscaped() + QStringLiteral("</span>"));
	}
}

void ChatView::setMaxLines(int lines) {
	document()->setMaximumBlockCount(lines);
}

void ChatView::addNote(ChatLine::Kind kind, const QString& text) {
	ChatLine line;
	line.kind = kind;
	line.text = text;
	line.time = QDateTime::currentSecsSinceEpoch();
	add(line);
}

} // namespace nox
