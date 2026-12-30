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

// How the program looks, as the Windows program's AppAppearance and dwt::Appearance do it: the mode (follow the
// system, light, or dark), the seven colors of the interface (THEME_*_COLOR), the main font, and the defaults of the
// colors of the content (chat, logs, lists) that follow from them. Whatever draws content asks here, and redraws on
// changed().

#pragma once

#include <optional>

#include <QColor>
#include <QFont>
#include <QObject>
#include <QPalette>

namespace nox {

class Appearance : public QObject {
	Q_OBJECT

public:
	static Appearance& instance();

	/** Reads the settings and applies them; the first call also takes the style. Needs the core's settings and the
	 * application. */
	void start();

	/** The settings changed (a theme was applied, the mode was changed, the main font was changed): apply them again and
	 * tell everyone. */
	void refresh();

	/** Whether the interface is drawn dark. */
	bool isDark() const { return dark; }
	/** Whether the colors of the interface come from the theme's palette (the dark mode, or the system's when it is dark)
	 * and not from the platform. */
	bool isCustom() const { return custom; }
	/** Whether the system is set to a high contrast: everything has its colors then, whatever the settings say (only on Windows). */
	bool isHighContrast() const { return contrast.has_value(); }

	/** The style everything is drawn with (as QStyleFactory knows it), for a widget that has one of its own on top of it. */
	static QString styleName();

	/** The font a font setting asks for, or the application's font when it is empty. */
	static QFont font(int setting);
	/** The color of a color setting (SettingsManager::IntSetting). */
	static QColor color(int setting);

	/** The color of the edges of fields, lists, check boxes, radio buttons and menus in the dark appearance (the border of
	 * the theme, as in the Windows program); not valid in the light one, where the style makes them itself. */
	QColor edgeColor() const { return edge; }

	/** The color of text and of the ground of the content, the way the settings have them. */
	QColor textColor() const;
	QColor backgroundColor() const;

	/** What the lists, the chats and the fields in the windows are drawn with in the light appearance: the colors of the content
	 * when the settings have others than the platform, for example those of a dark theme that was chosen before. They stay in
	 * the light mode of the Windows program too. It has no colors when there is nothing to change; in the dark appearance the
	 * application's palette has them. */
	QPalette contentPalette() const { return content; }

	/** How much larger or smaller than the fonts of the settings the text of the chats is drawn, in percent (Ctrl and the
	 * wheel of the mouse in a chat). One size for all chats, as the zoom of a browser is for its pages. */
	static constexpr int minChatZoom = 50, maxChatZoom = 300, chatZoomStep = 10;
	int chatZoom() const { return zoom; }
	/** Sets it (kept within the limits) and tells the chats, which draw themselves again. A window that keeps it for the
	 * next start listens to chatZoomChanged(). */
	void setChatZoom(int percent);

Q_SIGNALS:
	void changed();
	void chatZoomChanged(int percent);

private:
	Appearance() = default;

	void applyDefaults();
	void apply();

	int zoom = 100;
	bool started = false;
	bool dark = false;
	bool custom = false;
	QColor edge;
	QPalette content;
	std::optional<QPalette> contrast;
	QFont platformFont;
	QPalette platformPalette;
};

} // namespace nox
