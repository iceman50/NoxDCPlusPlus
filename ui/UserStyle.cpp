/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "UserStyle.h"

#include "Core.h"
#include "Convert.h"

#include <algorithm>
#include <cmath>

#include <QColor>
#include <QFontInfo>
#include <QGuiApplication>
#include <QHash>
#include <QPalette>
#include <QStringList>
#include <QTextCharFormat>

#include <dcpp/core/version.h>
#include <dcpp/message/FontStyle.h>
#include <dcpp/user/UserMatch.h>
#include <dcpp/user/UserMatchManager.h>

namespace nox {

using namespace dcpp;

QFont fontOfSetting(const QString& text) {
	static QHash<QString, QFont> made;
	const auto found = made.constFind(text);
	if(found != made.constEnd()) {
		return found.value();
	}

	QFont font = QGuiApplication::font();
	const auto fields = text.split(QLatin1Char(','));
	if(fields.size() >= 4) {
		const auto face = fields[0].trimmed();
		if(!face.isEmpty()) {
			font.setFamily(face);
		}
		// The height is in pixels of a 96 dpi screen, and negative for the height of the characters.
		const auto height = std::min<qlonglong>(std::abs(fields[1].toInt() + 0LL), 200);
		if(height > 0) {
			font.setPointSizeF(height * 72.0 / 96.0);
		}
		const int weight = fields[2].toInt();
		if(weight > 0) {
			font.setWeight(static_cast<QFont::Weight>(std::clamp(weight, 1, 1000)));
		}
		font.setItalic(fields[3].toInt() != 0);
	}
	const auto effects = FontStyle::decode(ss(text));
	font.setUnderline(effects.underline != 0);
	font.setStrikeOut(effects.strike != 0);
	font.setCapitalization((effects.effects & FontStyle::AllCaps) ? QFont::AllUppercase :
		(effects.effects & FontStyle::SmallCaps) ? QFont::SmallCaps : QFont::MixedCase);
	if(effects.spacing != 0) {
		// the spacing is in twentieths of a point; Qt's absolute spacing is in pixels
		font.setLetterSpacing(QFont::AbsoluteSpacing, effects.spacing / 20.0 * 96.0 / 72.0);
	}

	made.insert(text, font);
	return font;
}

void applyFontEffects(QTextCharFormat& format, const QString& setting) {
	const auto effects = FontStyle::decode(ss(setting));
	if(effects.script != 0) {
		format.setVerticalAlignment(effects.script > 0 ? QTextCharFormat::AlignSuperScript : QTextCharFormat::AlignSubScript);
	} else if(effects.offset != 0) {
		// the offset is in half points, raised when positive; Qt's is a share of the height of the font
		const double points = format.font().pointSizeF() > 0 ? format.font().pointSizeF() : 10.0;
		format.setBaselineOffset(effects.offset / 2.0 / points * 100.0);
	}
}

qreal pointSize(const QFont& font) {
	return font.pointSizeF() > 0 ? font.pointSizeF() : QFontInfo(font).pointSizeF();
}

QString settingOfFont(const QFont& font) {
	const int height = -static_cast<int>(std::floor(pointSize(font) * 96.0 / 72.0 + 0.5));
	const auto fields = font.family() + QLatin1Char(',') + QString::number(height) + QLatin1Char(',') +
		QString::number(static_cast<int>(font.weight())) + QLatin1Char(',') + QString::number(font.italic() ? 1 : 0) +
		QStringLiteral(",1");
	FontStyle effects;
	effects.underline = font.underline() ? 1 : 0;
	effects.strike = font.strikeOut() ? 1 : 0;
	return qs(effects.encode(ss(fields)));
}

namespace {

/** A color moved by `mod` in one channel; what does not fit into 0..255 is taken from the other two (the Windows
program's ColorUtil). */
int moved(int red, int green, int blue, int channel, int mod) {
	int values[3] = { red, green, blue };
	values[channel] += mod;
	const int a = (channel + 1) % 3, b = (channel + 2) % 3;
	if(values[channel] < 0) {
		const int delta = -values[channel];
		values[channel] = 0;
		values[a] = std::min(255, values[a] + delta);
		values[b] = std::min(255, values[b] + delta);
	} else if(values[channel] > 255) {
		const int delta = values[channel] - 255;
		values[channel] = 255;
		values[a] = std::max(0, values[a] - delta);
		values[b] = std::max(0, values[b] - delta);
	}
	// A color of the core: 0x00BBGGRR.
	return values[0] | (values[1] << 8) | (values[2] << 16);
}

} // namespace

void ensureUserMatching() {
	auto* manager = UserMatchManager::getInstance();
	const auto here = manager->checkPredef();
	if(here.first && here.second) {
		return;
	}
	auto list = manager->getList();
	const auto text = QGuiApplication::palette().color(QPalette::Text);

	if(!here.first) {
		UserMatch matcher;
		matcher.setFlag(UserMatch::PREDEFINED);
		matcher.setFlag(UserMatch::FAVS);
		matcher.name = std::string("Favorite users (added by ") + APPNAME + ")";
		QFont bold = QGuiApplication::font();
		bold.setBold(true);
		matcher.style.font = ss(settingOfFont(bold));
		matcher.style.textColor = moved(text.red(), text.green(), text.blue(), 0, 127); // more red
		list.push_back(std::move(matcher));
	}
	if(!here.second) {
		UserMatch matcher;
		matcher.setFlag(UserMatch::PREDEFINED);
		matcher.setFlag(UserMatch::OPS);
		matcher.name = std::string("Operators (added by ") + APPNAME + ")";
		matcher.style.textColor = moved(text.red(), text.green(), text.blue(), 2, 127); // more blue
		list.push_back(std::move(matcher));
	}
	manager->setList(std::move(list));
}

} // namespace nox
