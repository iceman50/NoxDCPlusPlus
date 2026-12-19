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

#include <functional>

#include <QTextBrowser>

class QMenu;

namespace nox {

class ChatView : public QTextBrowser {
	Q_OBJECT

public:
	explicit ChatView(QWidget* parent = nullptr);

	void add(const ChatLine& line);
	/** A line of the program's own (an error, a note), stamped with the time. */
	void addNote(ChatLine::Kind kind, const QString& text);

	/** A block of HTML (a line a window made itself) after the others; the view stays at the end when it was there. */
	void addHtml(const QString& html);
	/** The last `lines` lines of a log file, as the chat of a window starts (the file may not be there). */
	void addLogTail(const QString& path, int lines);
	/** The most lines the view keeps (the older ones go). */
	void setMaxLines(int lines);
	/** The text as HTML, with the addresses that the program can open made into links (and line breaks made `<br>`). */
	static QString linked(const QString& text);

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

protected:
	void contextMenuEvent(QContextMenuEvent* event) override;

private:
	QPoint menuPoint;
	std::function<void (QMenu*)> menuFiller;
	std::function<QMenu* (const QPoint&)> menuBuilder;
};

} // namespace nox
