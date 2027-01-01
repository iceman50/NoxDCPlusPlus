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

// A complete application theme, the same as the older Windows program's: the palette of the interface, the fonts and colors
// of the content, and the styles of the user matching rules. The files are the same too (Themes/*.xml, <DCPlusPlusTheme>),
// so a theme made on one system loads on the other. Colors are the core's: 0x00BBGGRR.
//
// Not for headers with a Q_OBJECT: it includes core headers.

#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <dcpp/user/UserMatch.h>

namespace nox {

/** The seven colors the interface is drawn with. */
struct ThemePalette {
	int background = 0, surface = 0, text = 0, disabledText = 0, border = 0, accent = 0, highlightText = 0;

	bool operator==(const ThemePalette& other) const;
};

/** `base` and `overlay` mixed, `weight` (0-255) of the overlay. */
int blendColors(int base, int overlay, int weight);

class ThemeManager {
public:
	struct Theme {
		Theme(const std::string& name, const ThemePalette& palette, const std::string& path = std::string());

		std::string name;
		ThemePalette palette;
		/** The file it was read from; empty for a built-in one. */
		std::string path;
		/** Font settings (SettingsManager::StrSetting) to their values; an empty value is the default. */
		std::map<int, std::string> fonts;
		/** Color settings (SettingsManager::IntSetting) to their values; -1 is the default. */
		std::map<int, int> colors;
		/** By the name of the matching rule and its occurrence: 0 for a style meant for every rule of that name, else the
		 * 1-based order of rules with the same name. */
		std::map<std::pair<std::string, unsigned>, dcpp::Style> userStyles;
		/** By session identity of a rule: the styles of a draft, for the preview. Never written to a file. */
		std::map<std::string, dcpp::Style> liveUserStyles;

		void captureUserStyles(const std::vector<dcpp::UserMatch>& matches);
		void applyUserStyles(std::vector<dcpp::UserMatch>& matches) const;
	};

	/** The settings a theme holds: the 14 fonts and the 31 colors of the content. */
	static const std::vector<int>& fontSettings();
	static const std::vector<int>& colorSettings();

	/** A theme of what the settings hold now. */
	static Theme capture();
	/** Put a theme into the settings (and the user matching rules). Sets the mode to the theme's own palette. */
	static void apply(const Theme& theme, bool updateUsers = true);
	static bool isCurrent(const Theme& theme);

	/** Where the user's themes are. */
	static std::string getDirectory();
	/** The built-in themes, then the ones of the program's folder and the user's, by name. */
	static std::vector<Theme> getThemes();
	/** Throws dcpp::Exception for a file that is not a theme. */
	static Theme load(const std::string& path);
	static std::string getImportPath(const std::string& source);
	/** Copies a theme file (after reading it, to see that it is one) into the user's folder; returns where it went. */
	static std::string importTheme(const std::string& source);
	/** Writes a theme; returns the path (with ".xml" added when it had no extension). */
	static std::string saveTheme(const std::string& target, const Theme& theme);

	/** The palette of the dark default theme. */
	static ThemePalette defaultPalette();
};

} // namespace nox
