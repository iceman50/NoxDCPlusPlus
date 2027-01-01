/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "EmojiText.h"

#include <algorithm>
#include <iterator>

#include <QFontDatabase>
#include <QStringList>

namespace nox {

namespace {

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

} // namespace

const QString& emojiFamily() {
	static const auto family = [] {
		const auto all = QFontDatabase::families();
		for(const auto* const part : { "color emoji", "segoe ui emoji", "twemoji", "joypixels", "emoji" }) {
			const auto found = std::find_if(all.begin(), all.end(), [part](const QString& name) { return name.contains(QLatin1String(part), Qt::CaseInsensitive); });
			if(found != all.end()) {
				return *found;
			}
		}
		return QString();
	}();
	return family;
}

QFont emojiFont(QFont font) {
	if(!emojiFamily().isEmpty()) {
		font.setFamilies({ emojiFamily() });
		font.setStyleStrategy(QFont::NoFontMerging);
	}
	return font;
}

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

} // namespace nox
