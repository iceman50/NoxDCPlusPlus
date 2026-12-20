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

// The theme: the mode (follow the system, light or dark), the theme presets, and the fonts and colors of the interface,
// the lists, the chat and the user matching definitions, with a live chat preview (win32/frames/experimental/ThemesTab).
// Edits apply shortly after they are made, as a theme repaints the whole client.

#pragma once

#include "ExperimentalTab.h"

#include <memory>

class QCheckBox;
class QComboBox;
class QPushButton;
class QTextEdit;
class QTreeWidget;
class QTreeWidgetItem;

namespace nox {

class ThemesTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit ThemesTab(LiveSettings& live, QWidget* parent = nullptr);
	~ThemesTab() override;

	void refresh() override;
	void commit() override;

	/** How long after the last edit the theme applies, in milliseconds. */
	static constexpr int applyPause = 300;

	/** Applies the edits that wait for the pause. */
	void applyNow();
	bool applyPending() const;

	// What the self-test drives.
	QComboBox* modeBox() const { return mode; }
	QComboBox* presetBox() const { return preset; }
	QTreeWidget* styleList() const { return styles; }
	QTextEdit* previewBox() const { return preview; }
	QCheckBox* customFontBox() const { return customFont; }
	QCheckBox* customTextBox() const { return customText; }
	QCheckBox* customBackgroundBox() const { return customBackground; }
	QPushButton* fontButton() const { return font; }
	QPushButton* effectsButton() const { return effects; }
	QPushButton* textButton() const { return textColor; }
	QPushButton* backgroundButton() const { return backgroundColor; }
	QCheckBox* showGeneratedBox() const { return showGenerated; }
	/** The row of a style by its name (null when there is none). */
	QTreeWidgetItem* styleRow(const QString& name) const;
	/** The names of the presets, as the picker lists them (the last one is "Custom / current settings"). */
	QStringList presetNames() const;
	/** Chooses a preset as a click in the list does. */
	void choosePreset(int index);
	/** Choose a color as the color box would (the dialogs are not used by the self-test). */
	void setTextColor(const QColor& color);
	void setBackgroundColor(const QColor& color);

Q_SIGNALS:
	/** The user asks for the definitions of the user matching (the Settings dialog's page for them). */
	void userMatchingRequested();

protected:
	void build() override;

private:
	struct Impl;
	friend struct Impl;

	std::unique_ptr<Impl> d;
	QComboBox* mode = nullptr;
	QComboBox* preset = nullptr;
	QTreeWidget* styles = nullptr;
	QTextEdit* preview = nullptr;
	QCheckBox* customFont = nullptr;
	QPushButton* font = nullptr;
	QPushButton* effects = nullptr;
	QCheckBox* customText = nullptr;
	QPushButton* textColor = nullptr;
	QCheckBox* customBackground = nullptr;
	QPushButton* backgroundColor = nullptr;
	QCheckBox* showGenerated = nullptr;
};

}
