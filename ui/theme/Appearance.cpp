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
#include "Platform.h"
#include "ThemeManager.h"
#include "UserStyle.h"

#include <algorithm>
#include <utility>

#include <QApplication>
#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QProxyStyle>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>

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

/** Fusion with three changes, all to have it as the older Windows program has it.

There is room between the rows of lists: Fusion makes a row without an icon as high as its font, and the rows of a list
with one a different height than those of the next list.

In the dark appearance fields, lists, check boxes, radio buttons and menus have edges in the color of the theme's borders.
Fusion takes the ground of the window for them and makes it darker, and on a window that is dark already nobody sees that:
an empty field is just a gap, and of a radio button that is not chosen only the text is left. Fusion gets a palette with
another ground from here, for these parts only, that becomes the color of the border when it is made darker.

In the light appearance a scroll bar looks the same everywhere, also where the list or the chat that it moves has colors of its
own (contentPalette). */
class ProgramStyle : public QProxyStyle {
public:
	using QProxyStyle::QProxyStyle;

	void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override {
		const auto draw = [&](const QStyleOption* with) { QProxyStyle::drawPrimitive(element, with, painter, widget); };
		switch(element) {
		case PE_Frame:
		case PE_FrameLineEdit:
			withEdges<QStyleOptionFrame>(option, 140, draw);
			break;
		case PE_IndicatorCheckBox:
			withEdges<QStyleOptionButton>(option, 140 * 110 / checkBoxLighter(), draw);
			break;
		case PE_IndicatorRadioButton:
			withEdges<QStyleOptionButton>(option, 150, draw);
			break;
		case PE_PanelMenu:
			withEdges<QStyleOption>(option, 160, draw);
			break;
		default:
			draw(option);
			break;
		}
	}

	void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override {
		const auto draw = [&](const QStyleOption* with) { QProxyStyle::drawControl(element, with, painter, widget); };
		if(element == CE_ProgressBarGroove) {
			withEdges<QStyleOptionProgressBar>(option, 140, draw);
		} else {
			draw(option);
		}
	}

	void drawComplexControl(ComplexControl control, const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const override {
		const auto draw = [&](const QStyleOptionComplex* with) { QProxyStyle::drawComplexControl(control, with, painter, widget); };
		const auto* box = control == CC_ComboBox ? qstyleoption_cast<const QStyleOptionComboBox*>(option) : nullptr;
		if(control == CC_SpinBox) {
			withEdges<QStyleOptionSpinBox>(option, 140, draw);
		} else if(box && box->editable) {
			// (one that cannot be written in is drawn as a button, which stands out by its ground)
			withEdges<QStyleOptionComboBox>(option, 140, draw);
		} else if(const auto* bar = qstyleoption_cast<const QStyleOptionSlider*>(option); bar && control == CC_ScrollBar && !Appearance::instance().isCustom()) {
			QStyleOptionSlider copy(*bar);
			copy.palette = QApplication::palette();
			copy.palette.setCurrentColorGroup(bar->palette.currentColorGroup());
			// (Without the widget: with it Fusion looks at the ground of the list, too.)
			QProxyStyle::drawComplexControl(control, &copy, painter, nullptr);
		} else {
			draw(option);
		}
	}

	QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const override {
		auto result = QProxyStyle::sizeFromContents(type, option, size, widget);
		if(type == CT_ItemViewItem && option) {
			result.setHeight(std::max(result.height(), option->fontMetrics.height() + 5));
		}
		return result;
	}

private:
	/** What Fusion makes the edge of a check box lighter by, in percent: 110, but newer versions of Qt do more on a dark desktop. So a
	check box is drawn, in a window whose edges have the value 100. */
	int checkBoxLighter() const {
		const auto now = QGuiApplication::styleHints()->colorScheme();
		if(!lighter || now != lighterFor) {
			lighterFor = now;
			QImage image(16, 16, QImage::Format_RGB32);
			image.fill(Qt::black);
			QStyleOptionButton option;
			option.rect = image.rect();
			option.state = State_Enabled | State_Off;
			option.palette.setColor(QPalette::Window, QColor(140, 140, 140));
			QPainter painter(&image);
			QProxyStyle::drawPrimitive(PE_IndicatorCheckBox, &option, &painter, nullptr);
			painter.end();
			lighter = std::max(image.pixelColor(8, 0).value(), 100);
		}
		return lighter;
	}

	/** Draws with a copy of the option that has the edges of the dark appearance, or with the option itself when there are
	none. `darker` is what Fusion makes the ground of the window darker by for this part, in percent (lighter when it is below 100). */
	template<typename Option, typename Base, typename Draw>
	void withEdges(const Base* option, int darker, Draw draw) const {
		const auto* known = qstyleoption_cast<const Option*>(option);
		if(!known || !Appearance::instance().edgeColor().isValid()) {
			draw(option);
			return;
		}
		Option copy(*known);
		copy.palette = withEdges(known->palette, darker);
		draw(&copy);
	}

	QPalette withEdges(const QPalette& palette, int darker) const {
		const auto color = Appearance::instance().edgeColor();
		if(color != edge) {
			edge = color;
			edged.clear();
		}
		// They are kept: Fusion keeps pictures of what it draws, and finds them by the palette.
		const auto key = std::make_pair(palette.cacheKey(), darker);
		auto known = edged.constFind(key);
		if(known == edged.constEnd()) {
			if(edged.size() >= 64) {
				edged.clear();
			}
			auto made = palette;
			made.setColor(QPalette::Window, edge.lighter(darker));
			made.setColor(QPalette::Disabled, QPalette::Window, mixed(edge, QApplication::palette().color(QPalette::Window), 80).lighter(darker));
			known = edged.insert(key, made);
		}
		auto result = *known;
		result.setCurrentColorGroup(palette.currentColorGroup());
		return result;
	}

	mutable QColor edge;
	mutable QHash<std::pair<qint64, int>, QPalette> edged;
	mutable int lighter = 0;
	mutable Qt::ColorScheme lighterFor = Qt::ColorScheme::Unknown;
};

/** The style that everything is drawn with, unless the environment of the user asks for another one. */
const auto programStyle = QStringLiteral("Fusion");

bool styleAskedFor() {
	return !qEnvironmentVariableIsEmpty("QT_STYLE_OVERRIDE");
}

} // namespace

QString Appearance::styleName() {
	return styleAskedFor() ? qEnvironmentVariable("QT_STYLE_OVERRIDE") : programStyle;
}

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
	// for by the user's environment (QT_STYLE_OVERRIDE) stays.
	if(!styleAskedFor()) {
		if(auto* fusion = QStyleFactory::create(programStyle)) {
			QApplication::setStyle(new ProgramStyle(fusion));
		}
	}
	platformPalette = QApplication::style()->standardPalette();
	// Follow the system when it turns dark or light.
	QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
		if(SETTING(THEME_MODE) == SettingsManager::THEME_SYSTEM) {
			refresh();
		}
	});
	platform::watchContrast(this, [this] {
		if(platform::contrastColors() != contrast) {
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
#ifdef _WIN32
	} else if(mode == SettingsManager::THEME_DARK) {
		// The title bars go by this. (With the colors of a theme that is light all the same, Qt leaves them light.)
		hints->setColorScheme(Qt::ColorScheme::Dark);
#endif
	} else {
		hints->unsetColorScheme();
	}
	const bool systemDark = hints->colorScheme() == Qt::ColorScheme::Dark;
	contrast = platform::contrastColors();
	custom = !contrast && (mode == SettingsManager::THEME_DARK || (mode == SettingsManager::THEME_SYSTEM && systemDark));

	const auto standard = contrast ? *contrast : QApplication::style()->standardPalette();
	const auto stored = storedPalette();
	// The colors of the content are the ones of the settings, and these of the appearance where the settings have none. (They are
	// the defaults before anything asks: what the appearance before this one left there would make a color that is set look like
	// one that is not, once.)
	auto* settings = SettingsManager::getInstance();
	const auto defaultGround = custom ? colorOf(stored.background) : standard.color(QPalette::Base);
	const auto defaultText = custom ? colorOf(stored.text) : standard.color(QPalette::Text);
	settings->setDefault(SettingsManager::BACKGROUND_COLOR, colorRefOf(defaultGround));
	settings->setDefault(SettingsManager::TEXT_COLOR, colorRefOf(defaultText));
	const auto ground = backgroundColor(), contentText = textColor();

	content = QPalette();
	if(!custom) {
		if(ground != defaultGround || contentText != defaultText) {
			content.setColor(QPalette::Base, ground);
			content.setColor(QPalette::AlternateBase, mixed(ground, contentText, 14));
			content.setColor(QPalette::Text, contentText);
			content.setColor(QPalette::PlaceholderText, mixed(contentText, ground, 110));
			content.setColor(QPalette::Disabled, QPalette::Text, mixed(contentText, ground, 110));
		}
		dark = !isLight(standard.color(QPalette::Window));
		// (With a high contrast Fusion draws the edges in the color of the text.)
		edge = dark && !contrast ? mixed(standard.color(QPalette::Window), standard.color(QPalette::WindowText), 50) : QColor();
		QApplication::setPalette(standard);
	} else {
		const auto background = colorOf(stored.background), surface = colorOf(stored.surface), text = colorOf(stored.text),
			disabled = colorOf(stored.disabledText), border = colorOf(stored.border), accent = colorOf(stored.accent),
			highlightText = colorOf(stored.highlightText);

		QPalette palette;
		palette.setColor(QPalette::Window, background);
		palette.setColor(QPalette::WindowText, text);
		// (the ground of lists, chats and fields is the content's)
		palette.setColor(QPalette::Base, ground);
		palette.setColor(QPalette::AlternateBase, mixed(ground, contentText, 14));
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
		// (before the palette, with which everything draws itself again)
		dark = !isLight(background);
		edge = dark ? border : QColor();
		QApplication::setPalette(palette);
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
	// ground, as in AppAppearance::initStyleDefaults of the older Windows program.
	auto* settings = SettingsManager::getInstance();
	const auto text = textColor(), ground = backgroundColor();
	const int textRef = colorRefOf(text), groundRef = colorRefOf(ground);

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

namespace {
/** The color of a setting that has none when it is negative. */
QColor colorOrDefault(SettingsManager::IntSetting setting) {
	auto* settings = SettingsManager::getInstance();
	const int value = settings->get(setting);
	return colorOf(value >= 0 ? value : settings->getDefault(setting));
}
} // namespace

QColor Appearance::textColor() const {
	return contrast ? contrast->color(QPalette::Text) : colorOrDefault(SettingsManager::TEXT_COLOR);
}

QColor Appearance::backgroundColor() const {
	return contrast ? contrast->color(QPalette::Base) : colorOrDefault(SettingsManager::BACKGROUND_COLOR);
}

} // namespace nox
