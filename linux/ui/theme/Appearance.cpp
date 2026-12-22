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

#include "Appearance.h"

#include "Convert.h"
#include "IconPacks.h"
#include "ThemeManager.h"
#include "UserStyle.h"

#include <algorithm>

#include <QApplication>
#include <QGuiApplication>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

using dcpp::SettingsManager;

namespace {

QColor mixed(const QColor& base, const QColor& overlay, int weight) {
	return colorOf(blendColors(colorRefOf(base), colorRefOf(overlay), weight));
}

bool isLight(const QColor& color) {
	return color.red() * 299 + color.green() * 587 + color.blue() * 114 >= 128000;
}

ThemePalette storedPalette() {
	ThemePalette palette;
	palette.background = SETTING(THEME_BACKGROUND_COLOR);
	palette.surface = SETTING(THEME_SURFACE_COLOR);
	palette.text = SETTING(THEME_TEXT_COLOR);
	palette.disabledText = SETTING(THEME_DISABLED_TEXT_COLOR);
	palette.border = SETTING(THEME_BORDER_COLOR);
	palette.accent = SETTING(THEME_ACCENT_COLOR);
	palette.highlightText = SETTING(THEME_HIGHLIGHT_TEXT_COLOR);
	return palette;
}

} // namespace

Appearance& Appearance::instance() {
	static Appearance value;
	return value;
}

void Appearance::start() {
	if(started) {
		return;
	}
	started = true;
	platformFont = QGuiApplication::font();
	// One style, whatever the desktop would have chosen, so that a palette is drawn the same everywhere. A style asked
	// for by the user's environment (QT_STYLE_OVERRIDE, -style) stays.
	if(qEnvironmentVariableIsEmpty("QT_STYLE_OVERRIDE")) {
		if(auto* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
			QApplication::setStyle(fusion);
		}
	}
	platformPalette = QApplication::style()->standardPalette();
	// Follow the system when it turns dark or light.
	QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
		if(SETTING(THEME_MODE) == SettingsManager::THEME_SYSTEM) {
			refresh();
		}
	});
	apply();
	applyDefaults();
}

void Appearance::refresh() {
	if(!started) {
		start();
		return;
	}
	apply();
	applyDefaults();
	Q_EMIT changed();
}

void Appearance::apply() {
	auto* hints = QGuiApplication::styleHints();
	const int mode = SETTING(THEME_MODE);
	if(mode == SettingsManager::THEME_LIGHT) {
		hints->setColorScheme(Qt::ColorScheme::Light);
	} else {
		hints->unsetColorScheme();
	}
	const bool systemDark = hints->colorScheme() == Qt::ColorScheme::Dark;
	custom = mode == SettingsManager::THEME_DARK || (mode == SettingsManager::THEME_SYSTEM && systemDark);

	if(!custom) {
		const auto standard = QApplication::style()->standardPalette();
		QApplication::setPalette(standard);
		dark = !isLight(standard.color(QPalette::Window));
	} else {
		const auto stored = storedPalette();
		const auto background = colorOf(stored.background), surface = colorOf(stored.surface), text = colorOf(stored.text),
			disabled = colorOf(stored.disabledText), border = colorOf(stored.border), accent = colorOf(stored.accent),
			highlightText = colorOf(stored.highlightText);
		// The ground of lists, chat and fields is the content's.
		const auto content = SETTING(BACKGROUND_COLOR) >= 0 && !SettingsManager::getInstance()->isDefault(SettingsManager::BACKGROUND_COLOR)
			? colorOf(SETTING(BACKGROUND_COLOR)) : background;
		const auto contentText = !SettingsManager::getInstance()->isDefault(SettingsManager::TEXT_COLOR)
			? colorOf(SETTING(TEXT_COLOR)) : text;

		QPalette palette;
		palette.setColor(QPalette::Window, background);
		palette.setColor(QPalette::WindowText, text);
		palette.setColor(QPalette::Base, content);
		palette.setColor(QPalette::AlternateBase, mixed(content, contentText, 14));
		palette.setColor(QPalette::ToolTipBase, surface);
		palette.setColor(QPalette::ToolTipText, text);
		palette.setColor(QPalette::PlaceholderText, disabled);
		palette.setColor(QPalette::Text, contentText);
		palette.setColor(QPalette::Button, surface);
		palette.setColor(QPalette::ButtonText, text);
		palette.setColor(QPalette::BrightText, highlightText);
		palette.setColor(QPalette::Light, mixed(surface, text, 40));
		palette.setColor(QPalette::Midlight, mixed(surface, text, 20));
		palette.setColor(QPalette::Mid, border);
		palette.setColor(QPalette::Dark, mixed(border, QColor(Qt::black), 110));
		palette.setColor(QPalette::Shadow, QColor(Qt::black));
		palette.setColor(QPalette::Highlight, accent);
		palette.setColor(QPalette::HighlightedText, highlightText);
		palette.setColor(QPalette::Link, mixed(accent, text, 64));
		palette.setColor(QPalette::LinkVisited, mixed(accent, text, 128));
		palette.setColor(QPalette::Accent, accent);
		for(const auto role: { QPalette::WindowText, QPalette::Text, QPalette::ButtonText }) {
			palette.setColor(QPalette::Disabled, role, disabled);
		}
		palette.setColor(QPalette::Disabled, QPalette::Highlight, border);
		palette.setColor(QPalette::Disabled, QPalette::HighlightedText, disabled);
		QApplication::setPalette(palette);
		dark = !isLight(background);
	}

	const auto asked = SETTING(MAIN_FONT);
	if(asked.empty()) {
		QApplication::setFont(platformFont);
	} else {
		QApplication::setFont(fontOfSetting(qs(asked)));
	}
	// The automatic icon package follows the appearance.
	IconPacks::setDarkMode(dark);
}

void Appearance::applyDefaults() {
	// What the content (chat, logs, the links) is drawn with when nothing was chosen follows from the text and the
	// ground, as in AppAppearance::initStyleDefaults of the Windows program.
	auto* settings = SettingsManager::getInstance();
	const auto palette = QApplication::palette();
	const auto text = palette.color(QPalette::Text);
	const auto ground = palette.color(QPalette::Base);
	const int textRef = colorRefOf(text), groundRef = colorRefOf(ground);
	settings->setDefault(SettingsManager::TEXT_COLOR, textRef);
	settings->setDefault(SettingsManager::BACKGROUND_COLOR, groundRef);

	int hue, saturation, lightness;
	{
		// The hue the text has, shifted for the links (a third of a turn of 240 is 60; of 360, 90).
		const auto hsl = text.toHsl();
		hue = std::max(hsl.hslHue(), 0);
		const auto link = QColor::fromHsl((hue + 90) % 360, 128, 128);
		settings->setDefault(SettingsManager::LINK_COLOR, colorRefOf(link));
		const auto log = QColor::fromHsl(hue, hsl.hslSaturation() / 2, 128);
		settings->setDefault(SettingsManager::LOG_COLOR, colorRefOf(log));
		saturation = hsl.hslSaturation();
		lightness = hsl.lightness();
	}
	settings->setDefault(SettingsManager::LINK_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::LOG_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::SYSTEM_LOG_VERBOSE_COLOR, SETTING(LOG_COLOR));
	settings->setDefault(SettingsManager::SYSTEM_LOG_INFO_COLOR, colorRefOf(QColor(0, 120, 215)));
	settings->setDefault(SettingsManager::SYSTEM_LOG_WARNING_COLOR, colorRefOf(QColor(210, 125, 0)));
	settings->setDefault(SettingsManager::SYSTEM_LOG_ERROR_COLOR, colorRefOf(QColor(210, 45, 45)));
	settings->setDefault(SettingsManager::SYSTEM_LOG_AREA_COLOR, SETTING(LINK_COLOR));
	settings->setDefault(SettingsManager::CHAT_TEXT_COLOR, textRef);
	settings->setDefault(SettingsManager::CHAT_TEXT_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::CHAT_TIMESTAMP_COLOR, SETTING(LOG_COLOR));
	settings->setDefault(SettingsManager::CHAT_TIMESTAMP_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::CHAT_NICK_COLOR, SETTING(LINK_COLOR));
	settings->setDefault(SettingsManager::CHAT_NICK_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::CHAT_OWN_TEXT_COLOR, textRef);
	settings->setDefault(SettingsManager::CHAT_OWN_TEXT_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::CHAT_OWN_TIMESTAMP_COLOR, SETTING(LOG_COLOR));
	settings->setDefault(SettingsManager::CHAT_OWN_TIMESTAMP_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::CHAT_OWN_NICK_COLOR, SETTING(LINK_COLOR));
	settings->setDefault(SettingsManager::CHAT_OWN_NICK_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::CHAT_SYSTEM_BG_COLOR, groundRef);
	settings->setDefault(SettingsManager::CHAT_SYSTEM_COLOR, colorRefOf(QColor::fromHsl((hue + 45) % 360,
		std::max(160 * 255 / 240, saturation), lightness)));
	// (the core gives the mention colors a default in its Windows part only)
	settings->setDefault(SettingsManager::CHAT_MENTION_COLOR, colorRefOf(QColor(0, 0, 0)));
	settings->setDefault(SettingsManager::CHAT_MENTION_BG_COLOR, colorRefOf(QColor(255, 224, 128)));
}

void Appearance::setChatZoom(int percent) {
	percent = std::clamp(percent, minChatZoom, maxChatZoom);
	if(percent != zoom) {
		zoom = percent;
		Q_EMIT chatZoomChanged(zoom);
	}
}

QFont Appearance::font(int setting) {
	const auto text = SettingsManager::getInstance()->get(static_cast<SettingsManager::StrSetting>(setting));
	return text.empty() ? QApplication::font() : fontOfSetting(qs(text));
}

QColor Appearance::color(int setting) {
	return colorOf(SettingsManager::getInstance()->get(static_cast<SettingsManager::IntSetting>(setting)));
}

QColor Appearance::textColor() const {
	return color(SettingsManager::TEXT_COLOR);
}

QColor Appearance::backgroundColor() const {
	return color(SettingsManager::BACKGROUND_COLOR);
}

} // namespace nox
