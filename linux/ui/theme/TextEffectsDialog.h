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

// The "Text effects" box of the style editor (win32/settings/TextEffectsDlg): bold, italic, capitals, scripts, outline,
// shadow, underline and strike-out, the spacing, the baseline and the kerning of a font setting, with a live preview.

#pragma once

#include <memory>

#include <QColor>
#include <QDialog>
#include <QString>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTextEdit;

namespace nox {

class TextEffectsDialog : public QDialog {
	Q_OBJECT

public:
	/** `fontSetting` is a font setting of the Windows form ("Face,height,weight,italic,charset[,effects]"). */
	TextEffectsDialog(const QString& styleName, const QString& fontSetting, const QColor& text, const QColor& background,
		QWidget* parent = nullptr);
	~TextEffectsDialog() override;

	/** The font setting with the effects that were chosen. */
	QString fontSetting() const;

	// What the self-test drives.
	QCheckBox* bold() const { return boldBox; }
	QCheckBox* italic() const { return italicBox; }
	QCheckBox* smallCaps() const { return smallCapsBox; }
	QCheckBox* allCaps() const { return allCapsBox; }
	QCheckBox* subscript() const { return subscriptBox; }
	QCheckBox* superscript() const { return superscriptBox; }
	QCheckBox* underline() const { return underlineBox; }
	QCheckBox* strike() const { return strikeBox; }
	QCheckBox* doubleStrike() const { return doubleStrikeBox; }
	QLineEdit* spacing() const { return spacingEdit; }
	QLineEdit* offset() const { return offsetEdit; }
	QPushButton* okButton() const { return ok; }
	QLabel* statusLabel() const { return status; }
	QTextEdit* previewBox() const { return preview; }

private:
	struct State;

	void load();
	void update();
	bool readPoints(QLineEdit* edit, double minimum, double maximum, int scale, int& value) const;

	std::unique_ptr<State> state;
	QColor foreground, background;
	QTextEdit* preview;
	QCheckBox *boldBox, *italicBox, *smallCapsBox, *allCapsBox, *subscriptBox, *superscriptBox, *outlineBox, *shadowBox;
	QCheckBox *underlineBox, *strikeBox, *doubleStrikeBox, *kerningBox;
	QComboBox* underlineType;
	QLineEdit *spacingEdit, *offsetEdit, *kerningEdit;
	QLabel* status;
	QPushButton* ok;
	bool loading = true;
};

}
