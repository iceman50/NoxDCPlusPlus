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

#include "AnimatedPicture.h"
#include "ChatMarkup.h"
#include "ChatPictures.h"
#include "Convert.h"
#include "LinkActions.h"
#include "PictureDownloads.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "theme/Appearance.h"
#include "theme/EmoticonImages.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include <QClipboard>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QFile>
#include <QAbstractTextDocumentLayout>
#include <QGuiApplication>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPointer>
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
#include <QTextDocumentFragment>

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/message/RichText.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace {

constexpr int maxChatLines = 5000;
/** The characters of a chat, and of the markup that draws it again, whatever its lines are: a character takes some 40 bytes once it has its
place in the window. */
constexpr int maxChatCharacters = 1024 * 1024;
constexpr size_t maxChatMarkup = 4 * static_cast<size_t>(maxChatCharacters);
/** The tags in the markup: there are about two for each piece with a look of its own (a name, a link), and to lay out a piece takes its
time. An ordinary line has some ten of them. */
constexpr size_t maxChatTags = 16 * static_cast<size_t>(maxChatLines);
/** The paragraphs, with the cells of tables, of which one message can have thousands: it does not take the place of the others at once. */
constexpr int maxChatBlocks = 2 * maxChatLines;
/** How many looks (of links, for the most part) of lines that are gone a chat keeps before it is drawn anew. */
constexpr qsizetype maxGoneFormats = 5000;
/** What is shown of one line. Only somebody who wants to do harm writes a longer one, and to find its line breaks would take the window seconds. */
constexpr qsizetype maxLineCharacters = 32 * 1024;
/** The pictures of a chat that move at the same time; more of them stand still. */
constexpr qsizetype maxAnimations = 16;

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

ChatView::ChatView(QWidget* parent) : QTextBrowser(parent), maxLines(maxChatLines), formatLimit(maxGoneFormats) {
	setOpenLinks(false);
	setUndoRedoEnabled(false);
	// What was said is drawn again when the look of the chat changes: the colors and fonts are part of what was drawn.
	connect(&Appearance::instance(), &Appearance::changed, this, &ChatView::redraw);
	// ... and when the text is made larger or smaller. The wheel gives many steps in a row: the drawing waits until it rests.
	redrawTimer = new QTimer(this);
	redrawTimer->setSingleShot(true);
	redrawTimer->setInterval(60);
	connect(redrawTimer, &QTimer::timeout, this, &ChatView::redraw);
	connect(&Appearance::instance(), &Appearance::chatZoomChanged, this, &ChatView::redrawSoon);
}

void ChatView::zoomBy(int steps) {
	auto& appearance = Appearance::instance();
	appearance.setChatZoom(appearance.chatZoom() + steps * Appearance::chatZoomStep);
}

void ChatView::resetZoom() {
	Appearance::instance().setChatZoom(100);
}

void ChatView::redrawSoon() {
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
	// The link under the pointer has a menu of its own (addLinkMenu), as in the older Windows program, where Qt has one line for it.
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

MarkupOptions ChatView::markupOptions() {
	MarkupOptions options;
	options.font = font();
	options.zoom = Appearance::instance().chatZoom();
	options.text = palette().color(QPalette::Text);
	options.background = palette().color(QPalette::Base);
	options.links = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CLICKABLE_CHAT_LINKS);
	// The icons of the program (the system log's levels) are its own, not the icon pack's: the older Windows program draws them from its
	// resources, so a log line has the same icon whatever the pack.
	options.icon = [](const std::string& name, int size) {
		return programIcon(name.c_str()).pixmap(size, size).toImage();
	};
	// The emoticons of the package in use, at the size and color depth of the settings.
	options.emoticon = [](const std::string& name, int size) {
		return emoticonImage(name, size, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::EMOTICON_BIT_DEPTH));
	};
	// A picture whose file is on this computer is in the line itself; others are links.
	options.media = [this](const std::string& uri) { return pictureOf(uri); };
	if(userFinder) {
		options.below = [this](const std::string& uri, const QString& nick) { return pictureLine(uri, nick); };
	}
	return options;
}

/** The links of the offers start with it. */
static const QLatin1String pictureScheme("nox-picture:");

static size_t maxLinkLength() {
	return static_cast<size_t>(std::max(1, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CHAT_LINK_MAX_LENGTH)));
}

void ChatView::offerPictures(std::function<QString (const QString&)> findUser) {
	userFinder = std::move(findUser);
	auto* downloads = PictureDownloads::instance();
	if(!downloads) {
		return;
	}
	connect(downloads, &PictureDownloads::changed, this, [this](const QString& tth) {
		if(offers.contains(tth)) {
			redrawSoon();
		}
	});
	// (Only an offer that is in this chat: a message can have any text in its links.)
	connect(this, &QTextBrowser::anchorClicked, this, [this](const QUrl& link) {
		if(isPictureOffer(link) && offers.contains(link.path())) {
			openPicture(link.path());
		}
	});
}

bool ChatView::isPictureOffer(const QUrl& link) {
	return link.scheme() + QLatin1Char(':') == pictureScheme;
}

PictureLine ChatView::pictureLine(const std::string& uri, const QString& nick) {
	const auto* downloads = PictureDownloads::instance();
	dcpp::RichText::Attachment attachment;
	if(!downloads || !dcpp::RichText::parseMagnetUri(uri, maxLinkLength(), attachment) || !PictureDownloads::canShow(attachment)) {
		return PictureLine();
	}
	const auto key = qs(attachment.tth);
	auto& known = offers[key];
	known.uri = uri;
	if(auto& nicks = known.nicks; !nick.isEmpty() && !nicks.contains(nick) && nicks.size() < 10) {
		nicks << nick;
	}
	const auto name = PictureDownloads::nameOf(attachment);
	const auto state = downloads->state(attachment.tth);
	if(state == PictureDownloads::State::Loading) {
		return { QImage(), tr("Downloading %1...").arg(name), QString() };
	}
	if(state == PictureDownloads::State::Here) {
		if(const auto image = pictureOf(uri); !image.isNull()) {
			return { image, name, qs(uri) };
		}
		if(!downloads->file(attachment.tth).isEmpty()) {
			return { QImage(), tr("%1 is not a picture that can be shown here").arg(name), QString() };
		}
	}
	const auto offer = pictureOf(uri).isNull() ? tr("Download and show %1 (%2)").arg(name, qs(dcpp::Util::formatBytes(attachment.size))) : tr("Show %1").arg(name);
	return { QImage(), offer, pictureScheme + key };
}

void ChatView::openPicture(const QString& tth) {
	auto* downloads = PictureDownloads::instance();
	const auto offer = offers.value(tth);
	dcpp::RichText::Attachment attachment;
	if(!downloads || !dcpp::RichText::parseMagnetUri(offer.uri, maxLinkLength(), attachment)) {
		return;
	}
	if(!pictureOf(offer.uri).isNull()) {
		downloads->show(attachment.tth);
		return;
	}
	const auto where = route ? route() : Route();
	dcpp::HintedUser from;
	for(const auto& nick: offer.nicks) {
		const auto cid = userFinder(nick);
		const auto user = cid.isEmpty() ? dcpp::UserPtr() : dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(cid)));
		if(user && user != dcpp::ClientManager::getInstance()->getMe()) {
			from = dcpp::HintedUser(user, ss(where.hub));
			break;
		}
	}
	try {
		downloads->fetch(attachment, from, ss(where.hub));
	} catch(const dcpp::Exception& e) {
		addNote(ChatLine::Error, tr("%1 can't be downloaded: %2").arg(PictureDownloads::nameOf(attachment), qs(e.getError())));
	}
}

QImage ChatView::pictureOf(const std::string& uri) {
	const auto where = route ? route() : Route();
	const auto picture = chatPicture(uri, ss(where.hub), where.cid.isEmpty() ? dcpp::CID() : dcpp::CID(ss(where.cid)));
	if(!picture.animation.isEmpty()) {
		animate(mediaName(uri), picture.animation, picture.image.size());
	}
	return picture.image;
}

void ChatView::animate(const QString& name, const QString& path, const QSize& size) {
	if(animations.contains(name) || animations.size() >= maxAnimations) {
		return;
	}
	auto* picture = new AnimatedPicture(path, size, this);
	animations.insert(name, picture);
	connect(picture, &AnimatedPicture::frameReady, this, [this, name](const QImage& frame) {
		document()->addResource(QTextDocument::ImageResource, QUrl(name), frame);
		forBlocksIn(viewport()->rect(), [this, &name](const QTextBlock& block, const QRect& place) {
			for(auto it = block.begin(); !it.atEnd(); ++it) {
				if(const auto format = it.fragment().charFormat(); format.isImageFormat() && format.toImageFormat().name() == name) {
					viewport()->update(place);
					break;
				}
			}
		});
	});
}

void ChatView::stopAnimations() {
	for(auto* picture: std::as_const(animations)) {
		picture->disconnect(this);
		picture->deleteLater();
	}
	animations.clear();
}

void ChatView::forBlocksIn(const QRect& part, const std::function<void (const QTextBlock&, const QRect&)>& what) const {
	const auto* layout = document()->documentLayout();
	const QPoint scrolled(horizontalScrollBar()->value(), verticalScrollBar()->value());
	const int bottom = part.bottom() + scrolled.y();
	for(auto block = document()->findBlock(std::max(0, layout->hitTest(QPointF(part.topLeft() + scrolled), Qt::FuzzyHit))); block.isValid(); block = block.next()) {
		const auto place = layout->blockBoundingRect(block).toAlignedRect();
		if(place.top() > bottom) {
			break;
		}
		what(block, place.translated(-scrolled));
	}
}

void ChatView::paintEvent(QPaintEvent* event) {
	QTextBrowser::paintEvent(event);
	if(animations.isEmpty() || !dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ANIMATE_CHAT_PICTURES)) {
		return;
	}
	forBlocksIn(event->rect(), [this](const QTextBlock& block, const QRect&) {
		for(auto it = block.begin(); !it.atEnd(); ++it) {
			if(const auto format = it.fragment().charFormat(); format.isImageFormat()) {
				if(auto* picture = animations.value(format.toImageFormat().name())) {
					picture->painted();
				}
			}
		}
	});
}

void ChatView::appendLine(const std::string& markup) {
	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	const int position = bar->value();
	shown.push_back({ markup, { markup.size(), static_cast<size_t>(std::count(markup.begin(), markup.end(), '<')) } });
	paint(shown.back());
	const auto& extent = shown.back().extent;
	total.markup += extent.markup;
	total.tags += extent.tags;
	total.characters += extent.characters;
	total.blocks += extent.blocks;
	// (Who reads further up has the same lines in view when the oldest ones go.)
	const int gone = trim();
	if(atEnd) {
		bar->setValue(bar->maximum());
	} else if(gone > 0) {
		bar->setValue(position - gone);
	}
	// The document keeps every look that a piece of its text has had, also when the text is long gone, and each link is one: a chat that
	// is open for weeks would grow and grow. It is drawn anew before that (while something is selected in it, only when it is high time).
	const int patience = textCursor().hasSelection() ? 8 : 1;
	if(document()->allFormats().size() > patience * formatLimit && !redrawTimer->isActive()) {
		redrawTimer->start();
	}
}

void ChatView::paint(Line& line) {
	auto* text = document();
	const auto blank = [text] { return text->blockCount() == 1 && text->characterCount() == 1; };
	QTextCursor cursor(text);
	cursor.movePosition(QTextCursor::End);
	// (In one piece, so that the chat is laid out once for it.)
	cursor.beginEditBlock();
	int characters = 0, blocks = 0;
	if(!blank()) {
		characters = text->characterCount();
		blocks = text->blockCount();
		// A new block that has nothing of the format of the last one (its alignment, a table's cell).
		cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
	}
	insertMarkup(cursor, line.markup, markupOptions());
	// (Where nothing is to be seen of the first line the next one takes its place.)
	line.extent.characters = blank() ? 0 : text->characterCount() - characters;
	line.extent.blocks = blank() ? 0 : text->blockCount() - blocks;
	cursor.endEditBlock();
}

int ChatView::trim() {
	// The oldest lines go, each of them as a whole, and the last one always stays. (The limit that a document can have by itself is one of
	// blocks: when it lies inside a table all of the table goes, and what comes after it, too.)
	const auto over = [this](int percent) {
		const auto more = [percent](auto have, auto limit) { return static_cast<double>(have) * 100 > static_cast<double>(limit) * percent; };
		return more(shown.size(), maxLines) || more(total.markup, maxChatMarkup) || more(total.tags, maxChatTags) || more(total.characters, maxChatCharacters) ||
			more(total.blocks, maxChatBlocks);
	};
	if(!over(100)) {
		return 0;
	}
	// (What stays moves up, and the document looks at each piece of it for that: a long chat makes room for some more lines at once.)
	const int percent = maxLines < 1000 ? 100 : 98;
	int characters = 0;
	while(shown.size() > 1 && over(percent)) {
		const auto& oldest = shown.front().extent;
		total.markup -= oldest.markup;
		total.tags -= oldest.tags;
		total.characters -= oldest.characters;
		total.blocks -= oldest.blocks;
		characters += oldest.characters;
		shown.pop_front();
	}
	if(characters == 0) {
		return 0;
	}
	auto* layout = document()->documentLayout();
	const auto top = [this, layout](int at) { return static_cast<int>(layout->blockBoundingRect(document()->findBlock(at)).top()); };
	const int before = top(characters);
	QTextCursor cursor(document());
	cursor.setPosition(characters, QTextCursor::KeepAnchor);
	cursor.removeSelectedText();
	return before - top(0);
}

void ChatView::redraw() {
	redrawTimer->stop();
	needsRedraw = false;
	auto* bar = verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 4;
	// The line at the top of the view is the one that stays there: larger or smaller text makes the lines taller or shorter,
	// so the same position in pixels is another line.
	const int below = document()->blockCount() - cursorForPosition(QPoint(0, 0)).blockNumber();
	// (The scroll bar stays meanwhile: without it the text would be wider, and all of it would be laid out once more when the bar is back.)
	const auto policy = verticalScrollBarPolicy();
	if(bar->maximum() > bar->minimum()) {
		setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
	}
	clear();
	document()->clear();
	stopAnimations();
	offers.clear();
	{
		// (In one piece, so that the chat is laid out once for all of it.)
		QTextCursor all(document());
		all.beginEditBlock();
		total.characters = total.blocks = 0;
		for(auto& line: shown) {
			paint(line);
			total.characters += line.extent.characters;
			total.blocks += line.extent.blocks;
		}
		all.endEditBlock();
	}
	trim();
	formatLimit = 2 * document()->allFormats().size() + maxGoneFormats;
	// The layout of a long chat is made in steps; the scroll bar has its range once all of it is.
	auto* layout = document()->documentLayout();
	layout->blockBoundingRect(document()->lastBlock());
	setVerticalScrollBarPolicy(policy);
	const auto block = document()->findBlockByNumber(std::max(document()->blockCount() - below, 0));
	if(atEnd || !block.isValid()) {
		bar->setValue(bar->maximum());
	} else {
		bar->setValue(static_cast<int>(layout->blockBoundingRect(block).top()));
	}
}

void ChatView::clearChat() {
	shown.clear();
	total = Extent();
	clear();
	stopAnimations();
	offers.clear();
}

QMimeData* ChatView::createMimeDataFromSelection() const {
	const auto selected = textCursor().selection();
	if(!selected.toPlainText().contains(QChar::ObjectReplacementCharacter)) {
		return QTextBrowser::createMimeDataFromSelection();
	}
	QTextDocument copy;
	QTextCursor(&copy).insertFragment(selected);
	std::vector<std::pair<int, int>> places;
	for(auto block = copy.begin(); block.isValid(); block = block.next()) {
		for(auto part = block.begin(); !part.atEnd(); ++part) {
			if(const auto fragment = part.fragment(); fragment.charFormat().isImageFormat()) {
				places.emplace_back(fragment.position(), fragment.length());
			}
		}
	}
	// (From the end, so that the others stay where they are.)
	QTextCursor cursor(&copy);
	cursor.beginEditBlock();
	for(auto place = places.rbegin(); place != places.rend(); ++place) {
		cursor.setPosition(place->first);
		cursor.setPosition(place->first + place->second, QTextCursor::KeepAnchor);
		auto format = cursor.charFormat();
		const auto text = format.stringProperty(QTextFormat::ImageAltText);
		format.setObjectType(QTextFormat::NoObject);
		for(const int property: { QTextFormat::ImageAltText, QTextFormat::ImageName, QTextFormat::ImageWidth, QTextFormat::ImageHeight, QTextFormat::TextVerticalAlignment }) {
			format.clearProperty(property);
		}
		cursor.insertText(text.repeated(place->second), format);
	}
	cursor.endEditBlock();
	auto* data = new QMimeData;
	data->setText(copy.toPlainText());
	data->setHtml(copy.toHtml());
	return data;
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
	if(link.isEmpty() || isPictureOffer(QUrl(link))) {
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
	return nickIn(name);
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
	// What the core made of a message is what the older Windows program shows; the lines the program makes itself are made the
	// way the older Windows program makes them: a system message, with its time.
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
		// What the program says starts with three stars, as in the older Windows program.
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
	if(line.text.size() > maxLineCharacters || line.markup.size() > 8 * maxLineCharacters) {
		auto shorter = line;
		shorter.markup.clear();
		shorter.text = line.text.left(maxLineCharacters) + tr("... (%1 more characters)").arg(std::max<qsizetype>(line.text.size() - maxLineCharacters, 0));
		appendLine(markupOf(shorter));
		return;
	}
	appendLine(markupOf(line));
}

QString ChatView::linked(const QString& text) {
	return linkedText(text);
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
	// Only the end of a big log is read, as in the older Windows program (32 KB).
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
	// As the older Windows program does: one block, in the style of the logs.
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
	trim();
}

void ChatView::addNote(ChatLine::Kind kind, const QString& text) {
	ChatLine line;
	line.kind = kind;
	line.text = text;
	line.time = QDateTime::currentSecsSinceEpoch();
	add(line);
}

} // namespace nox
