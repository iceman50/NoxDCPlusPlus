/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// The core hands a chat message out as markup (ChatMessage::htmlMessage): spans named for what they are (timestamp,
// nick, text, ownNick, mention, systemMessage, log, ...), links, emoticons, and the vocabulary of the rich text
// (headings, quotes, code, tables). The Windows program turns it into RTF in the colors and fonts of the settings
// (win32/HtmlToRtf.cpp); this does the same for a Qt document.
//
// Not for headers with a Q_OBJECT: it includes core headers.

#pragma once

#include "theme/ThemeManager.h"

#include <functional>
#include <string>

#include <QColor>
#include <QFont>
#include <QImage>
#include <QTextFormat>

class QTextCursor;

namespace nox {

/** The property of a character format that marks the name of another user in a message of a chat (the span "nick": the
name with its <> or its star), so that a double click on it can find the user. */
constexpr int nickFormatProperty = QTextFormat::UserProperty + 1;

struct MarkupOptions {
	/** What text looks like where nothing says otherwise: the view's font, the color of its text and of its ground. */
	QFont font;
	QColor text, background;
	/** Where the line was said and to whom, for the media that a hub or a user shares only with its own chat. */
	std::string hubUrl;
	/** A draft theme (the preview of the theme editor) instead of the settings; null for the settings. */
	const ThemeManager::Theme* theme = nullptr;
	/** The image of an emoticon of the pack in use, for the pixel size asked for; a null image leaves the text as it is. */
	std::function<QImage (const std::string& name, int size)> emoticon;
	/** The image of an icon of the program (a resource id of the Windows program's list), for the pixel size asked for. */
	std::function<QImage (const std::string& name, int size)> icon;
	/** What a magnet link of a picture shows in the line, when the file is at hand; null leaves the link as text. */
	std::function<QImage (const std::string& uri, const std::string& hubUrl)> media;
	/** Whether the links can be clicked (CLICKABLE_CHAT_LINKS). */
	bool links = true;
	/** How large the text is drawn compared with the fonts it asks for, in percent; the emoticons and icons in a line go
	 * with it. 100 draws what the settings say. */
	int zoom = 100;
};

/** Puts the markup into the document at the cursor, the cursor after it. */
void insertMarkup(QTextCursor& cursor, const std::string& markup, const MarkupOptions& options);

/** The markup of a line the program itself says (a status, an error): the way the Windows program makes them. */
std::string systemMarkup(const std::string& text, long long time);

/** The markup of a plain text that is shown as it is (a post of a bulletin board): the line breaks kept, the addresses made links. */
std::string plainMarkup(const std::string& text);

/** The color, the way it is to be seen over a ground: moved to black or white when it would not be readable. */
QColor readable(const QColor& color, const QColor& ground);

} // namespace nox
