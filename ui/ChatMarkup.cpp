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

#include "Core.h"
#include "ChatMarkup.h"

#include "Convert.h"
#include "UserStyle.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <iterator>
#include <vector>

#include <QFontDatabase>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTextTable>
#include <QTextTableFormat>

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

using namespace dcpp;
using std::string;

namespace {

string trimmed(string text) {
	Util::trim(text);
	return text;
}

double luminance(const QColor& color) {
	return (0.2126 * color.red() + 0.7152 * color.green() + 0.0722 * color.blue()) / 255.0;
}

/** `font` at `zoom` percent of its size. */
QFont zoomedFont(QFont font, int zoom) {
	if(zoom == 100) {
		return font;
	}
	if(font.pointSizeF() > 0) {
		font.setPointSizeF(std::max(1.0, font.pointSizeF() * zoom / 100.0));
	} else if(font.pixelSize() > 0) {
		font.setPixelSize(std::max(1, static_cast<int>(std::lround(font.pixelSize() * zoom / 100.0))));
	}
	return font;
}

#if QT_VERSION < QT_VERSION_CHECK(6, 9, 0)
/** The font that has the emoji in color; empty without one. */
const QString& emojiFamily() {
	static const auto family = [] {
		const auto all = QFontDatabase::families();
		const auto found = std::find_if(all.begin(), all.end(), [](const QString& name) {
			return name.contains(QStringLiteral("color emoji"), Qt::CaseInsensitive) || name.contains(QStringLiteral("twemoji"), Qt::CaseInsensitive);
		});
		return found == all.end() ? QString() : *found;
	}();
	return family;
}
#endif

/** Whether `code` is an emoji unless something behind it says otherwise. (The older ones among the symbols are text.) */
bool isEmoji(char32_t code) {
	if(code >= 0x1F000) {
		const auto in = [code](char32_t first, char32_t last) { return code >= first && code <= last; };
		// (Between these are cards, tiles, arrows and other signs that are text.)
		return code == 0x1F004 || code == 0x1F0CF || code == 0x1F18E || in(0x1F191, 0x1F19A) || in(0x1F1E6, 0x1F265) || in(0x1F300, 0x1F64F) ||
			in(0x1F680, 0x1F6FF) || in(0x1F7E0, 0x1F7FF) || in(0x1F90C, 0x1F9FF) || in(0x1FA70, 0x1FAFF);
	}
	static constexpr char32_t symbols[] = {
		0x231A, 0x231B, 0x23E9, 0x23EA, 0x23EB, 0x23EC, 0x23F0, 0x23F3, 0x25FD, 0x25FE, 0x2614, 0x2615, 0x2648, 0x2649, 0x264A, 0x264B,
		0x264C, 0x264D, 0x264E, 0x264F, 0x2650, 0x2651, 0x2652, 0x2653, 0x267F, 0x2693, 0x26A1, 0x26AA, 0x26AB, 0x26BD, 0x26BE, 0x26C4,
		0x26C5, 0x26CE, 0x26D4, 0x26EA, 0x26F2, 0x26F3, 0x26F5, 0x26FA, 0x26FD, 0x2705, 0x270A, 0x270B, 0x2728, 0x274C, 0x274E, 0x2753,
		0x2754, 0x2755, 0x2757, 0x2795, 0x2796, 0x2797, 0x27B0, 0x27BF, 0x2B1B, 0x2B1C, 0x2B50, 0x2B55
	};
	return std::binary_search(std::begin(symbols), std::end(symbols), code);
}

/** The character at `i`, and in `next` the place behind it. */
char32_t characterAt(const QString& text, qsizetype i, qsizetype& next) {
	next = i;
	if(i >= text.size()) {
		return 0;
	}
	next = i + 1;
	if(text[i].isHighSurrogate() && next < text.size() && text[next].isLowSurrogate()) {
		return QChar::surrogateToUcs4(text[i], text[next++]);
	}
	return text[i].unicode();
}

/** The end of the emoji that starts at `begin`, with the skin color, the keycap or the region of a flag behind it; `begin` without one. */
qsizetype emojiEnd(const QString& text, qsizetype begin) {
	qsizetype end, next;
	const auto code = characterAt(text, begin, end);
	const auto selector = characterAt(text, end, next);
	if(selector == 0xFE0F) {
		end = next;
	} else if(selector == 0xFE0E || !isEmoji(code)) {
		return begin;
	}
	for(auto more = characterAt(text, end, next); more == 0x20E3 || (more >= 0x1F3FB && more <= 0x1F3FF) || (more >= 0xE0020 && more <= 0xE007F);
		more = characterAt(text, end, next)) {
		end = next;
	}
	return end;
}

/** The end of the emoji that follow each other from `begin` on, joined or not. */
qsizetype emojiRunEnd(const QString& text, qsizetype begin) {
	auto end = emojiEnd(text, begin);
	while(end > begin && end < text.size()) {
		const auto next = text[end].unicode() == 0x200D ? end + 1 : end;
		const auto more = emojiEnd(text, next);
		if(more == next) {
			break;
		}
		end = more;
	}
	return end;
}

/** Puts `text` in, the emoji in it at `emojiSize` percent of its size. */
void insertText(QTextCursor& cursor, const QString& text, const QTextCharFormat& format, int emojiSize) {
	auto emoji = format;
	bool different = false;
	if(emojiSize != 100) {
		if(format.fontPointSize() > 0) {
			emoji.setFontPointSize(std::max(1.0, format.fontPointSize() * emojiSize / 100.0));
			different = true;
		} else if(const auto pixels = format.intProperty(QTextFormat::FontPixelSize); pixels > 0) {
			emoji.setProperty(QTextFormat::FontPixelSize, std::max(1, pixels * emojiSize / 100));
			different = true;
		}
	}
#if QT_VERSION < QT_VERSION_CHECK(6, 9, 0)
	// Before version 6.9, Qt takes an emoji from the font of the text if that has it, in black and white.
	if(!emojiFamily().isEmpty()) {
		emoji.setFontFamilies({ emojiFamily() });
		different = true;
	}
#endif
	if(different) {
		qsizetype done = 0;
		for(qsizetype i = 0; i < text.size();) {
			const auto end = emojiRunEnd(text, i);
			if(end == i) {
				i += text[i].isHighSurrogate() && i + 1 < text.size() ? 2 : 1;
				continue;
			}
			if(i > done) {
				cursor.insertText(text.mid(done, i - done), format);
			}
			cursor.insertText(text.mid(i, end - i), emoji);
			i = done = end;
		}
		if(done < text.size()) {
			cursor.insertText(done == 0 ? text : text.mid(done), format);
		}
		return;
	}
	cursor.insertText(text, format);
}

class Parser : public SimpleXMLReader::CallBack {
public:
	Parser(QTextCursor& cursor, const MarkupOptions& options, std::deque<int> tableRows) :
		cursor(cursor), options(options), baseFont(zoomedFont(options.font, options.zoom)),
		emojiSize(std::clamp(SETTING(EMOJI_SIZE), SettingsManager::EMOJI_SIZE_MIN, SettingsManager::EMOJI_SIZE_MAX)), tableRows(std::move(tableRows))
	{
		Context base;
		base.format.setFont(baseFont);
		base.format.setForeground(options.text);
		contexts.push_back(std::move(base));
	}

	void startTag(const string& name_, StringPairList& attribs, bool simple) override {
		const auto name = trimmed(name_);
		if(name == "rtfimage") {
			const auto source = getAttrib(attribs, "src", 0);
			const auto image = options.media ? options.media(source) : QImage();
			addMagnet(source, !image.isNull());
			startPicture(simple, image, mediaName(source));
			return;
		}

		if(name == "emoticon") {
			const auto emoticon = getAttrib(attribs, "name", 0);
			// The text of the shortcut stays inside the tag for what has no pictures. It is skipped after one image was
			// put in; a missing picture leaves the text as it is.
			const int configured = SETTING(EMOTICON_SIZE);
			const int size = configured == 20 || configured == 24 || configured == 28 || configured == 32 ? configured : 24;
			startPicture(simple, options.emoticon ? options.emoticon(emoticon, size) : QImage(),
				QStringLiteral("nox-emoticon:") + qs(emoticon) + QLatin1Char('/') + QString::number(size), zoomed(size));
			return;
		}

		if(name == "resourceicon") {
			const auto icon = options.icon ? options.icon(getAttrib(attribs, "id", 0), 16) : QImage();
			if(!icon.isNull()) {
				insertImage(icon, QStringLiteral("nox-icon:") + qs(getAttrib(attribs, "id", 0)), zoomed(16));
			}
			return;
		}

		if(name == "br" && suppressDepth == 0) {
			cursor.insertText(QString(QChar::LineSeparator), contexts.back().format);
		}

		if(simple) {
			return;
		}

		contexts.push_back(contexts.back());
		auto& context = contexts.back();
		// The outer anchor owns the link; what is inside it takes its look and does not start another one.
		context.link.clear();
		const auto semanticId = getAttrib(attribs, "id", 0);
		context.semanticId = semanticId;
		context.timestampIconPending = semanticId == "messageTimestamp" || semanticId == "ownMessageTimestamp";

		const bool preserveConfiguredColor = applySemanticStyle(context, semanticId);
		if(semanticId == "nick") {
			context.format.setProperty(nickFormatProperty, true);
		}
		context.name |= semanticId == "nick" || semanticId == "ownNick";

		if(semanticId == "rtfTable") {
			startTable(std::clamp(std::max(1, Util::toInt(getAttrib(attribs, "columns", 0))), 1, 32));
		} else if(semanticId == "rtfTableRow") {
			startRow();
		} else if(semanticId == "rtfTableHeader" || semanticId == "rtfTableCell") {
			startCell();
		}

		if(name == "b") {
			context.format.setFontWeight(QFont::Bold);
		} else if(name == "i") {
			context.format.setFontItalic(true);
		} else if(name == "u") {
			context.format.setFontUnderline(true);
		}

		if(attribs.empty()) {
			return;
		}

		if(name == "a") {
			const auto link = getAttrib(attribs, "href", 0);
			if(!link.empty()) {
				addMagnet(link, false);
				applyConfiguredStyle(context, SettingsManager::LINK_FONT, SettingsManager::LINK_COLOR, SettingsManager::LINK_BG_COLOR);
				if(options.links) {
					context.format.setAnchor(true);
					context.format.setAnchorHref(qs(link));
				}
				if(fontOf(SettingsManager::LINK_FONT).empty()) {
					context.format.setFontUnderline(true);
				}
			}
		}

		const auto style = getAttrib(attribs, "style", 0);
		const auto fontSource = getAttrib(attribs, "themeFontStyle", 0);
		const auto textSource = getAttrib(attribs, "themeTextStyle", 0);
		const auto bgSource = getAttrib(attribs, "themeBgStyle", 0);
		bool incomingColors = false;
		size_t begin = 0;
		while(begin < style.size()) {
			auto end = style.find(';', begin);
			if(end == string::npos) end = style.size();
			const auto declaration = style.substr(begin, end - begin);
			const auto separator = declaration.find(':');
			if(separator != string::npos) {
				const auto property = trimmed(declaration.substr(0, separator));
				const auto value = trimmed(declaration.substr(separator + 1));
				if(property == "dc-font" && fontSource.empty()) {
					// The font the way the settings keep it (the plain "font" property says the same less exactly).
					setFontSetting(context, value);
				} else if(property == "color" && textSource.empty()) {
					incomingColors |= setColor(context, true, value);
				} else if(property == "background-color" && bgSource.empty()) {
					incomingColors |= setColor(context, false, value);
				} else if(property == "text-decoration") {
					if(value == "underline") context.format.setFontUnderline(true);
				} else if(property == "font-weight" && (value == "bold" || Util::toInt(value) >= 700)) {
					context.format.setFontWeight(QFont::Bold);
				} else if(property == "font-style" && value == "italic") {
					context.format.setFontItalic(true);
				} else if(property == "text-align") {
					QTextBlockFormat block;
					block.setAlignment(value == "right" ? Qt::AlignRight : value == "center" ? Qt::AlignHCenter : Qt::AlignLeft);
					cursor.mergeBlockFormat(block);
				}
			}
			begin = end + 1;
		}
		if(!fontSource.empty()) {
			const auto matched = userStyle(fontSource);
			if(!matched.font.empty()) {
				setFontSetting(context, matched.font);
			}
		}
		if(!textSource.empty() && semanticId != "ownNick") {
			const auto matched = userStyle(textSource);
			if(matched.textColor >= 0) context.format.setForeground(colorOf(matched.textColor));
		}
		if(!bgSource.empty()) {
			const auto matched = userStyle(bgSource);
			if(matched.bgColor >= 0) setBackground(context, colorOf(matched.bgColor));
		}
		// What a theme chose is left as it is; colors that came with the message are made readable.
		if(incomingColors && !preserveConfiguredColor && name != "a") {
			ensureContrast(context);
		}
	}

	void data(const string& text) override {
		QString shown = QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
		if(suppressDepth != 0) {
			pictures.back().text += shown;
			return;
		}
		if(shown.isEmpty()) {
			return;
		}
		auto& context = contexts.back();
		if(context.semanticId == "nick" && writer.isEmpty()) {
			writer = nickIn(shown);
		}
		if(context.timestampIconPending) {
			// A message that was sent earlier says when, with a check mark in front of the time.
			context.timestampIconPending = false;
			const auto icon = options.icon ? options.icon("OK", 16) : QImage();
			if(!icon.isNull()) {
				if(shown.startsWith(QLatin1Char('['))) {
					cursor.insertText(QStringLiteral("["), context.format);
					shown.remove(0, 1);
				}
				insertImage(icon, QStringLiteral("nox-icon:OK"), zoomed(16));
				shown.prepend(QLatin1Char(' '));
			}
		}
		// A line break inside a message stays inside its block.
		shown.replace(QStringLiteral("\r\n"), QString(QChar::LineSeparator));
		shown.replace(QLatin1Char('\n'), QChar::LineSeparator);
		shown.replace(QLatin1Char('\r'), QChar::LineSeparator);
		// (Emoji in a name are as large as the name.)
		insertText(cursor, shown, context.format, context.name ? 100 : emojiSize);
	}

	void endTag(const string& name) override {
		const auto closing = trimmed(name);
		if(closing == "rtfimage" || closing == "emoticon") {
			if(!pictures.empty()) {
				const auto picture = std::move(pictures.back());
				pictures.pop_back();
				if(!picture.image.isNull() && --suppressDepth == 0) {
					insertImage(picture.image, picture.name, picture.height, picture.text);
				}
			}
			return;
		}
		if(contexts.size() <= 1) {
			return;
		}
		const auto semanticId = contexts.back().semanticId;
		contexts.pop_back();
		if(semanticId == "rtfTable") {
			endTable();
		}
	}

	/** After the last tag: what there is to see or to click on for the links to pictures in the message. */
	void finish() {
		if(!options.below || !options.links) {
			return;
		}
		endTable();
		for(const auto& magnet: magnets) {
			if(magnet.shown) {
				continue;
			}
			const auto line = options.below(magnet.uri, writer);
			if(line.image.isNull() && line.text.isEmpty()) {
				continue;
			}
			contexts.push_back(contexts.front());
			cursor.insertText(QString(QChar::LineSeparator), contexts.back().format);
			if(!line.link.isEmpty()) {
				applyConfiguredStyle(contexts.back(), SettingsManager::LINK_FONT, SettingsManager::LINK_COLOR, SettingsManager::LINK_BG_COLOR);
				contexts.back().format.setAnchor(true);
				contexts.back().format.setAnchorHref(line.link);
				if(fontOf(SettingsManager::LINK_FONT).empty()) {
					contexts.back().format.setFontUnderline(true);
				}
			}
			if(!line.image.isNull()) {
				insertImage(line.image, mediaName(magnet.uri), 0, line.text);
			} else {
				cursor.insertText(line.text, contexts.back().format);
			}
			contexts.pop_back();
		}
	}

private:
	/** A message has one or two of them; one with hundreds is no message. */
	static constexpr size_t maxMagnets = 5;
	struct MagnetLink {
		string uri;
		/** Its picture is in the text. */
		bool shown;
	};

	void addMagnet(const string& uri, bool shown) {
		if(!options.below || uri.compare(0, 8, "magnet:?") != 0) {
			return;
		}
		for(auto& magnet: magnets) {
			if(magnet.uri == uri) {
				magnet.shown |= shown;
				return;
			}
		}
		if(magnets.size() < maxMagnets) {
			magnets.push_back({ uri, shown });
		}
	}

	struct Context {
		QTextCharFormat format;
		QString link;
		string semanticId;
		/** Whether it is the name of a user. */
		bool name = false;
		bool timestampIconPending = false;
	};

	/** A picture that takes the place of the text in its tag, which it keeps for the clipboard; with a null image the text stays. */
	struct Picture {
		QImage image;
		QString name;
		int height = 0;
		QString text;
	};

	/** A size in pixels (of a picture in the line) at the zoom of the options. */
	int zoomed(int pixels) const {
		return std::max(1, static_cast<int>(std::lround(pixels * options.zoom / 100.0)));
	}

	QTextCursor& cursor;
	const MarkupOptions& options;
	/** The font of the view at the zoom: what the text is where nothing says otherwise. */
	QFont baseFont;
	/** How large emoji are, in percent of the text. */
	int emojiSize;
	std::vector<Context> contexts;
	/** The magnet links in the message, each one once. */
	std::vector<MagnetLink> magnets;
	/** Who wrote the message. */
	QString writer;
	unsigned suppressDepth = 0;
	std::vector<Picture> pictures;

	/** How many rows the tables have that are still to come. */
	std::deque<int> tableRows;
	QTextTable* table = nullptr;
	int tableColumns = 0, tableRow = -1, tableColumn = -1;

	string fontOf(int setting) const {
		return options.theme ? options.theme->fonts.at(setting) :
			SettingsManager::getInstance()->get(static_cast<SettingsManager::StrSetting>(setting));
	}

	int colorOfSetting(int setting) const {
		return options.theme ? options.theme->colors.at(setting) :
			SettingsManager::getInstance()->get(static_cast<SettingsManager::IntSetting>(setting));
	}

	Style userStyle(const string& styleId) const {
		if(options.theme) {
			const auto found = options.theme->liveUserStyles.find(styleId);
			if(found != options.theme->liveUserStyles.end()) return found->second;
		} else if(auto* manager = UserMatchManager::getInstance()) {
			return manager->getStyle(styleId);
		}
		return Style();
	}

	void setBackground(Context& context, const QColor& color) {
		// The view's own ground needs no paint of its own over it.
		if(color == options.background) {
			context.format.clearBackground();
		} else {
			context.format.setBackground(color);
		}
	}

	void setFontSetting(Context& context, const string& setting) {
		// A font replaces the weight, the slant and the effects of what was there.
		context.format.setFont(zoomedFont(fontOfSetting(qs(setting)), options.zoom));
		context.format.setVerticalAlignment(QTextCharFormat::AlignNormal);
		context.format.setBaselineOffset(0);
		context.format.clearProperty(QTextFormat::TextOutline);
		applyFontEffects(context.format, qs(setting));
	}

	/** A "#RRGGBB" of a style attribute; true if it was a color. */
	bool setColor(Context& context, bool foreground, const string& value) {
		const auto sharp = value.find('#');
		if(sharp == string::npos || value.size() < sharp + 7) {
			return false;
		}
		const QColor color(QString::fromLatin1(value.substr(sharp, 7).c_str()));
		if(!color.isValid()) {
			return false;
		}
		if(foreground) context.format.setForeground(color);
		else setBackground(context, color);
		return true;
	}

	void applyConfiguredStyle(Context& context, int fontSetting, int textSetting, int backgroundSetting) {
		const auto font = fontOf(fontSetting);
		if(!font.empty()) {
			setFontSetting(context, font);
		}
		context.format.setForeground(colorOf(colorOfSetting(textSetting)));
		setBackground(context, colorOf(colorOfSetting(backgroundSetting)));
	}

	bool applySemanticStyle(Context& context, const string& id) {
		using S = SettingsManager;
		if(id == "timestamp" || id == "messageTimestamp") {
			applyConfiguredStyle(context, S::CHAT_TIMESTAMP_FONT, S::CHAT_TIMESTAMP_COLOR, S::CHAT_TIMESTAMP_BG_COLOR);
		} else if(id == "ownTimestamp" || id == "ownMessageTimestamp") {
			applyConfiguredStyle(context, S::CHAT_OWN_TIMESTAMP_FONT, S::CHAT_OWN_TIMESTAMP_COLOR, S::CHAT_OWN_TIMESTAMP_BG_COLOR);
		} else if(id == "nick") {
			applyConfiguredStyle(context, S::CHAT_NICK_FONT, S::CHAT_NICK_COLOR, S::CHAT_NICK_BG_COLOR);
			if(fontOf(S::CHAT_NICK_FONT).empty()) context.format.setFontWeight(QFont::Bold);
		} else if(id == "ownNick") {
			applyConfiguredStyle(context, S::CHAT_OWN_NICK_FONT, S::CHAT_OWN_NICK_COLOR, S::CHAT_OWN_NICK_BG_COLOR);
			if(fontOf(S::CHAT_OWN_NICK_FONT).empty()) context.format.setFontWeight(QFont::Bold);
		} else if(id == "text") {
			applyConfiguredStyle(context, S::CHAT_TEXT_FONT, S::CHAT_TEXT_COLOR, S::CHAT_TEXT_BG_COLOR);
		} else if(id == "ownText") {
			applyConfiguredStyle(context, S::CHAT_OWN_TEXT_FONT, S::CHAT_OWN_TEXT_COLOR, S::CHAT_OWN_TEXT_BG_COLOR);
		} else if(id == "systemMessage") {
			applyConfiguredStyle(context, S::CHAT_SYSTEM_FONT, S::CHAT_SYSTEM_COLOR, S::CHAT_SYSTEM_BG_COLOR);
			if(fontOf(S::CHAT_SYSTEM_FONT).empty()) context.format.setFontItalic(true);
		} else if(id == "mention") {
			applyConfiguredStyle(context, S::CHAT_MENTION_FONT, S::CHAT_MENTION_COLOR, S::CHAT_MENTION_BG_COLOR);
			if(fontOf(S::CHAT_MENTION_FONT).empty()) context.format.setFontWeight(QFont::Bold);
		} else if(id == "log") {
			applyConfiguredStyle(context, S::LOG_FONT, S::LOG_COLOR, S::LOG_BG_COLOR);
		} else if(id == "systemLogVerbose") {
			applyConfiguredStyle(context, S::LOG_FONT, S::SYSTEM_LOG_VERBOSE_COLOR, S::LOG_BG_COLOR);
		} else if(id == "systemLogInfo") {
			applyConfiguredStyle(context, S::LOG_FONT, S::SYSTEM_LOG_INFO_COLOR, S::LOG_BG_COLOR);
		} else if(id == "systemLogWarning") {
			applyConfiguredStyle(context, S::LOG_FONT, S::SYSTEM_LOG_WARNING_COLOR, S::LOG_BG_COLOR);
		} else if(id == "systemLogError") {
			applyConfiguredStyle(context, S::LOG_FONT, S::SYSTEM_LOG_ERROR_COLOR, S::LOG_BG_COLOR);
		} else if(id == "systemLogArea") {
			applyConfiguredStyle(context, S::LOG_FONT, S::SYSTEM_LOG_AREA_COLOR, S::LOG_BG_COLOR);
			context.format.setFontWeight(QFont::Bold);
		} else if(id == "rtfStrike") {
			context.format.setFontStrikeOut(true);
		} else if(id == "rtfCode") {
			context.format.setFontFamilies({ QFontDatabase::systemFont(QFontDatabase::FixedFont).family() });
		} else if(id == "rtfQuote") {
			context.format.setFontItalic(true);
		} else if(id == "rtfTableHeader") {
			context.format.setFontWeight(QFont::Bold);
		} else if(id.compare(0, 10, "rtfHeading") == 0 && id.size() == 11 && id[10] >= '1' && id[10] <= '6') {
			context.format.setFontWeight(QFont::Bold);
			static const int percentages[] = { 0, 160, 145, 130, 120, 110, 100 };
			const auto size = context.format.fontPointSize() > 0 ? context.format.fontPointSize() : pointSize(baseFont);
			context.format.setFontPointSize(std::max(1.0, size * percentages[id[10] - '0'] / 100.0));
		}
		// A theme is the last word, including colors that are meant to be subtle.
		return id == "timestamp" || id == "messageTimestamp" || id == "ownTimestamp" || id == "ownMessageTimestamp" ||
			id == "nick" || id == "ownNick" || id == "text" || id == "ownText" || id == "systemMessage" ||
			id == "mention" || id == "log" || id.compare(0, 9, "systemLog") == 0;
	}

	void ensureContrast(Context& context) {
		const auto text = context.format.foreground().style() == Qt::NoBrush ? options.text : context.format.foreground().color();
		const auto ground = context.format.background().style() == Qt::NoBrush ? options.background : context.format.background().color();
		context.format.setForeground(readable(text, ground));
	}

	/** @param simple Whether the tag has no text in it (nor an end). */
	void startPicture(bool simple, const QImage& image, const QString& name, int height = 0) {
		if(!simple) {
			suppressDepth += !image.isNull();
			pictures.push_back({ image, name, height, QString() });
		} else if(!image.isNull() && suppressDepth == 0) {
			insertImage(image, name, height);
		}
	}

	void insertImage(const QImage& image, const QString& name, int height = 0, const QString& text = QString()) {
		auto* document = cursor.document();
		document->addResource(QTextDocument::ImageResource, QUrl(name), image);
		QTextImageFormat format;
		format.setName(name);
		if(height > 0) {
			format.setHeight(height);
			format.setWidth(image.height() > 0 ? height * static_cast<double>(image.width()) / image.height() : height);
		}
		format.setVerticalAlignment(QTextCharFormat::AlignMiddle);
		if(!text.isEmpty()) {
			format.setProperty(QTextFormat::ImageAltText, text);
		}
		// A picture in a link is a part of it.
		if(const auto& around = contexts.back().format; around.isAnchor()) {
			format.setAnchor(true);
			format.setAnchorHref(around.anchorHref());
		}
		cursor.insertImage(format);
	}

	void startTable(int columns) {
		if(table) {
			return;
		}
		tableColumns = columns;
		tableRow = -1;
		tableColumn = -1;
		QTextTableFormat format;
		format.setBorder(1);
		format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
		format.setBorderBrush(options.text.lighter(100));
		format.setCellPadding(3);
		format.setCellSpacing(0);
		if(cursor.position() > 0 && !cursor.atBlockStart()) {
			cursor.insertText(QString(QChar::LineSeparator), contexts.back().format);
		}
		// (All rows at once: Qt goes through the whole table for each one that is added.)
		table = cursor.insertTable(tableRows.empty() ? 1 : std::max(tableRows.front(), 1), columns, format);
		if(!tableRows.empty()) {
			tableRows.pop_front();
		}
	}

	void startRow() {
		if(!table) {
			return;
		}
		++tableRow;
		tableColumn = -1;
	}

	void startCell() {
		if(!table || tableRow < 0 || tableRow >= table->rows()) {
			return;
		}
		++tableColumn;
		if(tableColumn < tableColumns) {
			cursor.setPosition(table->cellAt(tableRow, tableColumn).firstPosition());
		}
	}

	void endTable() {
		if(!table) {
			return;
		}
		table = nullptr;
		tableColumns = 0;
		cursor.movePosition(QTextCursor::End);
	}
};

} // namespace

QColor readable(const QColor& color, const QColor& ground) {
	const auto background = luminance(ground);
	const auto foreground = luminance(color);
	const auto high = std::max(background, foreground);
	const auto low = std::min(background, foreground);
	if((high + 0.05) / (low + 0.05) < 3.0) {
		const auto blackContrast = (background + 0.05) / 0.05;
		const auto whiteContrast = 1.05 / (background + 0.05);
		return blackContrast >= whiteContrast ? QColor(0, 0, 0) : QColor(255, 255, 255);
	}
	return color;
}

QString nickIn(const QString& shown) {
	const auto name = shown.trimmed();
	if(name.size() > 2 && name.startsWith(QLatin1Char('<')) && name.endsWith(QLatin1Char('>'))) {
		return name.mid(1, name.size() - 2);
	}
	return name.startsWith(QLatin1String("* ")) ? name.mid(2).trimmed() : name;
}

QString mediaName(const std::string& uri) {
	return QStringLiteral("nox-media:") + qs(uri);
}

void insertMarkup(QTextCursor& cursor, const std::string& markup, const MarkupOptions& options) {
	static const std::string tableTag = "<span id=\"rtfTable";
	std::deque<int> tableRows;
	for(auto i = markup.find(tableTag); i != string::npos; i = markup.find(tableTag, i)) {
		i += tableTag.size();
		if(markup[i] == '"') {
			tableRows.push_back(0);
		} else if(!tableRows.empty() && markup.compare(i, 4, "Row\"") == 0) {
			++tableRows.back();
		}
	}
	cursor.beginEditBlock();
	Parser parser(cursor, options, std::move(tableRows));
	try {
		SimpleXMLReader(&parser).parse(markup);
		parser.finish();
	} catch(const SimpleXMLException& e) {
		cursor.insertText(qs(e.getError()));
	}
	cursor.endEditBlock();
}

std::string systemMarkup(const std::string& text, long long time) {
	string tmp;
	Tagger tags(text);
	ChatMessage::format(tags, tmp);
	return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">"
		"<span id=\"timestamp\">" + SimpleXML::escape("[" + Util::getShortTimeString(static_cast<time_t>(time)) + "]", tmp, false) + "</span> "
		"<span id=\"text\">" + tags.merge(tmp) + "</span></span>";
}

std::string plainMarkup(const std::string& text) {
	string tmp;
	Tagger tags(text);
	ChatMessage::format(tags, tmp);
	return "<span id=\"systemMessage\" style=\"white-space: pre-wrap;\">" + tags.merge(tmp) + "</span>";
}

} // namespace nox
