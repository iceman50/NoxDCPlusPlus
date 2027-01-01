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
#include "TextEffectsDialog.h"

#include "ChatMarkup.h"
#include "Convert.h"
#include "FormArea.h"
#include "settings/SettingsPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QTextCursor>
#include <QTextEdit>
#include <QVBoxLayout>

#include <cmath>

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/message/FontStyle.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::FontStyle;

struct TextEffectsDialog::State {
	/** The five fields of the font setting: face, height, weight, italic, charset. */
	QStringList fields;
	FontStyle effects;
};

namespace {

QString points(int value, double scale) {
	return QString::number(value / scale, 'f', 2);
}

}

TextEffectsDialog::TextEffectsDialog(const QString& styleName, const QString& fontSetting, const QColor& text, const QColor& ground,
	QWidget* parent) :
	QDialog(parent), state(std::make_unique<State>()), foreground(text), background(ground)
{
	setObjectName(QStringLiteral("textEffects"));
	setWindowTitle(tr("Text effects"));
	state->fields = fontSetting.split(QLatin1Char(','));
	while(state->fields.size() < 5) {
		state->fields << QString();
	}
	while(state->fields.size() > 5) {
		state->fields.removeLast();
	}
	state->effects = FontStyle::decode(ss(fontSetting));
	state->effects.normalize();

	auto* outer = new QVBoxLayout(this);
	outer->setSpacing(10);
	outer->addWidget(new QLabel(styleName + QStringLiteral("  /  ") + state->fields[0], this));

	auto* sample = new GroupBox(tr("Live preview"), this);
	auto* sampleLayout = new QVBoxLayout(sample);
	preview = new QTextEdit(sample);
	preview->setReadOnly(true);
	preview->setAccessibleName(tr("Text effects preview"));
	preview->setFixedHeight(preview->fontMetrics().lineSpacing() * 5 + 16);
	sampleLayout->addWidget(preview);
	outer->addWidget(sample);

	// (the choices scroll when the screen is too low for them; the preview stays above them)
	auto* form = new QWidget(this);
	auto* column = new QVBoxLayout(form);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(10);
	auto* groups = new QHBoxLayout;
	groups->setSpacing(10);
	auto* character = new GroupBox(tr("Character styles"), this);
	auto* characterGrid = new QGridLayout(character);
	const auto box = [&](const QString& label, int row, int column) {
		auto* check = new QCheckBox(label, character);
		characterGrid->addWidget(check, row, column);
		connect(check, &QCheckBox::clicked, this, [this] { update(); });
		return check;
	};
	boldBox = box(tr("Bold"), 0, 0);
	italicBox = box(tr("Italic"), 0, 1);
	smallCapsBox = box(tr("Small capitals"), 1, 0);
	allCapsBox = box(tr("All capitals"), 1, 1);
	subscriptBox = box(tr("Subscript"), 2, 0);
	superscriptBox = box(tr("Superscript"), 2, 1);
	outlineBox = box(tr("Outline"), 3, 0);
	shadowBox = box(tr("Shadow"), 3, 1);
	// each pair excludes the other
	const std::pair<QCheckBox*, QCheckBox*> exclusive[] = { { smallCapsBox, allCapsBox }, { allCapsBox, smallCapsBox },
		{ subscriptBox, superscriptBox }, { superscriptBox, subscriptBox } };
	for(const auto& pair: exclusive) {
		connect(pair.first, &QCheckBox::clicked, this, [pair](bool checked) {
			if(checked) {
				pair.second->setChecked(false);
			}
		});
	}
	groups->addWidget(character, 1);

	auto* lines = new GroupBox(tr("Underline and strikethrough"), this);
	auto* linesGrid = new QGridLayout(lines);
	underlineBox = new QCheckBox(tr("Underline"), lines);
	underlineType = new QComboBox(lines);
	for(const auto& name: { tr("Single"), tr("Double"), tr("Dotted"), tr("Dash"), tr("Dash dot"), tr("Dash dot dot"), tr("Wave"),
		tr("Thick"), tr("Words only"), tr("Heavy wave"), tr("Double wave") })
	{
		underlineType->addItem(name);
	}
	strikeBox = new QCheckBox(tr("Strikethrough"), lines);
	doubleStrikeBox = new QCheckBox(tr("Double strikethrough"), lines);
	linesGrid->addWidget(underlineBox, 0, 0);
	linesGrid->addWidget(underlineType, 0, 1);
	linesGrid->addWidget(strikeBox, 1, 0, 1, 2);
	linesGrid->addWidget(doubleStrikeBox, 2, 0, 1, 2);
	linesGrid->addWidget(new QLabel(tr("Double takes precedence over single."), lines), 3, 0, 1, 2);
	linesGrid->setColumnStretch(1, 1);
	connect(underlineBox, &QCheckBox::clicked, this, [this] { update(); });
	connect(strikeBox, &QCheckBox::clicked, this, [this] { update(); });
	connect(doubleStrikeBox, &QCheckBox::clicked, this, [this] { update(); });
	connect(underlineType, QOverload<int>::of(&QComboBox::activated), this, [this] { update(); });
	groups->addWidget(lines, 1);
	column->addLayout(groups);

	auto* metrics = new GroupBox(tr("Spacing and position"), this);
	auto* metricsGrid = new QGridLayout(metrics);
	metricsGrid->addWidget(new QLabel(tr("Character spacing (pt)"), metrics), 0, 0);
	metricsGrid->addWidget(new QLabel(tr("Baseline offset (pt)"), metrics), 0, 1);
	kerningBox = new QCheckBox(tr("Kerning above (pt)"), metrics);
	metricsGrid->addWidget(kerningBox, 0, 2);
	spacingEdit = new QLineEdit(metrics);
	offsetEdit = new QLineEdit(metrics);
	kerningEdit = new QLineEdit(metrics);
	spacingEdit->setAccessibleName(tr("Character spacing in points"));
	offsetEdit->setAccessibleName(tr("Baseline offset in points"));
	kerningEdit->setAccessibleName(tr("Kerning threshold in points"));
	metricsGrid->addWidget(spacingEdit, 1, 0);
	metricsGrid->addWidget(offsetEdit, 1, 1);
	metricsGrid->addWidget(kerningEdit, 1, 2);
	metricsGrid->addWidget(new QLabel(tr("-10 to 10; 0 = normal"), metrics), 2, 0);
	metricsGrid->addWidget(new QLabel(tr("-50 to 50; positive = raised"), metrics), 2, 1);
	metricsGrid->addWidget(new QLabel(tr("0 to 72 points"), metrics), 2, 2);
	for(int column = 0; column < 3; ++column) {
		metricsGrid->setColumnStretch(column, 1);
	}
	connect(kerningBox, &QCheckBox::clicked, this, [this] { update(); });
	for(auto* edit: { spacingEdit, offsetEdit, kerningEdit }) {
		connect(edit, &QLineEdit::textEdited, this, [this] { update(); });
	}
	column->addWidget(metrics);
	outer->addWidget(new FormArea(form, this), 1);

	status = new QLabel(this);
	status->setWordWrap(true);
	outer->addWidget(status);

	auto* footer = new QHBoxLayout;
	auto* reset = new QPushButton(tr("Reset effects"), this);
	footer->addWidget(reset);
	footer->addStretch(1);
	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	ok = buttons->button(QDialogButtonBox::Ok);
	footer->addWidget(buttons);
	outer->addLayout(footer);
	connect(buttons, &QDialogButtonBox::accepted, this, [this] {
		if(ok->isEnabled()) {
			accept();
		}
	});
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(reset, &QPushButton::clicked, this, [this] {
		state->effects = FontStyle();
		state->fields[2] = QStringLiteral("400");
		state->fields[3] = QStringLiteral("0");
		load();
	});

	load();
	fitToScreen(this, 0);
	boldBox->setFocus();
}

TextEffectsDialog::~TextEffectsDialog() = default;

void TextEffectsDialog::load() {
	loading = true;
	const auto& effects = state->effects;
	boldBox->setChecked(state->fields[2].toInt() >= 700);
	italicBox->setChecked(state->fields[3].toInt() != 0);
	smallCapsBox->setChecked((effects.effects & FontStyle::SmallCaps) != 0);
	allCapsBox->setChecked((effects.effects & FontStyle::AllCaps) != 0);
	subscriptBox->setChecked(effects.script < 0);
	superscriptBox->setChecked(effects.script > 0);
	outlineBox->setChecked((effects.effects & FontStyle::Outline) != 0);
	shadowBox->setChecked((effects.effects & FontStyle::Shadow) != 0);
	underlineBox->setChecked(effects.underline != 0);
	underlineType->setCurrentIndex(std::max(0, effects.underline - 1));
	strikeBox->setChecked(effects.strike == 1);
	doubleStrikeBox->setChecked(effects.strike == 2);
	kerningBox->setChecked(effects.kerning != 0);
	spacingEdit->setText(points(effects.spacing, 20));
	offsetEdit->setText(points(effects.offset, 2));
	kerningEdit->setText(points(effects.kerning, 20));
	loading = false;
	update();
}

bool TextEffectsDialog::readPoints(QLineEdit* edit, double minimum, double maximum, int scale, int& value) const {
	auto text = edit->text().trimmed();
	text.replace(QLatin1Char(','), QLatin1Char('.'));
	bool good = false;
	const double number = QLocale::c().toDouble(text, &good);
	if(!good || !std::isfinite(number) || number < minimum || number > maximum) {
		return false;
	}
	value = static_cast<int>(std::lround(number * scale));
	return true;
}

QString TextEffectsDialog::fontSetting() const {
	return qs(state->effects.encode(ss(state->fields.join(QLatin1Char(',')))));
}

void TextEffectsDialog::update() {
	if(loading) {
		return;
	}
	auto& effects = state->effects;
	state->fields[2] = boldBox->isChecked() ? QString::number(std::max(700, state->fields[2].toInt())) : QStringLiteral("400");
	state->fields[3] = italicBox->isChecked() ? QStringLiteral("1") : QStringLiteral("0");
	effects.underline = underlineBox->isChecked() ? underlineType->currentIndex() + 1 : 0;
	effects.strike = doubleStrikeBox->isChecked() ? 2 : strikeBox->isChecked() ? 1 : 0;
	effects.script = superscriptBox->isChecked() ? 1 : subscriptBox->isChecked() ? -1 : 0;
	effects.effects = (smallCapsBox->isChecked() ? FontStyle::SmallCaps : 0) | (allCapsBox->isChecked() ? FontStyle::AllCaps : 0) |
		(outlineBox->isChecked() ? FontStyle::Outline : 0) | (shadowBox->isChecked() ? FontStyle::Shadow : 0);
	underlineType->setEnabled(underlineBox->isChecked());
	strikeBox->setEnabled(!doubleStrikeBox->isChecked());
	kerningEdit->setEnabled(kerningBox->isChecked());
	const bool validSpacing = readPoints(spacingEdit, -10, 10, 20, effects.spacing);
	const bool validOffset = readPoints(offsetEdit, -50, 50, 2, effects.offset);
	const bool validKerning = !kerningBox->isChecked() || readPoints(kerningEdit, 0, 72, 20, effects.kerning);
	if(!kerningBox->isChecked()) {
		effects.kerning = 0;
	}
	ok->setEnabled(validSpacing && validOffset && validKerning);
	status->setText(!validSpacing ? tr("Enter character spacing between -10 and 10 points.") :
		!validOffset ? tr("Enter a baseline offset between -50 and 50 points.") :
		!validKerning ? tr("Enter a kerning threshold between 0 and 72 points.") :
		tr("Outline and shadow are kept in the setting, but this program does not draw them."));

	const auto encoded = ss(fontSetting());
	const auto css = "font:" + dcpp::Util::cssFont(encoded) + ";dc-font:" + encoded + ";color:#" + dcpp::Util::cssColor(colorRefOf(foreground)) +
		";background-color:#" + dcpp::Util::cssColor(colorRefOf(background)) + ";";
	std::string scratch;
	const auto markup = "<span id=\"text\" style=\"" + dcpp::SimpleXML::escape(css, scratch, true) +
		"\">The quick brown fox jumps over the lazy dog.<br/>Aa Bb Cc 0123456789<br/>This is how your chat text will look.</span>";
	QPalette palette = preview->palette();
	palette.setColor(QPalette::Base, background);
	palette.setColor(QPalette::Text, foreground);
	preview->setPalette(palette);
	preview->clear();
	MarkupOptions options;
	options.font = preview->font();
	options.text = foreground;
	options.background = background;
	options.links = false;
	QTextCursor cursor(preview->document());
	insertMarkup(cursor, markup, options);
	preview->moveCursor(QTextCursor::Start);
}

}
