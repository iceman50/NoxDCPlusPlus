/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The text of a chat: lines with their times and nicks, links the program can open, and the scroll position that
// stays where the reader put it. Used by the hubs and the private chats.

#pragma once

#include "HubTypes.h"

#include <deque>
#include <functional>
#include <memory>
#include <string>

#include <QHash>
#include <QImage>
#include <QStringList>
#include <QTextBrowser>

class QMenu;
class QTimer;

namespace nox {

class AnimatedPicture;
struct MarkupOptions;
struct PictureLine;

class ChatView : public QTextBrowser {
	Q_OBJECT

public:
	explicit ChatView(QWidget* parent = nullptr);

	/** Where the chat takes place: the address of the hub and, in a private chat, the CID of the other user. A picture can be shared only there. */
	struct Route {
		QString hub, cid;
	};
	/** Asked for each line that is drawn: a chat can go on in another hub. */
	void setRoute(std::function<Route ()> where) { route = std::move(where); }
	/** Offers to download the pictures that others send a magnet link of, below their messages, and shows those there that the user asked for.
	 * @param findUser The CID of the user with a name in this chat, or an empty text. */
	void offerPictures(std::function<QString (const QString& nick)> findUser);

	void add(const ChatLine& line);
	/** A line in the markup the core makes for messages (its vocabulary is in ChatMarkup.h), as it is, in the styles of the settings. */
	void addMarkup(const std::string& markup);
	/** Empties the chat (and what it remembers to draw again). */
	void clearChat();
	/** A line of the program's own (an error, a note), stamped with the time. */
	void addNote(ChatLine::Kind kind, const QString& text);

	/** The last `lines` lines of a log file, as the chat of a window starts (the file may not be there). */
	void addLogTail(const QString& path, int lines);
	/** The most lines the view keeps (the older ones go). */
	void setMaxLines(int lines);
	/** The text as HTML, with the addresses that the program can open made into links (and line breaks made `<br>`). */
	static QString linked(const QString& text);
	/** Whether a link that was clicked is the offer of a picture, which the chat sees to by itself. */
	static bool isPictureOffer(const QUrl& link);

	/** Looks for a text upward from the end of the chat, and selects what it finds; the same text again finds the one above that,
	and after the first one the last again. The chat gets the focus. False when the text is nowhere in the chat (textNotFound()). */
	bool findText(const QString& text);
	/** Asks for the text to look for, with the selected one as the suggestion. */
	void askFind();
	/** Looks for the last text again; asks for one when there is none. */
	void findNext();
	/** The end of a search: nothing is selected any more, and the chat is at its last line again. */
	void endFind();
	/** Copy, Select All, Find... and Find Next: what a menu of the right button starts with. The caller deletes it. */
	QMenu* createBasicMenu();

	/** What a search from the menu of the right button is for: the selected text, or else the address under the point of the
	click. Empty when there is neither. */
	QString searchText() const;
	/** The menu of the right button for a point of the viewport (what a right click shows); the caller deletes it. */
	QMenu* createMenu(const QPoint& at);

	/** Called with the menu of the right button (Copy, Select All) just before it is shown, to add items to it. */
	void setMenuFiller(std::function<void (QMenu*)> filler) { menuFiller = std::move(filler); }
	/** Makes the whole menu of the right button instead (the point is in the coordinates of the viewport); the view deletes
	the menu after it was used. */
	void setMenuBuilder(std::function<QMenu* (const QPoint&)> builder) { menuBuilder = std::move(builder); }

	/** The name of the other user in the message under a point of the viewport (what the span "nick" of the line holds,
	without its <> or star); empty when the point is not on one. */
	QString nickAt(const QPoint& point) const;
	/** Called with the name when a double click is on one, to do something with the user; it answers whether it did (when
	not, or when there is none, the double click selects the word as it does anywhere). */
	void setNickHandler(std::function<bool (const QString&)> handler) { nickHandler = std::move(handler); }

	/** Makes the text of all the chats larger (steps > 0) or smaller by the steps of the zoom; it is the same size in all of them. */
	static void zoomBy(int steps);
	/** Back to the size the fonts of the settings ask for. */
	static void resetZoom();
	/** The zoom or the size of emoji changed: the chat draws itself again once the wheel has rested, or when it is shown if it is not now. */
	void redrawSoon();
	/** Whether the chat has its text redrawn for that still to come (a chat that is not in view waits until it is). */
	bool zoomPending() const { return needsRedraw; }

Q_SIGNALS:
	/** What was looked for is nowhere in the chat. */
	void textNotFound(const QString& text);

protected:
	void contextMenuEvent(QContextMenuEvent* event) override;
	void mouseDoubleClickEvent(QMouseEvent* event) override;
	/** Ctrl and the wheel zoom the text, as in a browser; the wheel alone scrolls. */
	void wheelEvent(QWheelEvent* event) override;
	/** Ctrl and plus or minus zoom the text (Ctrl+0 is the menu bar's, as in the older Windows program); Ctrl+F and F3 look for a text
	and Esc ends that. */
	void keyPressEvent(QKeyEvent* event) override;
	void showEvent(QShowEvent* event) override;
	/** A moving picture goes on once its frame was painted. */
	void paintEvent(QPaintEvent* event) override;
	/** What is copied has the text of an emoticon in its place. */
	QMimeData* createMimeDataFromSelection() const override;

private:
	MarkupOptions markupOptions();
	/** Lets the picture with this name in the document move, as the file of it says. */
	void animate(const QString& name, const QString& path, const QSize& size);
	/** What a message has below it for a link to a picture. */
	PictureLine pictureLine(const std::string& uri, const QString& nick);
	/** The user clicked on the offer for a picture. */
	void openPicture(const QString& tth);
	/** The picture of a link whose file is on this computer; one that moves does so from now on. */
	QImage pictureOf(const std::string& uri);
	void stopAnimations();
	/** The paragraphs that are in a part of the view, from the top to the bottom. */
	void forBlocksIn(const QRect& part, const std::function<void (const QTextBlock& block, const QRect& place)>& what) const;
	/** The submenu of the link under the pointer: open it, copy its address. */
	void addLinkMenu(QMenu* menu);
	static std::string markupOf(const ChatLine& line);
	void appendLine(const std::string& markup);

	/** What a line takes, or all of them: the characters of the markup and the tags in it, and the characters and the blocks of the
	document (each paragraph is a block, and each cell of a table). */
	struct Extent {
		size_t markup = 0, tags = 0;
		int characters = 0, blocks = 0;
	};
	/** A line of the chat, with what draws it again. */
	struct Line {
		std::string markup;
		Extent extent;
	};
	/** Puts a line at the end of the document, and notes what it takes there. */
	void paint(Line& line);
	/** Takes the oldest lines out when there are too many, or when they are too much; the height that they had. */
	int trim();
	/** Draws everything again, in the look the settings have now. */
	void redraw();

	/** What the document shows, line by line. */
	std::deque<Line> shown;
	Extent total;
	int maxLines;
	/** With more looks of text than this in its document, the chat is drawn anew. */
	qsizetype formatLimit;
	std::function<Route ()> route;
	std::function<QString (const QString&)> userFinder;
	/** A link to a picture that has something below its message, and the names of those who wrote it. */
	struct Offer {
		std::string uri;
		QStringList nicks;
	};
	/** By the TTH of the picture. */
	QHash<QString, Offer> offers;
	QPoint menuPoint;
	std::function<void (QMenu*)> menuFiller;
	std::function<QMenu* (const QPoint&)> menuBuilder;
	std::function<bool (const QString&)> nickHandler;
	QTimer* redrawTimer;
	/** What is looked for (Find). */
	QString needle;
	/** What the wheel turned and did not yet make a step of (a touch pad gives it in small parts). */
	int wheelRemainder = 0;
	bool needsRedraw = false;
	/** The pictures that move, by their names in the document. */
	QHash<QString, AnimatedPicture*> animations;
};

} // namespace nox
