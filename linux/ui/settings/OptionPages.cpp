/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "OptionPages.h"

#include <dcpp/core/io/File.h>
#include <dcpp/recents/WindowManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QSlider>
#include <QSpinBox>
#include <QTabBar>
#include <QVBoxLayout>

#include <QRegularExpression>

#include <algorithm>
#include <map>

using namespace dcpp;

namespace nox {

// ---- Appearance ----------------------------------------------------------------------------------------------

const SettingsPage::ListItem AppearancePage::listItems[] = {
	{ SettingsManager::MINIMIZE_TRAY, QT_TR_NOOP("Minimize to tray"), "IDH_SETTINGS_APPEARANCE_MINIMIZE_TRAY", nullptr, nullptr },
	{ SettingsManager::ALWAYS_TRAY, QT_TR_NOOP("Always display tray icon"), "IDH_SETTINGS_APPEARANCE_ALWAYS_TRAY", nullptr, nullptr },
	{ SettingsManager::TIME_STAMPS, QT_TR_NOOP("Show timestamps in chat by default"), "IDH_SETTINGS_APPEARANCE_TIME_STAMPS", nullptr, nullptr },
	{ SettingsManager::STATUS_IN_CHAT, QT_TR_NOOP("View status messages in chat"), "IDH_SETTINGS_APPEARANCE_STATUS_IN_CHAT", nullptr, nullptr },
	{ SettingsManager::FILTER_MESSAGES, QT_TR_NOOP("Filter spam messages"), "IDH_SETTINGS_APPEARANCE_FILTER_MESSAGES", nullptr, nullptr },
	{ SettingsManager::SHOW_JOINS, QT_TR_NOOP("Show joins / parts in chat by default"), "IDH_SETTINGS_APPEARANCE_SHOW_JOINS", nullptr, nullptr },
	{ SettingsManager::FAV_SHOW_JOINS, QT_TR_NOOP("Only show joins / parts for favorite users"), "IDH_SETTINGS_APPEARANCE_FAV_SHOW_JOINS", nullptr, nullptr },
	{ SettingsManager::SORT_FAVUSERS_FIRST, QT_TR_NOOP("Sort favorite users first"), "IDH_SETTINGS_APPEARANCE_SORT_FAVUSERS_FIRST", nullptr, nullptr },
	{ SettingsManager::GET_USER_COUNTRY, QT_TR_NOOP("Guess user country from IP"), "IDH_SETTINGS_APPEARANCE_GET_USER_COUNTRY", nullptr, nullptr },
	// (the Windows page also has the previews of the windows in the taskbar here)
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

AppearancePage::AppearancePage(QWidget* parent) :
SettingsPage(parent, "IDH_APPEARANCEPAGE"),
options(nullptr),
languages(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	{
		auto group = addGroup(tr("Options"), nullptr);
		grid->addWidget(group, 0, 0);
		options = new CheckList(this);
		vbox(group)->addWidget(options);
	}

	{
		auto cur = hbox();
		cur->setSpacing(grid->spacing());
		grid->addLayout(cur, 1, 0);

		auto group = addGroup(tr("Timestamp format"), "IDH_SETTINGS_APPEARANCE_TIMESTAMP_FORMAT");
		auto box = new QLineEdit(this);
		box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		items.push_back({ box, SettingsManager::TIME_STAMPS_FORMAT, Str });
		vbox(group)->addWidget(box);
		cur->addWidget(group);

		group = addGroup(tr("Country format"), "IDH_SETTINGS_APPEARANCE_COUNTRY_FORMAT");
		box = new QLineEdit(this);
		box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		items.push_back({ box, SettingsManager::COUNTRY_FORMAT, Str });
		vbox(group)->addWidget(box);
		cur->addWidget(group);
		cur->addStretch(1);
	}

	{
		auto group = addGroup(tr("Height of the message editing box"), "IDH_SETTINGS_APPEARANCE_MESSAGE_LINES");
		grid->addWidget(group, 2, 0);

		auto cur = hbox(group);
		cur->addWidget(makeLabel(tr("Keep it between")));
		auto spin = makeSpinBox(1, 32767, this);
		items.push_back({ spin, SettingsManager::MIN_MESSAGE_LINES, IntSpin });
		cur->addWidget(spin);
		cur->addWidget(makeLabel(tr("and")));
		spin = makeSpinBox(1, 32767, this);
		items.push_back({ spin, SettingsManager::MAX_MESSAGE_LINES, IntSpin });
		cur->addWidget(spin);
		cur->addWidget(makeLabel(tr("lines")));
		cur->addStretch(1);
	}

	{
		auto group = addGroup(tr("Language"), "IDH_SETTINGS_APPEARANCE_LANGUAGE");
		grid->addWidget(group, 3, 0);
		languages = new QComboBox(this);
		setHelp(languages, "IDH_SETTINGS_APPEARANCE_LANGUAGE");
		vbox(group)->addWidget(languages);
	}

	grid->addWidget(makeLabel(tr("Note: some of these options require that you restart NoxDC++"), "IDH_SETTINGS_APPEARANCE_REQUIRES_RESTART"), 4, 0);

	read(items);
	read(listItems, options);

	// the languages that have translations installed
	std::map<std::string, std::string, noCaseStringLess> langs;
	langs["en"] = "English (United States)";

	for(auto& i : File::findFiles(Util::getPath(Util::PATH_LOCALE), "*")) {
		const std::string dir = i + "LC_MESSAGES" PATH_SEPARATOR_STR;
		const auto files = File::findFiles(dir, "*.mo");
		if(std::find(files.begin(), files.end(), dir + "dcpp.mo") == files.end() &&
			std::find(files.begin(), files.end(), dir + "dcpp-win32.mo") == files.end())
		{
			continue;
		}

		const auto text = Util::getLastDir(i);
		try {
			langs[text] = File(i + "name.txt", File::READ, File::OPEN).read();
		} catch(const FileException&) {
			langs[text] = "";
		}
	}

	languages->addItem(tr("Default"));

	int selected = 0, j = 1;
	const std::string& cur = SETTING(LANGUAGE);
	for(auto& i : langs) {
		auto text = i.first;
		if(!i.second.empty()) {
			text += ": " + i.second;
		}
		languages->addItem(QString::fromStdString(text));

		if(selected == 0 && (i.first == cur || (i.first == "en" && cur == "C"))) {
			selected = j;
		} else {
			++j;
		}
	}

	languages->setCurrentIndex(selected);
}

void AppearancePage::write() {
	SettingsPage::write(items);
	SettingsPage::write(options);

	auto lang = languages->currentText();
	const auto col = lang.indexOf(QLatin1Char(':'));
	if(col >= 0) {
		lang = lang.left(col);
	}

	if(lang == tr("Default")) {
		SettingsManager::getInstance()->set(SettingsManager::LANGUAGE, "");
	} else if(lang == QStringLiteral("en")) {
		SettingsManager::getInstance()->set(SettingsManager::LANGUAGE, "C");
	} else {
		SettingsManager::getInstance()->set(SettingsManager::LANGUAGE, lang.toStdString());
	}
}

// ---- Tabs ----------------------------------------------------------------------------------------------------

const SettingsPage::ListItem TabsPage::listItems[] = {
	{ SettingsManager::BOLD_HUB, QT_TR_NOOP("Hub"), "IDH_SETTINGS_TABS_BOLD_HUB", nullptr, nullptr },
	{ SettingsManager::BOLD_PM, QT_TR_NOOP("Private message"), "IDH_SETTINGS_TABS_BOLD_PM", nullptr, nullptr },
	{ SettingsManager::BOLD_FL, QT_TR_NOOP("File List"), "IDH_SETTINGS_TABS_BOLD_FL", nullptr, nullptr },
	{ SettingsManager::BOLD_SEARCH, QT_TR_NOOP("Search"), "IDH_SETTINGS_TABS_BOLD_SEARCH", nullptr, nullptr },
	{ SettingsManager::BOLD_SYSTEM_LOG, QT_TR_NOOP("System Log"), "IDH_SETTINGS_TABS_BOLD_SYSTEM_LOG", nullptr, nullptr },
	{ SettingsManager::BOLD_QUEUE, QT_TR_NOOP("Download Queue"), "IDH_SETTINGS_TABS_BOLD_QUEUE", nullptr, nullptr },
	{ SettingsManager::BOLD_FINISHED_DOWNLOADS, QT_TR_NOOP("Finished Downloads"), "IDH_SETTINGS_TABS_BOLD_FINISHED_DOWNLOADS", nullptr, nullptr },
	{ SettingsManager::BOLD_FINISHED_UPLOADS, QT_TR_NOOP("Finished Uploads"), "IDH_SETTINGS_TABS_BOLD_FINISHED_UPLOADS", nullptr, nullptr },
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

TabsPage::TabsPage(QWidget* parent) :
SettingsPage(parent, "IDH_TABSPAGE"),
dcppDraw(nullptr),
buttonStyle(nullptr),
browserTheme(nullptr),
themeGroup(nullptr),
tabWidth(nullptr),
previewHost(nullptr),
preview(nullptr),
options(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(3, 1);

	{
		auto cur = hbox();
		cur->setSpacing(3);
		grid->addLayout(cur, 0, 0);

		auto group = addGroup(tr("Drawing (restart required)"), "IDH_SETTINGS_TABS_DRAW");
		auto cur2 = vbox(group);
		dcppDraw = makeRadio(tr("Let NoxDC++ draw tabs"), nullptr, this);
		connect(dcppDraw, &QRadioButton::clicked, this, [this] { createPreview(); themeGroup->setEnabled(true); });
		auto button = makeRadio(tr("Use standard tabs"), nullptr, this);
		connect(button, &QRadioButton::clicked, this, [this] { createPreview(); themeGroup->setEnabled(false); });
		cur2->addWidget(dcppDraw);
		cur2->addWidget(button);
		if(SETTING(TAB_STYLE) & SettingsManager::TAB_STYLE_OD) {
			dcppDraw->setChecked(true);
		} else {
			button->setChecked(true);
		}
		cur->addWidget(group);

		group = addGroup(tr("Style (restart required)"), "IDH_SETTINGS_TABS_STYLE");
		cur2 = vbox(group);
		button = makeRadio(tr("Tab style"), nullptr, this);
		connect(button, &QRadioButton::clicked, this, [this] { createPreview(); });
		buttonStyle = makeRadio(tr("Button style"), nullptr, this);
		connect(buttonStyle, &QRadioButton::clicked, this, [this] { createPreview(); });
		cur2->addWidget(button);
		cur2->addWidget(buttonStyle);
		if(SETTING(TAB_STYLE) & SettingsManager::TAB_STYLE_BUTTONS) {
			buttonStyle->setChecked(true);
		} else {
			button->setChecked(true);
		}
		cur->addWidget(group);

		auto theme = addGroup(tr("Theme (restart required)"), "IDH_SETTINGS_TABS_STYLE");
		themeGroup = theme;
		cur2 = vbox(theme);
		button = makeRadio(tr("Default theme"), nullptr, this);
		connect(button, &QRadioButton::clicked, this, [this] { createPreview(); });
		browserTheme = makeRadio(tr("Browser theme"), nullptr, this);
		connect(browserTheme, &QRadioButton::clicked, this, [this] { createPreview(); });
		cur2->addWidget(button);
		cur2->addWidget(browserTheme);
		if(browserTheme->isEnabled() && (SETTING(TAB_STYLE) & SettingsManager::TAB_STYLE_BROWSER)) {
			browserTheme->setChecked(true);
		} else {
			button->setChecked(true);
		}
		if(!(SETTING(TAB_STYLE) & SettingsManager::TAB_STYLE_OD)) {
			theme->setEnabled(false);
		}
		cur->addWidget(theme);
		cur->addStretch(1);
	}

	{
		auto group = addGroup(tr("Tab width"), "IDH_SETTINGS_TAB_WIDTH");
		grid->addWidget(group, 1, 0);
		auto cur = vbox(group);
		tabWidth = new QSlider(Qt::Horizontal, this);
		tabWidth->setRange(100, 1000);
		tabWidth->setValue(SETTING(TAB_WIDTH));
		tabWidth->setFixedHeight(30);
		connect(tabWidth, &QSlider::valueChanged, this, [this] { updateWidth(); });
		cur->addWidget(tabWidth);
	}

	{
		auto group = addGroup(tr("Preview"), "IDH_SETTINGS_TAB_PREVIEW");
		grid->addWidget(group, 2, 0);
		auto cur = vbox(group);
		previewHost = new QWidget(this);
		previewHost->setFixedHeight(100);
		vbox(previewHost);
		cur->addWidget(previewHost);

		createPreview();
	}

	{
		auto group = addGroup(tr("Tab highlight on content change"), nullptr);
		grid->addWidget(group, 3, 0);
		options = new CheckList(this);
		vbox(group)->addWidget(options);
	}

	read(listItems, options);
}

void TabsPage::write() {
	int tabStyle = 0;
	if(dcppDraw->isChecked()) {
		tabStyle |= SettingsManager::TAB_STYLE_OD;
	}
	if(buttonStyle->isChecked()) {
		tabStyle |= SettingsManager::TAB_STYLE_BUTTONS;
	}
	if(browserTheme->isChecked()) {
		tabStyle |= SettingsManager::TAB_STYLE_BROWSER;
	}
	SettingsManager::getInstance()->set(SettingsManager::TAB_STYLE, tabStyle);

	SettingsManager::getInstance()->set(SettingsManager::TAB_WIDTH, tabWidth->value());

	SettingsPage::write(options);
}

void TabsPage::createPreview() {
	// the tabs as the choices say they will look: a strip of four disabled tabs
	delete preview;

	preview = new QTabBar(previewHost);
	preview->setEnabled(false);
	preview->setExpanding(false);
	preview->setDrawBase(true);
	preview->addTab(tr("Example hub tab"));
	preview->addTab(tr("Selected tab"));
	preview->addTab(tr("Highlighted tab"));
	preview->addTab(tr("Yet another tab"));
	preview->setCurrentIndex(1);
	preview->setTabTextColor(2, QColor(0xc0, 0x00, 0x00));
	if(buttonStyle->isChecked()) {
		preview->setStyleSheet(QStringLiteral("QTabBar::tab { border: 1px solid palette(mid); border-radius: 3px; margin: 1px; padding: 3px 6px; }"));
	}
	previewHost->layout()->addWidget(preview);
	preview->show();
	updateWidth();
}

void TabsPage::updateWidth() {
	if(!preview) {
		return;
	}
	// the strip keeps its tabs as wide as the slider says, at most
	preview->setProperty("tabWidth", tabWidth->value());
	for(int i = 0; i < preview->count(); ++i) {
		preview->setTabToolTip(i, preview->tabText(i));
	}
	const auto width = tabWidth->value();
	auto sheet = preview->styleSheet();
	sheet.remove(QRegularExpression(QStringLiteral("QTabBar::tab \\{ max-width:[^}]*\\}")));
	preview->setStyleSheet(sheet + QStringLiteral("QTabBar::tab { max-width: %1px; }").arg(width));
}

// ---- Windows -------------------------------------------------------------------------------------------------

const SettingsPage::ListItem WindowsPage::optionItems[] = {
	{ SettingsManager::POPUP_PMS, QT_TR_NOOP("Open private messages in their own window"), "IDH_SETTINGS_WINDOWS_POPUP_PMS", nullptr, nullptr },
	{ SettingsManager::POPUP_HUB_PMS, QT_TR_NOOP("Open private messages from bots in their own window"), "IDH_SETTINGS_WINDOWS_POPUP_HUB_PMS", nullptr, nullptr },
	{ SettingsManager::POPUP_BOT_PMS, QT_TR_NOOP("Open private messages from the hub in their own window"), "IDH_SETTINGS_WINDOWS_POPUP_BOT_PMS", nullptr, nullptr },
	{ SettingsManager::POPUNDER_FILELIST, QT_TR_NOOP("Open new file list windows in the background"), "IDH_SETTINGS_WINDOWS_POPUNDER_FILELIST", nullptr, nullptr },
	{ SettingsManager::POPUNDER_PM, QT_TR_NOOP("Open new private message windows in the background"), "IDH_SETTINGS_WINDOWS_POPUNDER_PM", nullptr, nullptr },
	{ SettingsManager::JOIN_OPEN_NEW_WINDOW, QT_TR_NOOP("Open new window when using /join"), "IDH_SETTINGS_WINDOWS_JOIN_OPEN_NEW_WINDOW", nullptr, nullptr },
	{ SettingsManager::IGNORE_HUB_PMS, QT_TR_NOOP("Ignore private messages from the hub"), "IDH_SETTINGS_WINDOWS_IGNORE_HUB_PMS", nullptr, nullptr },
	{ SettingsManager::IGNORE_BOT_PMS, QT_TR_NOOP("Ignore private messages from bots"), "IDH_SETTINGS_WINDOWS_IGNORE_BOT_PMS", nullptr, nullptr },
	{ SettingsManager::TOGGLE_ACTIVE_WINDOW, QT_TR_NOOP("Toggle window when selecting an active tab"), "IDH_SETTINGS_WINDOWS_TOGGLE_ACTIVE_WINDOW", nullptr, nullptr },
	{ SettingsManager::PROMPT_PASSWORD, QT_TR_NOOP("Popup box to input password for hubs"), "IDH_SETTINGS_WINDOWS_PROMPT_PASSWORD", nullptr, nullptr },
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

const SettingsPage::ListItem WindowsPage::confirmItems[] = {
	{ SettingsManager::CONFIRM_EXIT, QT_TR_NOOP("Confirm application exit"), "IDH_SETTINGS_WINDOWS_CONFIRM_EXIT", nullptr, nullptr },
	{ SettingsManager::CONFIRM_HUB_CLOSING, QT_TR_NOOP("Confirm hub closing"), "IDH_SETTINGS_WINDOWS_CONFIRM_HUB_CLOSING", nullptr, nullptr },
	{ SettingsManager::CONFIRM_HUB_REMOVAL, QT_TR_NOOP("Confirm favorite hub removal"), "IDH_SETTINGS_WINDOWS_CONFIRM_HUB_REMOVAL", nullptr, nullptr },
	{ SettingsManager::CONFIRM_USER_REMOVAL, QT_TR_NOOP("Confirm favorite user removal"), "IDH_SETTINGS_WINDOWS_CONFIRM_USER_REMOVAL", nullptr, nullptr },
	{ SettingsManager::CONFIRM_ITEM_REMOVAL, QT_TR_NOOP("Confirm item removal in download queue"), "IDH_SETTINGS_WINDOWS_CONFIRM_ITEM_REMOVAL", nullptr, nullptr },
	{ SettingsManager::CONFIRM_ADLS_REMOVAL, QT_TR_NOOP("Confirm ADL Search removal"), "IDH_SETTINGS_WINDOWS_CONFIRM_ADLS_REMOVAL", nullptr, nullptr },
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

WindowsPage::WindowsPage(QWidget* parent) :
SettingsPage(parent, "IDH_WINDOWSPAGE"),
options(nullptr),
confirm(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);
	grid->setRowStretch(1, 1);

	auto group = addGroup(tr("Window options"), nullptr);
	grid->addWidget(group, 0, 0);
	options = new CheckList(this);
	vbox(group)->addWidget(options);

	group = addGroup(tr("Confirm dialog options"), nullptr);
	grid->addWidget(group, 1, 0);
	confirm = new CheckList(this);
	vbox(group)->addWidget(confirm);

	read(optionItems, options);
	read(confirmItems, confirm);
}

void WindowsPage::write() {
	SettingsPage::write(options);
	SettingsPage::write(confirm);
}

// ---- History -------------------------------------------------------------------------------------------------

namespace {

// a group of rows: the text on the right (the label is aligned to the right), a spin box
QGridLayout* addSubGrid(QGroupBox* group) {
	auto cur = gridOf(group);
	cur->setColumnStretch(0, 1);
	return cur;
}

QSpinBox* addBox(SettingsPage* page, QGridLayout* grid, int row, const QString& text, const char* helpId) {
	auto label = new QLabel(text, page);
	setHelp(label, helpId);
	grid->addWidget(label, row, 0, Qt::AlignRight | Qt::AlignBottom);

	auto box = makeSpinBox(0, 32767, page);
	setHelp(box, helpId);
	grid->addWidget(box, row, 1);
	return box;
}

}

HistoryPage::HistoryPage(QWidget* parent) :
SettingsPage(parent, "IDH_HISTORYPAGE"),
hubRecents(nullptr),
pmRecents(nullptr),
flRecents(nullptr),
hubRecentsInit(WindowManager::getInstance()->getMaxRecentItems(WindowManager::hub())),
pmRecentsInit(WindowManager::getInstance()->getMaxRecentItems("PM")),
flRecentsInit(WindowManager::getInstance()->getMaxRecentItems("DirectoryListing"))
{
	grid->setColumnStretch(1, 1);
	grid->setRowStretch(3, 1);

	{
		auto group = addGroup(tr("Chat lines to recall from history when opening a window"), nullptr);
		group->setProperty("titleRight", true);
		grid->addWidget(group, 0, 0, Qt::AlignLeft);
		auto cur = addSubGrid(group);

		auto box = addBox(this, cur, 0, tr("Hubs"), "IDH_SETTINGS_HISTORY_CHAT_HUBS");
		items.push_back({ box, SettingsManager::HUB_LAST_LOG_LINES, IntSpin });
		box = addBox(this, cur, 1, tr("Private messages"), "IDH_SETTINGS_HISTORY_CHAT_PM");
		items.push_back({ box, SettingsManager::PM_LAST_LOG_LINES, IntSpin });
	}

	// these three are not settings but the limits of the lists of recent windows: they are written by hand
	{
		auto group = addGroup(tr("Maximum number of recent items to save"), nullptr);
		group->setProperty("titleRight", true);
		grid->addWidget(group, 1, 0, Qt::AlignLeft);
		auto cur = addSubGrid(group);

		hubRecents = addBox(this, cur, 0, tr("Recent hubs"), "IDH_SETTINGS_HISTORY_RECENT_HUBS");
		hubRecents->setValue(static_cast<int>(hubRecentsInit));
		pmRecents = addBox(this, cur, 1, tr("Recent PMs"), "IDH_SETTINGS_HISTORY_RECENT_PMS");
		pmRecents->setValue(static_cast<int>(pmRecentsInit));
		flRecents = addBox(this, cur, 2, tr("Recent file lists"), "IDH_SETTINGS_HISTORY_RECENT_FLS");
		flRecents->setValue(static_cast<int>(flRecentsInit));
	}

	{
		auto group = addGroup(tr("Search history"), nullptr);
		group->setProperty("titleRight", true);
		grid->addWidget(group, 2, 0, Qt::AlignLeft);
		auto cur = addSubGrid(group);
		auto box = addBox(this, cur, 0, tr("Search history"), "IDH_SETTINGS_HISTORY_SEARCH_HISTORY");
		items.push_back({ box, SettingsManager::SEARCH_HISTORY, IntSpin });
	}

	read(items);
}

void HistoryPage::write() {
	SettingsPage::write(items);

	auto wm = WindowManager::getInstance();
	unsigned max = static_cast<unsigned>(hubRecents->value());
	if(max != hubRecentsInit) {
		wm->setMaxRecentItems(WindowManager::hub(), max);
	}

	max = static_cast<unsigned>(pmRecents->value());
	if(max != pmRecentsInit) {
		wm->setMaxRecentItems("PM", max);
	}

	max = static_cast<unsigned>(flRecents->value());
	if(max != flRecentsInit) {
		wm->setMaxRecentItems("DirectoryListing", max);
	}
}

}
