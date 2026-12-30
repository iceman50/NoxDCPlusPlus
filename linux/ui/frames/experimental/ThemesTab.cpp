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
#include "ThemesTab.h"

#include "ChatMarkup.h"
#include "Convert.h"
#include "LiveSettings.h"
#include "UserStyle.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"
#include "theme/Appearance.h"
#include "theme/TextEffectsDialog.h"
#include "theme/ThemeManager.h"

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFontDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QTextCursor>
#include <QTextEdit>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>

#include <cmath>

#include <dcpp/core/io/File.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/message/FontStyle.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::FontStyle;
using dcpp::SettingsManager;
using dcpp::UserMatch;

namespace {

enum Group { GroupInterface, GroupGeneral, GroupTransfers, GroupChat, GroupUsers, GroupCount };

/** Where a row keeps its data. */
constexpr int dataRole = Qt::UserRole + 1;

double linear(int channel) {
	const double value = channel / 255.0;
	return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

double luminance(const QColor& color) {
	return 0.2126 * linear(color.red()) + 0.7152 * linear(color.green()) + 0.0722 * linear(color.blue());
}

QIcon swatch(const QColor& color) {
	QPixmap pixmap(16, 16);
	pixmap.fill(Qt::transparent);
	if(color.isValid()) {
		QPainter painter(&pixmap);
		painter.setPen(QColor(128, 128, 128));
		painter.setBrush(color);
		painter.drawRect(1, 1, 13, 13);
	}
	return QIcon(pixmap);
}

/** The font setting of the application's own font (what a font that is not set is). */
std::string appFontSetting() {
	return ss(settingOfFont(QApplication::font()));
}

}

/** What one row of the list of styles stands for: a font, a text color and a ground color, each of which can be the default
or the user's. */
struct ThemeStyle {
	enum { FontChangeable = 1, TextChangeable = 2, BackgroundChangeable = 4 };

	ThemeStyle(const QString& text, const char* helpId) : text(text), helpId(helpId) { }
	virtual ~ThemeStyle() = default;

	const QString text;
	const char* const helpId;
	int flags = 0;
	bool customFont = false;
	/** A whole font setting (with the effects) once the font is the user's. */
	std::string font;
	bool customText = false;
	int textColor = -1;
	bool customBackground = false;
	int backgroundColor = -1;

	virtual std::string defaultFont() const { return std::string(); }
	/** The font the row shows, "" for the default of the program. */
	std::string effectiveFont() const { return customFont ? font : defaultFont(); }
	virtual int effectiveText() const { return customText ? textColor : -1; }
	virtual int effectiveBackground() const { return customBackground ? backgroundColor : -1; }
	/** What was changed in the row goes where it belongs (the user matching definition). */
	virtual void update() { }
	virtual void write() { }
	virtual void capture(ThemeManager::Theme&) const { }
	virtual void load(const ThemeManager::Theme&) { }
};

namespace {

/** A style that is stored in settings. */
struct SettingsStyle : ThemeStyle {
	SettingsStyle(const QString& text, const char* helpId, int fontSetting, int textSetting, int backgroundSetting) :
		ThemeStyle(text, helpId), fontSetting(fontSetting), textSetting(textSetting), backgroundSetting(backgroundSetting)
	{
		flags = (fontSetting != -1 ? FontChangeable : 0) | (textSetting != -1 ? TextChangeable : 0) |
			(backgroundSetting != -1 ? BackgroundChangeable : 0);
		read();
	}

	const int fontSetting, textSetting, backgroundSetting;

	std::string defaultFont() const override {
		return fontSetting == -1 ? std::string() :
			SettingsManager::getInstance()->getDefault(static_cast<SettingsManager::StrSetting>(fontSetting));
	}

	int effectiveText() const override {
		return customText ? textColor : textSetting != -1 ?
			SettingsManager::getInstance()->getDefault(static_cast<SettingsManager::IntSetting>(textSetting)) : -1;
	}

	int effectiveBackground() const override {
		return customBackground ? backgroundColor : backgroundSetting != -1 ?
			SettingsManager::getInstance()->getDefault(static_cast<SettingsManager::IntSetting>(backgroundSetting)) : -1;
	}

	/** Show the stored settings again. */
	void read() {
		auto* settings = SettingsManager::getInstance();
		font.clear();
		if(fontSetting != -1) {
			const auto key = static_cast<SettingsManager::StrSetting>(fontSetting);
			customFont = !settings->isDefault(key);
			font = customFont ? settings->get(key) : std::string();
		} else {
			customFont = false;
		}
		if(textSetting != -1) {
			const auto key = static_cast<SettingsManager::IntSetting>(textSetting);
			customText = !settings->isDefault(key);
			textColor = settings->get(key);
		} else {
			customText = false;
		}
		if(backgroundSetting != -1) {
			const auto key = static_cast<SettingsManager::IntSetting>(backgroundSetting);
			customBackground = !settings->isDefault(key);
			backgroundColor = settings->get(key);
		} else {
			customBackground = false;
		}
	}

	void write() override {
		auto* settings = SettingsManager::getInstance();
		if(fontSetting != -1) {
			const auto key = static_cast<SettingsManager::StrSetting>(fontSetting);
			if(customFont && !font.empty()) {
				settings->set(key, font);
			} else {
				settings->unset(key);
			}
		}
		if(textSetting != -1) {
			const auto key = static_cast<SettingsManager::IntSetting>(textSetting);
			if(customText) {
				settings->set(key, textColor);
			} else {
				settings->unset(key);
			}
		}
		if(backgroundSetting != -1) {
			const auto key = static_cast<SettingsManager::IntSetting>(backgroundSetting);
			if(customBackground) {
				settings->set(key, backgroundColor);
			} else {
				settings->unset(key);
			}
		}
	}

	void capture(ThemeManager::Theme& theme) const override {
		if(fontSetting >= 0) {
			theme.fonts[fontSetting] = customFont ? font : defaultFont();
		}
		if(textSetting >= 0) {
			theme.colors[textSetting] = effectiveText();
		}
		if(backgroundSetting >= 0) {
			theme.colors[backgroundSetting] = effectiveBackground();
		}
	}

	void load(const ThemeManager::Theme& theme) override {
		if(fontSetting >= 0) {
			const auto& value = theme.fonts.at(fontSetting);
			customFont = !value.empty();
			font = value;
		}
		if(textSetting >= 0) {
			customText = true;
			textColor = theme.colors.at(textSetting);
		}
		if(backgroundSetting >= 0) {
			customBackground = true;
			backgroundColor = theme.colors.at(backgroundSetting);
		}
	}
};

/** The style of a user matching definition. */
struct MatchStyle : ThemeStyle {
	MatchStyle(UserMatch& matcher, const QString& name) : ThemeStyle(name, "IDH_SETTINGS_STYLES_USER_MATCH"), matcher(matcher) {
		flags = FontChangeable | TextChangeable | BackgroundChangeable;
		customFont = !matcher.style.font.empty();
		font = matcher.style.font;
		customText = matcher.style.textColor >= 0;
		textColor = matcher.style.textColor;
		customBackground = matcher.style.bgColor >= 0;
		backgroundColor = matcher.style.bgColor;
	}

	UserMatch& matcher;

	void update() override {
		matcher.style.font = customFont ? font : std::string();
		matcher.style.textColor = customText ? textColor : -1;
		matcher.style.bgColor = customBackground ? backgroundColor : -1;
		matcher.unsetFlag(UserMatch::GENERATED);
	}

	void load(const ThemeManager::Theme&) override {
		// applyUserStyles already updated every definition, including the ones that are not listed
		customFont = !matcher.style.font.empty();
		font = matcher.style.font;
		textColor = matcher.style.textColor;
		backgroundColor = matcher.style.bgColor;
		customText = textColor >= 0;
		customBackground = backgroundColor >= 0;
	}
};

} // namespace

struct ThemesTab::Impl {
	Impl(ThemesTab& tab, LiveSettings& live) : tab(tab), live(live) { }

	ThemesTab& tab;
	LiveSettings& live;
	std::vector<std::unique_ptr<ThemeStyle>> rows;
	ThemeStyle* globalStyle = nullptr;
	ThemeStyle* interfaceText = nullptr;
	QTreeWidgetItem* groups[GroupCount] = { };
	std::vector<ThemeManager::Theme> presets;
	std::vector<UserMatch> matches;
	QTimer* applyTimer = nullptr;
	bool loading = false;
	/** Set while the controls are created, so that the preview is drawn once. */
	bool building = false;
	bool updatingMatches = false;
	bool matchesChanged = false;
	bool applyScheduled = false;

	static QString tr(const char* text) { return ThemesTab::tr(text); }

	ThemeStyle* styleOf(QTreeWidgetItem* item) const {
		return item ? reinterpret_cast<ThemeStyle*>(item->data(0, dataRole).value<quintptr>()) : nullptr;
	}

	ThemeStyle* selected() const {
		const auto items = tab.styles->selectedItems();
		return items.isEmpty() ? nullptr : styleOf(items.front());
	}

	QTreeWidgetItem* itemOf(const ThemeStyle* style) const {
		for(int g = 0; g < GroupCount; ++g) {
			for(int i = 0; i < groups[g]->childCount(); ++i) {
				if(styleOf(groups[g]->child(i)) == style) {
					return groups[g]->child(i);
				}
			}
		}
		return nullptr;
	}

	int textOf(const ThemeStyle* style) const {
		const auto color = style->effectiveText();
		return color >= 0 ? color : globalStyle->effectiveText();
	}

	int backgroundOf(const ThemeStyle* style) const {
		const auto color = style->effectiveBackground();
		return color >= 0 ? color : globalStyle->effectiveBackground();
	}

	/** How a row looks: its colors (a palette entry is its color on a ground that shows even white and black). */
	void paintRow(QTreeWidgetItem* item, const ThemeStyle* style) const {
		const int text = style->effectiveText(), background = style->effectiveBackground();
		QBrush foregroundBrush, backgroundBrush;
		if(text >= 0) {
			foregroundBrush = colorOf(text);
		}
		if(background >= 0) {
			backgroundBrush = colorOf(background);
		}
		if(!(style->flags & ThemeStyle::TextChangeable) && (style->flags & ThemeStyle::BackgroundChangeable) && background >= 0) {
			// Palette entries stand for a single color: show that color itself, over black or white.
			const auto color = colorOf(background);
			const double l = luminance(color);
			foregroundBrush = color;
			backgroundBrush = (l + 0.05) / 0.05 >= 1.05 / (l + 0.05) ? QColor(Qt::black) : QColor(Qt::white);
		}
		item->setForeground(0, foregroundBrush);
		item->setBackground(0, backgroundBrush);
	}

	void paintRows() const {
		for(const auto& row: rows) {
			if(auto* item = itemOf(row.get())) {
				paintRow(item, row.get());
			}
		}
	}

	QTreeWidgetItem* add(const QString& text, const char* helpId, Group group, int fontSetting, int textSetting, int backgroundSetting,
		ThemeStyle** out = nullptr)
	{
		rows.push_back(std::make_unique<SettingsStyle>(text, helpId, fontSetting, textSetting, backgroundSetting));
		auto* style = rows.back().get();
		auto* item = new QTreeWidgetItem(groups[group], QStringList(text));
		item->setData(0, dataRole, QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(style)));
		setRowHelp(item, helpId);
		if(out) {
			*out = style;
		}
		return item;
	}

	ThemeManager::Theme snapshot() const {
		auto result = ThemeManager::capture();
		result.captureUserStyles(matches);
		for(const auto& row: rows) {
			row->capture(result);
		}
		result.palette.background = result.colors.at(SettingsManager::THEME_BACKGROUND_COLOR);
		result.palette.surface = result.colors.at(SettingsManager::THEME_SURFACE_COLOR);
		result.palette.text = result.colors.at(SettingsManager::THEME_TEXT_COLOR);
		result.palette.disabledText = result.colors.at(SettingsManager::THEME_DISABLED_TEXT_COLOR);
		result.palette.border = result.colors.at(SettingsManager::THEME_BORDER_COLOR);
		result.palette.accent = result.colors.at(SettingsManager::THEME_ACCENT_COLOR);
		result.palette.highlightText = result.colors.at(SettingsManager::THEME_HIGHLIGHT_TEXT_COLOR);
		return result;
	}

	void schedule() {
		applyScheduled = true;
		applyTimer->start();
	}

	void apply() {
		applyScheduled = false;
		applyTimer->stop();
		auto* settings = SettingsManager::getInstance();
		settings->set(SettingsManager::THEME_MODE, tab.mode->currentIndex());
		for(auto& row: rows) {
			row->write();
		}
		if(matchesChanged) {
			matchesChanged = false;
			auto list = matches;
			dcpp::UserMatchManager::getInstance()->setList(std::move(list));
		}
		Appearance::instance().refresh();
		// Saved with the window's other changes, and the rest of the program follows (the theme picker).
		live.notify(SettingsManager::THEME_MODE);
	}

	void updateUserMatches() {
		updatingMatches = true;
		// the previous rows of the user matching definitions
		for(auto it = rows.begin(); it != rows.end();) {
			if(dynamic_cast<MatchStyle*>(it->get())) {
				it = rows.erase(it);
			} else {
				++it;
			}
		}
		qDeleteAll(groups[GroupUsers]->takeChildren());
		// the current ones
		for(auto& match: matches) {
			if(tab.showGenerated->isChecked() || !match.isSet(UserMatch::GENERATED)) {
				rows.push_back(std::make_unique<MatchStyle>(match, qs(match.name)));
				auto* style = rows.back().get();
				auto* item = new QTreeWidgetItem(groups[GroupUsers], QStringList(style->text));
				item->setData(0, dataRole, QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(style)));
				setRowHelp(item, style->helpId);
				paintRow(item, style);
			}
		}
		updatingMatches = false;
		handleSelectionChanged();
	}

	void handleSelectionChanged() {
		if(updatingMatches) {
			return;
		}
		auto* style = selected();
		updatePreview(style);
		const bool font = style && style->customFont;
		tab.customFont->setChecked(font);
		tab.customFont->setEnabled(style && (style->flags & ThemeStyle::FontChangeable));
		tab.font->setEnabled(font);
		tab.effects->setEnabled(font);
		const bool text = style && style->customText;
		tab.customText->setChecked(text);
		tab.customText->setEnabled(style && (style->flags & ThemeStyle::TextChangeable));
		tab.textColor->setEnabled(text);
		const bool background = style && style->customBackground;
		tab.customBackground->setChecked(background);
		tab.customBackground->setEnabled(style && (style->flags & ThemeStyle::BackgroundChangeable));
		tab.backgroundColor->setEnabled(background);
		tab.textColor->setIcon(swatch(style ? colorOf(textOf(style)) : QColor()));
		tab.backgroundColor->setIcon(swatch(style ? colorOf(backgroundOf(style)) : QColor()));
	}

	void initFont(ThemeStyle* style) const {
		if(style->font.empty()) {
			const auto fallback = style->defaultFont();
			style->font = !fallback.empty() ? fallback : !globalStyle->effectiveFont().empty() ? globalStyle->effectiveFont() : appFontSetting();
		}
	}

	void updateGlobalText(ThemeStyle* style) {
		if(style != globalStyle || !interfaceText) {
			return;
		}
		// A global text edit includes the chrome; the palette row stays available as an explicit override, and loading a
		// preset keeps its authored colors.
		interfaceText->customBackground = true;
		interfaceText->backgroundColor = globalStyle->effectiveText();
		if(auto* item = itemOf(interfaceText)) {
			paintRow(item, interfaceText);
		}
	}

	void update(ThemeStyle* style) {
		style->update();
		if(!loading) {
			tab.preset->setCurrentIndex(static_cast<int>(presets.size()));
		}
		if(auto* item = itemOf(style)) {
			paintRow(item, style);
		}
		updatePreview(style);
		if(dynamic_cast<MatchStyle*>(style)) {
			matchesChanged = true;
		}
		if(!loading) {
			schedule();
		}
		// the swatches of the buttons
		if(style == selected()) {
			tab.textColor->setIcon(swatch(colorOf(textOf(style))));
			tab.backgroundColor->setIcon(swatch(colorOf(backgroundOf(style))));
		}
	}

	void updatePreview(ThemeStyle* style) {
		if(!globalStyle || building) {
			return;
		}
		const auto theme = snapshot();
		auto* preview = tab.preview;
		preview->clear();
		const auto globalFont = globalStyle->effectiveFont();
		QFont base = globalFont.empty() ? QApplication::font() : fontOfSetting(qs(globalFont));
		const QColor text = colorOf(globalStyle->effectiveText()), background = colorOf(globalStyle->effectiveBackground());
		QPalette palette = preview->palette();
		palette.setColor(QPalette::Base, background);
		palette.setColor(QPalette::Text, text);
		preview->setPalette(palette);
		preview->setFont(base);

		std::vector<std::string> samples {
			"<span><span id=\"timestamp\">[12:34]</span> <span id=\"nick\">&lt;Alice&gt;</span> <span id=\"text\">Welcome to the hub! This is regular chat text.</span></span>",
			"<span><span id=\"ownTimestamp\">[12:35]</span> <span id=\"ownNick\">&lt;You&gt;</span> <span id=\"ownText\">This is your own message.</span></span>",
			"<span id=\"text\"><span id=\"mention\">You</span>, see <a href=\"https://example.org/\">the project website</a>.</span>",
			"<span id=\"systemMessage\">Connected. System announcements appear like this.</span>",
			"<span id=\"log\">Previous chat history restored from the log.</span>",
			"<span><span id=\"systemLogInfo\">Information</span> / <span id=\"systemLogWarning\">Warning</span> / <span id=\"systemLogError\">Error</span></span>"
		};
		if(style) {
			const auto fontText = style->effectiveFont().empty() ? theme.fonts.at(SettingsManager::MAIN_FONT) : style->effectiveFont();
			std::string scratch;
			const std::string css = "font:" + dcpp::Util::cssFont(fontText) + ";dc-font:" + fontText + ";color:#" +
				dcpp::Util::cssColor(textOf(style)) + ";background-color:#" + dcpp::Util::cssColor(backgroundOf(style)) + ";";
			const auto escaped = dcpp::SimpleXML::escape(css, scratch, true);
			std::string label;
			samples.insert(samples.begin(), "<span id=\"text\" style=\"" + escaped + "\">" +
				dcpp::SimpleXML::escape(ss(style->text), label, false) + ": The quick brown fox 0123456789</span>");
		}
		MarkupOptions options;
		options.font = base;
		options.text = text;
		options.background = background;
		options.theme = &theme;
		QTextCursor cursor(preview->document());
		bool first = true;
		for(const auto& markup: samples) {
			if(!first) {
				cursor.insertBlock();
			}
			first = false;
			insertMarkup(cursor, markup, options);
		}
		preview->moveCursor(QTextCursor::Start);
	}

	void reloadThemes() {
		const bool was = loading;
		loading = true;
		presets = ThemeManager::getThemes();
		tab.preset->clear();
		int current = static_cast<int>(presets.size());
		for(size_t i = 0; i < presets.size(); ++i) {
			tab.preset->addItem(qs(presets[i].name));
			if(current == static_cast<int>(presets.size()) && ThemeManager::isCurrent(presets[i])) {
				current = static_cast<int>(i);
			}
		}
		tab.preset->addItem(tr("Custom / current settings"));
		tab.preset->setCurrentIndex(current);
		loading = was;
	}

	void applyTheme(const ThemeManager::Theme& theme) {
		loading = true;
		theme.applyUserStyles(matches);
		matchesChanged = true;
		for(auto& row: rows) {
			row->load(theme);
		}
		// A named theme uses the dark palette renderer, as the toolbar's theme picker does.
		tab.mode->setCurrentIndex(SettingsManager::THEME_DARK);
		paintRows();
		update(globalStyle);
		handleSelectionChanged();
		loading = false;
		schedule();
	}

	void importTheme() {
		const auto path = QFileDialog::getOpenFileName(&tab, tr("Import theme"), qs(ThemeManager::getDirectory()), tr("NoxDC++ themes (*.xml)"));
		if(path.isEmpty()) {
			return;
		}
		try {
			// Applied like any other edit; installing the file is an explicit Save.
			const auto theme = ThemeManager::load(ss(path));
			applyTheme(theme);
			tab.preset->setCurrentIndex(static_cast<int>(presets.size()));
		} catch(const dcpp::Exception& e) {
			QMessageBox::critical(&tab, tr("Unable to import theme"), qs(e.getError()));
		}
	}

	void saveTheme() {
		const auto directory = ThemeManager::getDirectory();
		dcpp::File::ensureDirectory(directory);
		const auto path = QFileDialog::getSaveFileName(&tab, tr("Save theme"), QDir(qs(directory)).filePath(tr("Custom theme.xml")),
			tr("NoxDC++ themes (*.xml)"));
		if(path.isEmpty()) {
			return;
		}
		try {
			ThemeManager::saveTheme(ss(path), snapshot());
			reloadThemes();
			live.notify(SettingsManager::THEME_MODE);
		} catch(const dcpp::Exception& e) {
			QMessageBox::critical(&tab, tr("Unable to save theme"), qs(e.getError()));
		}
	}

	/** Show the stored theme and user matching definitions again. */
	void reloadFromSettings() {
		loading = true;
		matches = dcpp::UserMatchManager::getInstance()->getList();
		for(auto& row: rows) {
			if(auto* settings = dynamic_cast<SettingsStyle*>(row.get())) {
				settings->read();
			}
		}
		updateUserMatches();
		tab.mode->setCurrentIndex(std::clamp(SETTING(THEME_MODE), 0, 2));
		reloadThemes();
		matchesChanged = false;
		paintRows();
		update(globalStyle);
		handleSelectionChanged();
		loading = false;
	}

	void customFontClicked() {
		auto* style = selected();
		if(!style) {
			return;
		}
		style->customFont = tab.customFont->isChecked();
		if(style->customFont) {
			initFont(style);
		}
		update(style);
		handleSelectionChanged();
	}

	void fontClicked() {
		auto* style = selected();
		if(!style) {
			return;
		}
		initFont(style);
		bool ok = false;
		const QFont chosen = QFontDialog::getFont(&ok, fontOfSetting(qs(style->font)), &tab, tr("Select font"));
		if(!ok) {
			return;
		}
		// the effects stay; the lines follow the dialog's choice
		auto effects = FontStyle::decode(style->font);
		effects.underline = chosen.underline() ? (effects.underline ? effects.underline : 1) : 0;
		effects.strike = chosen.strikeOut() ? (effects.strike ? effects.strike : 1) : 0;
		const auto fields = settingOfFont(chosen).split(QLatin1Char(',')).mid(0, 5);
		style->font = effects.encode(ss(fields.join(QLatin1Char(','))));
		update(style);
	}

	void effectsClicked() {
		auto* style = selected();
		if(!style || !style->customFont) {
			return;
		}
		initFont(style);
		TextEffectsDialog dialog(style->text, qs(style->font), colorOf(textOf(style)), colorOf(backgroundOf(style)), &tab);
		if(dialog.exec() != QDialog::Accepted) {
			return;
		}
		style->font = ss(dialog.fontSetting());
		update(style);
	}

	void customTextClicked() {
		auto* style = selected();
		if(!style) {
			return;
		}
		style->customText = tab.customText->isChecked();
		if(style->customText) {
			style->textColor = textOf(style);
		}
		updateGlobalText(style);
		update(style);
		handleSelectionChanged();
	}

	void textClicked() {
		auto* style = selected();
		if(!style) {
			return;
		}
		const auto color = QColorDialog::getColor(colorOf(textOf(style)), &tab, tr("Select color"));
		if(color.isValid()) {
			style->textColor = colorRefOf(color);
			updateGlobalText(style);
		}
		update(style);
	}

	void customBackgroundClicked() {
		auto* style = selected();
		if(!style) {
			return;
		}
		style->customBackground = tab.customBackground->isChecked();
		if(style->customBackground) {
			style->backgroundColor = backgroundOf(style);
		}
		update(style);
		handleSelectionChanged();
	}

	void backgroundClicked() {
		auto* style = selected();
		if(!style) {
			return;
		}
		const auto color = QColorDialog::getColor(colorOf(backgroundOf(style)), &tab, tr("Select color"));
		if(color.isValid()) {
			style->backgroundColor = colorRefOf(color);
		}
		update(style);
	}
};

ThemesTab::ThemesTab(LiveSettings& live, QWidget* parent) :
	ExperimentalTab(tr("Themes"), live, parent), d(std::make_unique<Impl>(*this, live))
{
}

ThemesTab::~ThemesTab() = default;

void ThemesTab::build() {
	auto* themeGroup = addGroup(Left, tr("Theme"), "IDH_STYLESPAGE");
	auto* modeRow = new QHBoxLayout;
	modeRow->addWidget(new QLabel(tr("Mode"), themeGroup));
	mode = new QComboBox(themeGroup);
	mode->setAccessibleName(tr("Theme mode"));
	mode->addItems({ tr("Follow system"), tr("Light"), tr("Dark") });
	mode->setCurrentIndex(std::clamp(SETTING(THEME_MODE), 0, 2));
	modeRow->addWidget(mode);
	modeRow->addStretch(1);
	groupGrid(themeGroup)->addLayout(modeRow, nextRow(themeGroup), 0, 1, 4);

	auto* presetRow = new QHBoxLayout;
	presetRow->addWidget(new QLabel(tr("Theme"), themeGroup));
	preset = new QComboBox(themeGroup);
	preset->setAccessibleName(tr("Theme"));
	preset->setMaxVisibleItems(12);
	preset->setSizeAdjustPolicy(QComboBox::AdjustToContents);
	presetRow->addWidget(preset);
	presetRow->addStretch(1);
	groupGrid(themeGroup)->addLayout(presetRow, nextRow(themeGroup), 0, 1, 4);

	auto* actions = new QHBoxLayout;
	auto* save = new QPushButton(tr("Save theme..."), themeGroup);
	auto* import = new QPushButton(tr("Import theme..."), themeGroup);
	auto* open = new QPushButton(tr("Open folder"), themeGroup);
	auto* reload = new QPushButton(tr("Reload themes"), themeGroup);
	for(auto* button: { save, import, open, reload }) {
		setHelp(button, "IDH_STYLESPAGE");
		actions->addWidget(button);
	}
	actions->addStretch(1);
	groupGrid(themeGroup)->addLayout(actions, nextRow(themeGroup), 0, 1, 4);
	connect(save, &QPushButton::clicked, this, [this] { d->saveTheme(); });
	connect(import, &QPushButton::clicked, this, [this] { d->importTheme(); });
	connect(open, &QPushButton::clicked, this, [] {
		const auto directory = ThemeManager::getDirectory();
		dcpp::File::ensureDirectory(directory);
		QDesktopServices::openUrl(QUrl::fromLocalFile(qs(directory)));
	});
	connect(reload, &QPushButton::clicked, this, [this] {
		d->reloadThemes();
		live.notify(SettingsManager::THEME_MODE);
	});

	auto* stylesGroup = addGroup(Left, tr("Styles"), "IDH_STYLESPAGE", true);
	auto* stylesGrid = groupGrid(stylesGroup);
	styles = new QTreeWidget(stylesGroup);
	styles->setHeaderHidden(true);
	styles->setSelectionMode(QAbstractItemView::SingleSelection);
	styles->setMinimumHeight(160);
	styles->setAccessibleName(tr("Styles"));
	styles->setUniformRowHeights(true);
	setHelp(styles, "IDH_STYLESPAGE");
	stylesGrid->addWidget(styles, nextRow(stylesGroup), 0, 1, 4);
	stylesGrid->setRowStretch(stylesGrid->rowCount() - 1, 1);

	auto* fontRow = new QHBoxLayout;
	customFont = new QCheckBox(tr("Custom font"), stylesGroup);
	font = new QPushButton(tr("Select font"), stylesGroup);
	effects = new QPushButton(tr("Text effects..."), stylesGroup);
	for(auto* widget: std::initializer_list<QWidget*>{ customFont, font, effects }) {
		setHelp(widget, "IDH_SETTINGS_STYLES_FONT");
		fontRow->addWidget(widget);
	}
	fontRow->addStretch(1);
	stylesGrid->addLayout(fontRow, nextRow(stylesGroup), 0, 1, 4);

	auto* textRow = new QHBoxLayout;
	customText = new QCheckBox(tr("Custom text color"), stylesGroup);
	textColor = new QPushButton(tr("Select color"), stylesGroup);
	for(auto* widget: std::initializer_list<QWidget*>{ customText, textColor }) {
		setHelp(widget, "IDH_SETTINGS_STYLES_TEXT");
		textRow->addWidget(widget);
	}
	textRow->addStretch(1);
	stylesGrid->addLayout(textRow, nextRow(stylesGroup), 0, 1, 4);

	auto* backgroundRow = new QHBoxLayout;
	customBackground = new QCheckBox(tr("Custom background color"), stylesGroup);
	backgroundColor = new QPushButton(tr("Select color"), stylesGroup);
	for(auto* widget: std::initializer_list<QWidget*>{ customBackground, backgroundColor }) {
		setHelp(widget, "IDH_SETTINGS_STYLES_BG");
		backgroundRow->addWidget(widget);
	}
	backgroundRow->addStretch(1);
	stylesGrid->addLayout(backgroundRow, nextRow(stylesGroup), 0, 1, 4);

	auto* matchRow = new QHBoxLayout;
	auto* configure = new QPushButton(resIcon("Users"), tr("Configure user matching definitions"), stylesGroup);
	setHelp(configure, "IDH_SETTINGS_STYLES_CONF_USER_MATCHING");
	showGenerated = new QCheckBox(tr("Show those generated by NoxDC++"), stylesGroup);
	setHelp(showGenerated, "IDH_SETTINGS_STYLES_SHOW_GEN_MATCHERS");
	matchRow->addWidget(configure);
	matchRow->addWidget(showGenerated);
	matchRow->addStretch(1);
	stylesGrid->addLayout(matchRow, nextRow(stylesGroup), 0, 1, 4);
	addNote(stylesGroup, tr("Changes apply to the whole client as you make them."));

	auto* previewGroup = addGroup(Right, tr("Preview"), "IDH_SETTINGS_STYLES_PREVIEW", true);
	auto* previewGrid = groupGrid(previewGroup);
	preview = new QTextEdit(previewGroup);
	preview->setReadOnly(true);
	preview->setMinimumHeight(160);
	preview->setAccessibleName(tr("Live chat appearance preview"));
	setHelp(preview, "IDH_SETTINGS_STYLES_PREVIEW");
	previewGrid->addWidget(preview, nextRow(previewGroup), 0, 1, 4);
	previewGrid->setRowStretch(previewGrid->rowCount() - 1, 1);
	addNote(previewGroup, tr("Preview uses the chat renderer. Outline and shadow are kept in a style, but not drawn."));

	d->applyTimer = new QTimer(this);
	d->applyTimer->setSingleShot(true);
	d->applyTimer->setInterval(applyPause);
	connect(d->applyTimer, &QTimer::timeout, this, [this] { d->apply(); });

	// The groups of the list.
	const struct { QString name; const char* icon; } groupInfo[GroupCount] = {
		{ tr("Interface palette"), "DCPP" }, { tr("General"), "DCPP" }, { tr("Transfers"), "NetStats" },
		{ tr("Chat"), "Chat" }, { tr("Users"), "Users" }
	};
	for(int g = 0; g < GroupCount; ++g) {
		d->groups[g] = new QTreeWidgetItem(styles, QStringList(groupInfo[g].name));
		d->groups[g]->setIcon(0, resIcon(groupInfo[g].icon));
		d->groups[g]->setFlags(Qt::ItemIsEnabled);
		auto bold = d->groups[g]->font(0);
		bold.setBold(true);
		d->groups[g]->setFont(0, bold);
		setRowHelp(d->groups[g], "IDH_STYLESPAGE");
	}

	const std::pair<QString, int> palette[] = {
		{ tr("Window background"), SettingsManager::THEME_BACKGROUND_COLOR },
		{ tr("Control surface"), SettingsManager::THEME_SURFACE_COLOR },
		{ tr("Primary text"), SettingsManager::THEME_TEXT_COLOR },
		{ tr("Disabled text"), SettingsManager::THEME_DISABLED_TEXT_COLOR },
		{ tr("Borders and separators"), SettingsManager::THEME_BORDER_COLOR },
		{ tr("Selection and accent"), SettingsManager::THEME_ACCENT_COLOR },
		{ tr("Selected text"), SettingsManager::THEME_HIGHLIGHT_TEXT_COLOR }
	};
	for(const auto& color: palette) {
		ThemeStyle* style = nullptr;
		d->add(color.first, "IDH_STYLESPAGE", GroupInterface, -1, -1, color.second, &style);
		if(color.second == SettingsManager::THEME_TEXT_COLOR) {
			d->interfaceText = style;
		}
	}
	QTreeWidgetItem* global = d->add(tr("Global application style"), "IDH_SETTINGS_STYLES_GLOBAL", GroupGeneral,
		SettingsManager::MAIN_FONT, SettingsManager::TEXT_COLOR, SettingsManager::BACKGROUND_COLOR, &d->globalStyle);
	d->add(tr("Text viewer"), "IDH_SETTINGS_STYLES_GLOBAL", GroupGeneral, SettingsManager::TEXT_VIEWER_FONT, -1, -1);
	d->add(tr("Uploads"), "IDH_SETTINGS_STYLES_UPLOADS", GroupTransfers,
		SettingsManager::UPLOAD_FONT, SettingsManager::UPLOAD_TEXT_COLOR, SettingsManager::UPLOAD_BG_COLOR);
	d->add(tr("Downloads"), "IDH_SETTINGS_STYLES_DOWNLOADS", GroupTransfers,
		SettingsManager::DOWNLOAD_FONT, SettingsManager::DOWNLOAD_TEXT_COLOR, SettingsManager::DOWNLOAD_BG_COLOR);
	d->add(tr("Links"), "IDH_SETTINGS_STYLES_LINKS", GroupChat, SettingsManager::LINK_FONT, SettingsManager::LINK_COLOR, SettingsManager::LINK_BG_COLOR);
	d->add(tr("Logs"), "IDH_SETTINGS_STYLES_LOGS", GroupChat, SettingsManager::LOG_FONT, SettingsManager::LOG_COLOR, SettingsManager::LOG_BG_COLOR);
	d->add(tr("System log: verbose"), "IDH_SETTINGS_STYLES_LOGS", GroupChat, -1, SettingsManager::SYSTEM_LOG_VERBOSE_COLOR, -1);
	d->add(tr("System log: information"), "IDH_SETTINGS_STYLES_LOGS", GroupChat, -1, SettingsManager::SYSTEM_LOG_INFO_COLOR, -1);
	d->add(tr("System log: warning"), "IDH_SETTINGS_STYLES_LOGS", GroupChat, -1, SettingsManager::SYSTEM_LOG_WARNING_COLOR, -1);
	d->add(tr("System log: error"), "IDH_SETTINGS_STYLES_LOGS", GroupChat, -1, SettingsManager::SYSTEM_LOG_ERROR_COLOR, -1);
	d->add(tr("System log: area"), "IDH_SETTINGS_STYLES_LOGS", GroupChat, -1, SettingsManager::SYSTEM_LOG_AREA_COLOR, -1);
	d->add(tr("Chat timestamps"), "IDH_SETTINGS_STYLES_LOGS", GroupChat,
		SettingsManager::CHAT_TIMESTAMP_FONT, SettingsManager::CHAT_TIMESTAMP_COLOR, SettingsManager::CHAT_TIMESTAMP_BG_COLOR);
	d->add(tr("Chat nicknames"), "IDH_SETTINGS_STYLES_LINKS", GroupChat,
		SettingsManager::CHAT_NICK_FONT, SettingsManager::CHAT_NICK_COLOR, SettingsManager::CHAT_NICK_BG_COLOR);
	d->add(tr("Chat text"), "IDH_SETTINGS_STYLES_GLOBAL", GroupChat,
		SettingsManager::CHAT_TEXT_FONT, SettingsManager::CHAT_TEXT_COLOR, SettingsManager::CHAT_TEXT_BG_COLOR);
	d->add(tr("Own chat timestamps"), "IDH_SETTINGS_STYLES_LOGS", GroupChat,
		SettingsManager::CHAT_OWN_TIMESTAMP_FONT, SettingsManager::CHAT_OWN_TIMESTAMP_COLOR, SettingsManager::CHAT_OWN_TIMESTAMP_BG_COLOR);
	d->add(tr("Own chat nickname"), "IDH_SETTINGS_STYLES_LINKS", GroupChat,
		SettingsManager::CHAT_OWN_NICK_FONT, SettingsManager::CHAT_OWN_NICK_COLOR, SettingsManager::CHAT_OWN_NICK_BG_COLOR);
	d->add(tr("Own chat text"), "IDH_SETTINGS_STYLES_GLOBAL", GroupChat,
		SettingsManager::CHAT_OWN_TEXT_FONT, SettingsManager::CHAT_OWN_TEXT_COLOR, SettingsManager::CHAT_OWN_TEXT_BG_COLOR);
	d->add(tr("Chat system messages"), "IDH_SETTINGS_STYLES_LOGS", GroupChat,
		SettingsManager::CHAT_SYSTEM_FONT, SettingsManager::CHAT_SYSTEM_COLOR, SettingsManager::CHAT_SYSTEM_BG_COLOR);
	d->add(tr("Chat mentions"), "IDH_SETTINGS_STYLES_LINKS", GroupChat,
		SettingsManager::CHAT_MENTION_FONT, SettingsManager::CHAT_MENTION_COLOR, SettingsManager::CHAT_MENTION_BG_COLOR);

	// Showing the stored theme is not an edit, so nothing is applied, and the preview is drawn once, at the end.
	d->loading = true;
	d->building = true;
	d->matches = dcpp::UserMatchManager::getInstance()->getList();
	d->updateUserMatches();
	d->reloadThemes();
	d->paintRows();
	d->update(d->globalStyle);
	styles->expandAll();
	styles->setCurrentItem(global);
	d->building = false;
	d->handleSelectionChanged();
	d->loading = false;

	connect(styles, &QTreeWidget::itemSelectionChanged, this, [this] { d->handleSelectionChanged(); });
	connect(mode, QOverload<int>::of(&QComboBox::activated), this, [this](int) {
		if(!d->loading) {
			d->schedule();
		}
	});
	connect(preset, QOverload<int>::of(&QComboBox::activated), this, [this](int index) { choosePreset(index); });
	connect(customFont, &QCheckBox::clicked, this, [this] { d->customFontClicked(); });
	connect(font, &QPushButton::clicked, this, [this] { d->fontClicked(); });
	connect(effects, &QPushButton::clicked, this, [this] { d->effectsClicked(); });
	connect(customText, &QCheckBox::clicked, this, [this] { d->customTextClicked(); });
	connect(textColor, &QPushButton::clicked, this, [this] { d->textClicked(); });
	connect(customBackground, &QCheckBox::clicked, this, [this] { d->customBackgroundClicked(); });
	connect(backgroundColor, &QPushButton::clicked, this, [this] { d->backgroundClicked(); });
	connect(showGenerated, &QCheckBox::clicked, this, [this] { d->updateUserMatches(); });
	connect(configure, &QPushButton::clicked, this, [this] {
		// The rules are edited in Settings, which shows the styles applied here.
		if(d->applyScheduled) {
			d->apply();
		}
		Q_EMIT userMatchingRequested();
	});
}

void ThemesTab::choosePreset(int index) {
	if(!d->loading && index >= 0 && static_cast<size_t>(index) < d->presets.size()) {
		d->applyTheme(d->presets[static_cast<size_t>(index)]);
	}
}

void ThemesTab::applyNow() {
	if(d->applyScheduled) {
		d->apply();
	}
}

bool ThemesTab::applyPending() const {
	return d->applyScheduled;
}

void ThemesTab::commit() {
	applyNow();
}

QTreeWidgetItem* ThemesTab::styleRow(const QString& name) const {
	for(int g = 0; g < GroupCount; ++g) {
		for(int i = 0; i < d->groups[g]->childCount(); ++i) {
			if(d->groups[g]->child(i)->text(0) == name) {
				return d->groups[g]->child(i);
			}
		}
	}
	return nullptr;
}

QStringList ThemesTab::presetNames() const {
	QStringList result;
	for(int i = 0; i < preset->count(); ++i) {
		result << preset->itemText(i);
	}
	return result;
}

void ThemesTab::setTextColor(const QColor& color) {
	if(auto* style = d->selected()) {
		style->customText = true;
		style->textColor = colorRefOf(color);
		d->updateGlobalText(style);
		d->update(style);
		d->handleSelectionChanged();
	}
}

void ThemesTab::setBackgroundColor(const QColor& color) {
	if(auto* style = d->selected()) {
		style->customBackground = true;
		style->backgroundColor = colorRefOf(color);
		d->update(style);
		d->handleSelectionChanged();
	}
}

void ThemesTab::refresh() {
	if(!d->globalStyle) {
		return;
	}
	// Edits made here come first.
	if(d->applyScheduled) {
		d->apply();
	}
	// Settings (user matching) or the toolbar's theme picker may have changed what is shown.
	const auto current = dcpp::UserMatchManager::getInstance()->getList();
	bool sameMatches = current.size() == d->matches.size();
	for(size_t i = 0; sameMatches && i < current.size(); ++i) {
		const auto& a = current[i];
		const auto& b = d->matches[i];
		sameMatches = a.name == b.name && a.style.font == b.style.font && a.style.textColor == b.style.textColor &&
			a.style.bgColor == b.style.bgColor && a.isSet(UserMatch::GENERATED) == b.isSet(UserMatch::GENERATED);
	}
	const auto shown = d->snapshot();
	const auto stored = ThemeManager::capture();
	if(sameMatches && shown.fonts == stored.fonts && shown.colors == stored.colors && mode->currentIndex() == std::clamp(SETTING(THEME_MODE), 0, 2)) {
		return;
	}
	d->reloadFromSettings();
}

}
