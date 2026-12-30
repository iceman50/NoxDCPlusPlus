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
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "theme/Appearance.h"
#include "theme/EmoticonImages.h"

#include <algorithm>
#include <memory>

#include <QClipboard>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QFile>
#include <QAbstractTextDocumentLayout>
#include <QGuiApplication>
#include <QMenu>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QScrollBar>
#include <QShowEvent>
#include <QTimer>
#include <QUrl>
#include <QWheelEvent>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/plugins/PluginManager.h>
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
	// ... and when the text is made larger or smaller. The wheel gives many steps in a row: the drawing waits until it rests.
	redrawTimer = new QTimer(this);
	redrawTimer->setSingleShot(true);
	redrawTimer->setInterval(60);
	connect(redrawTimer, &QTimer::timeout, this, &ChatView::redraw);
	connect(&Appearance::instance(), &Appearance::chatZoomChanged, this, &ChatView::zoomChanged);
}

void ChatView::zoomBy(int steps) {
	auto& appearance = Appearance::instance();
	appearance.setChatZoom(appearance.chatZoom() + steps * Appearance::chatZoomStep);
}

void ChatView::resetZoom() {
	Appearance::instance().setChatZoom(100);
}

void ChatView::zoomChanged() {
	needsRedraw = true;
	if(isVisible()) {
		redrawTimer->start();
	}
}

void ChatView::showEvent(QShowEvent* event) {
	QTextBrowser::showEvent(event);
	if(needsRedraw) {
		redrawTimer->start();
	}
}

void ChatView::wheelEvent(QWheelEvent* event) {
	if(!(event->modifiers() & Qt::ControlModifier)) {
		QTextBrowser::wheelEvent(event);
		return;
	}
	// A turn of 120 is one notch of the wheel: one step of the zoom.
	wheelRemainder += event->angleDelta().y();
	const int steps = wheelRemainder / 120;
	wheelRemainder -= steps * 120;
	if(steps != 0) {
		zoomBy(steps);
	}
	event->accept();
}

void ChatView::keyPressEvent(QKeyEvent* event) {
	if((event->modifiers() & Qt::ControlModifier) && !(event->modifiers() & (Qt::AltModifier | Qt::MetaModifier))) {
		if(event->key() == Qt::Key_Plus || event->key() == Qt::Key_Equal) {
			zoomBy(1);
			event->accept();
			return;
		}
		if(event->key() == Qt::Key_Minus) {
			zoomBy(-1);
			event->accept();
			return;
		}
		if(event->key() == Qt::Key_F) {
			askFind();
			event->accept();
			return;
		}
	}
	if(event->modifiers() == Qt::NoModifier && event->key() == Qt::Key_F3) {
		findNext();
		event->accept();
		return;
	}
	if(event->modifiers() == Qt::NoModifier && event->key() == Qt::Key_Escape) {
		endFind();
		// The window goes back to its message box with it.
		event->ignore();
		return;
	}
	QTextBrowser::keyPressEvent(event);
}

bool ChatView::findText(const QString& text) {
	if(text.isEmpty()) {
		return false;
	}
	if(text != needle) {
		needle = text;
		moveCursor(QTextCursor::End);
	}
	if(!find(needle, QTextDocument::FindBackward)) {
		// Once more from the end: above the first one comes the last.
		moveCursor(QTextCursor::End);
		if(!find(needle, QTextDocument::FindBackward)) {
			needle.clear();
			Q_EMIT textNotFound(text);
			return false;
		}
	}
	setFocus();
	return true;
}

void ChatView::askFind() {
	// (A line ends with a character of its own in a selection: only the first line is a text to look for.)
	const auto selected = textCursor().selectedText().section(QChar::ParagraphSeparator, 0, 0);
	ParamDialog dialog(this, tr("Search"), tr("Specify search string"), selected.isEmpty() ? needle : selected);
	if(dialog.exec() == QDialog::Accepted) {
		findText(dialog.value());
	}
}

void ChatView::findNext() {
	if(needle.isEmpty()) {
		askFind();
	} else {
		findText(needle);
	}
}

void ChatView::endFind() {
	needle.clear();
	moveCursor(QTextCursor::End);
	verticalScrollBar()->setValue(verticalScrollBar()->maximum());
}

QMenu* ChatView::createBasicMenu() {
	auto* menu = createStandardContextMenu();
	// The link under the pointer has a menu of its own (addLinkMenu), as in the Windows program, where Qt has one line for it.
	for(auto* action: menu->actions()) {
		if(action->objectName() == QStringLiteral("link-copy")) {
			menu->removeAction(action);
		}
	}
	const bool some = !document()->isEmpty();
	menu->addSeparator();
	menu->addAction(tr("&Find...") + QStringLiteral("\tCtrl+F"), this, &ChatView::askFind)->setEnabled(some);
	menu->addAction(tr("Find &Next") + QStringLiteral("\tF3"), this, &ChatView::findNext)->setEnabled(some);
	return menu;
}

MarkupOptions ChatView::markupOptions() const {
	MarkupOptions options;
	options.font = font();
	options.zoom = Appearance::instance().chatZoom();
	options.text = palette().color(QPalette::Text);
	options.background = palette().color(QPalette::Base);
	options.hubUrl = ss(hub);
	options.links = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CLICKABLE_CHAT_LINKS);
	// The icons of the program (the system log's levels) are its own, not the icon pack's: the Windows program draws them from its
	// resources, so a log line has the same icon whatever the pack. A window may offer what else it shows.
	options.icon = [](const std::string& name, int size) {
		return programIcon(name.c_str()).pixmap(size, size).toImage();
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
	redrawTimer->stop();
	needsRedraw = false;
	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	// The line at the top of the view is the one that stays there: larger or smaller text makes the lines taller or shorter,
	// so the same position in pixels is another line.
	const int topBlock = cursorForPosition(QPoint(0, 0)).blockNumber();
	const auto kept = history;
	clear();
	document()->clear();
	for(const auto& markup: kept) {
		paint(markup);
	}
	// The layout of a long chat is made in steps; the scroll bar has its range once all of it is.
	auto* layout = document()->documentLayout();
	layout->blockBoundingRect(document()->lastBlock());
	const auto block = document()->findBlockByNumber(topBlock);
	if(atEnd || !block.isValid()) {
		bar->setValue(bar->maximum());
	} else {
		bar->setValue(static_cast<int>(layout->blockBoundingRect(block).top()));
	}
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
	QMenu* menu;
	if(menuBuilder) {
		menu = menuBuilder(at);
	} else {
		menu = createBasicMenu();
		addLinkMenu(menu);
		if(menuFiller) {
			menuFiller(menu);
		}
	}
	// The way back from a zoom (Ctrl+0 belongs to the menu bar).
	if(menu && Appearance::instance().chatZoom() != 100) {
		menu->addSeparator();
		menu->addAction(tr("Normal text size (%1%)").arg(100), menu, [] { ChatView::resetZoom(); });
	}
	return menu;
}

void ChatView::addLinkMenu(QMenu* menu) {
	const auto link = anchorAt(menuPoint);
	if(link.isEmpty()) {
		return;
	}
	menu->addSeparator();
	const auto name = menu->fontMetrics().elidedText(link, Qt::ElideMiddle, menu->fontMetrics().averageCharWidth() * 60);
	auto* links = menu->addMenu(resIcon("Links"), QString(name).replace(QLatin1Char('&'), QStringLiteral("&&")));
	links->setDefaultAction(links->addAction(resIcon("Right"), tr("&Open"), this, [this, link] { Q_EMIT anchorClicked(QUrl(link)); }));
	links->addAction(tr("&Copy"), this, [link] { QGuiApplication::clipboard()->setText(link); });
}

void ChatView::contextMenuEvent(QContextMenuEvent* event) {
	std::unique_ptr<QMenu> menu(createMenu(event->pos()));
	if(menu) {
		menu->exec(event->globalPos());
	}
}

QString ChatView::nickAt(const QPoint& point) const {
	// The character under the point, exactly (a point beside the text is not on a name).
	const QPointF inDocument(point.x() + horizontalScrollBar()->value(), point.y() + verticalScrollBar()->value());
	const int hit = document()->documentLayout()->hitTest(inDocument, Qt::ExactHit);
	if(hit < 0) {
		return QString();
	}
	QTextCursor after(document());
	after.setPosition(hit + 1);
	if(!after.charFormat().boolProperty(nickFormatProperty)) {
		return QString();
	}
	// The whole name: the run of fragments of the line that carry the mark and have that character in them.
	QString name;
	bool inRun = false, found = false;
	const auto block = document()->findBlock(hit);
	for(auto it = block.begin(); !it.atEnd(); ++it) {
		const auto fragment = it.fragment();
		if(fragment.charFormat().boolProperty(nickFormatProperty)) {
			if(!inRun) {
				inRun = true;
				name.clear();
			}
			name += fragment.text();
			found = found || (hit >= fragment.position() && hit < fragment.position() + fragment.length());
		} else if(found) {
			break;
		} else {
			inRun = false;
		}
	}
	if(!found) {
		return QString();
	}
	name = name.trimmed();
	if(name.size() > 2 && name.startsWith(QLatin1Char('<')) && name.endsWith(QLatin1Char('>'))) {
		return name.mid(1, name.size() - 2);
	}
	if(name.startsWith(QLatin1String("* "))) {
		return name.mid(2).trimmed();
	}
	return name;
}

void ChatView::mouseDoubleClickEvent(QMouseEvent* event) {
	if(event->button() == Qt::LeftButton && nickHandler) {
		const auto name = nickAt(event->position().toPoint());
		if(!name.isEmpty() && nickHandler(name)) {
			event->accept();
			return;
		}
	}
	QTextBrowser::mouseDoubleClickEvent(event);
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
		// Plugins can add to what the program says too.
		dcpp::PluginManager::getInstance()->decorate(tags, nullptr, true);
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
		const auto nick = line.kind == ChatLine::Message ? "&lt;" + dcpp::SimpleXML::escape(ss(line.nick), tmp, false) + "&gt;" : "* " + dcpp::SimpleXML::escape(ss(line.nick), tmp, false);
		return "<span id=\"message\" style=\"white-space: pre-wrap;\">" + stamp(own ? "ownTimestamp" : "timestamp") +
			"<span id=\"" + std::string(own ? "ownNick" : "nick") + "\">" + nick + "</span> <span id=\"" + std::string(own ? "ownText" : "text") + "\">" +
			text(line.text) + "</span></span>";
	}
	case ChatLine::Private:
		return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + stamp("timestamp") + "<span id=\"text\">" +
			text(tr("Private message from %1: %2").arg(line.nick, line.text)) + "</span></span>";
	case ChatLine::Status:
	case ChatLine::Error:
	default: {
		// What the program says starts with three stars, as in the Windows program.
		const QString stars = line.text.startsWith(QLatin1String("*** ")) ? QString() : QStringLiteral("*** ");
		if(!line.link.isEmpty()) {
			return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + stamp("timestamp") + ss(stars) + "<a href=\"" +
				dcpp::SimpleXML::escape(ss(line.link), tmp, true) + "\">" + dcpp::SimpleXML::escape(ss(line.text), tmp, false) + "</a></span>";
		}
		if(line.inert) {
			return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + stamp("timestamp") + dcpp::SimpleXML::escape(ss(stars + line.text), tmp, false) + "</span>";
		}
		return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + stamp("timestamp") + "<span id=\"text\">" +
			text(stars + line.text) + "</span></span>";
	}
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
