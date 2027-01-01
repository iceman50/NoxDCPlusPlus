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
#include "DesktopIntegration.h"
#include "Icons.h"

#include <dcpp/recents/WindowManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include <QComboBox>
#include <QDir>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QRadioButton>
#include <QSlider>
#include <QSpinBox>
#include <QCheckBox>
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
#ifdef Q_OS_WIN
	{ SettingsManager::ENABLE_TASKBAR_PREVIEW, QT_TR_NOOP("Enable window previews in the taskbar (requires restart)"), "IDH_SETTINGS_APPEARANCE_TASKBAR_PREVIEW", nullptr, nullptr },
#endif
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

namespace {

/** The name of a language, with the one it has itself, or with the country when there is a translation for that: "German (Deutsch)",
"Portuguese (Brazil)". */
QString languageName(const QString& code) {
	const QLocale locale(code);
	if(locale.language() == QLocale::C) {
		return QString();
	}
	const auto name = QLocale::languageToString(locale.language());
	const auto more = code.contains(QLatin1Char('_')) ? QLocale::territoryToString(locale.territory()) : locale.nativeLanguageName();
	return more.isEmpty() || more == name ? name : QStringLiteral("%1 (%2)").arg(name, more);
}

}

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
		options->setAccessibleName(tr("Options"));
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
	options->item(0)->setToolTip(desktop::minimizeNote());

	// the languages that have translations installed
	std::map<std::string, std::string, noCaseStringLess> langs;
	langs["en"] = "English (United States)";

	const QDir installed(QString::fromStdString(Util::getPath(Util::PATH_LOCALE)));
	for(const auto& code : installed.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
		if(installed.exists(code + QStringLiteral("/LC_MESSAGES/dcpp-win32.mo"))) {
			langs[code.toStdString()] = languageName(code).toStdString();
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
standard(nullptr),
buttonStyle(nullptr),
browserTheme(nullptr),
closeSelected(nullptr),
closeAll(nullptr),
closeNone(nullptr),
styleGroup(nullptr),
themeGroup(nullptr),
heightGroup(nullptr),
tabWidth(nullptr),
tabHeight(nullptr),
heightAuto(nullptr),
widthValue(nullptr),
heightValue(nullptr),
previewHost(nullptr),
preview(nullptr),
options(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(4, 1);

	const auto config = TabConfig::fromSettings();

	{
		auto cur = hbox();
		cur->setSpacing(3);
		grid->addLayout(cur, 0, 0);

		// The choices apply at once, to the strip of the preview and to the strip of the window; the settings dialog's Cancel
		// puts the saved ones back.
		auto group = addGroup(tr("Drawing"), "IDH_SETTINGS_TABS_DRAW");
		auto cur2 = vbox(group);
		dcppDraw = makeRadio(tr("Let NoxDC++ draw tabs"), nullptr, this);
		standard = makeRadio(tr("Use standard tabs"), nullptr, this);
		cur2->addWidget(dcppDraw);
		cur2->addWidget(standard);
		(config.ownerDraw ? dcppDraw : standard)->setChecked(true);
		cur->addWidget(group);

		group = addGroup(tr("Style"), "IDH_SETTINGS_TABS_STYLE");
		styleGroup = group;
		cur2 = vbox(group);
		auto tabStyle = makeRadio(tr("Tab style"), nullptr, this);
		buttonStyle = makeRadio(tr("Button style"), nullptr, this);
		cur2->addWidget(tabStyle);
		cur2->addWidget(buttonStyle);
		(config.buttons ? buttonStyle : tabStyle)->setChecked(true);
		cur->addWidget(group);

		group = addGroup(tr("Theme"), "IDH_SETTINGS_TABS_STYLE");
		themeGroup = group;
		cur2 = vbox(group);
		auto defaultTheme = makeRadio(tr("Default theme"), nullptr, this);
		browserTheme = makeRadio(tr("Browser theme"), nullptr, this);
		cur2->addWidget(defaultTheme);
		cur2->addWidget(browserTheme);
		(config.browser ? browserTheme : defaultTheme)->setChecked(true);
		cur->addWidget(group);
		cur->addStretch(1);
	}

	{
		auto cur = hbox();
		cur->setSpacing(3);
		grid->addLayout(cur, 1, 0);

		auto group = addGroup(tr("Tab width"), "IDH_SETTINGS_TAB_WIDTH");
		auto cur2 = vbox(group);
		tabWidth = new QSlider(Qt::Horizontal, this);
		tabWidth->setRange(100, 1000);
		tabWidth->setValue(config.width);
		tabWidth->setFixedHeight(30);
		cur2->addWidget(tabWidth);
		widthValue = new QLabel(this);
		widthValue->setAlignment(Qt::AlignCenter);
		cur2->addWidget(widthValue);
		cur->addWidget(group, 1);

		group = addGroup(tr("Tab height"), "IDH_SETTINGS_TAB_WIDTH");
		heightGroup = group;
		cur2 = vbox(group);
		heightAuto = makeCheck(tr("Automatic, for the font"), nullptr, this);
		heightAuto->setChecked(config.height <= 0);
		cur2->addWidget(heightAuto);
		tabHeight = new QSlider(Qt::Horizontal, this);
		tabHeight->setRange(20, 64);
		tabHeight->setValue(config.height > 0 ? config.height : 28);
		tabHeight->setFixedHeight(30);
		cur2->addWidget(tabHeight);
		heightValue = new QLabel(this);
		heightValue->setAlignment(Qt::AlignCenter);
		cur2->addWidget(heightValue);
		cur->addWidget(group, 1);
	}

	{
		auto group = addGroup(tr("Close button"), "IDH_SETTINGS_TABS_DRAW");
		grid->addWidget(group, 2, 0);
		auto cur = hbox(group);
		closeSelected = makeRadio(tr("On the tab in front"), nullptr, this);
		closeAll = makeRadio(tr("On every tab"), nullptr, this);
		closeNone = makeRadio(tr("None (a middle click closes)"), nullptr, this);
		cur->addWidget(closeSelected);
		cur->addWidget(closeAll);
		cur->addWidget(closeNone);
		cur->addStretch(1);
		(config.closeButton == dcpp::SettingsManager::TAB_CLOSE_ALL ? closeAll :
			config.closeButton == dcpp::SettingsManager::TAB_CLOSE_NONE ? closeNone : closeSelected)->setChecked(true);
	}

	{
		auto group = addGroup(tr("Preview"), "IDH_SETTINGS_TAB_PREVIEW");
		grid->addWidget(group, 3, 0);
		auto cur = vbox(group);
		previewHost = new QWidget(this);
		previewHost->setFixedHeight(78);   // (the highest tab has 64 pixels)
		auto box = vbox(previewHost);
		box->setAlignment(Qt::AlignTop);
		cur->addWidget(previewHost);

		// The strip as it is, with four tabs: one with a hub's icon, the one in front, a marked one, and another.
		preview = new NoxTabBar(previewHost);
		// It is only to look at. (A strip that is switched off would be gray, not as the tabs will be.)
		preview->setAttribute(Qt::WA_TransparentForMouseEvents);
		preview->setFocusPolicy(Qt::NoFocus);
		preview->addTab(resIcon("HubOn"), tr("Example hub tab"));
		preview->addTab(resIcon("DCPlusPlus"), tr("Selected tab"));
		preview->addTab(resIcon("DCPlusPlus"), tr("Highlighted tab"));
		preview->addTab(resIcon("DCPlusPlus"), tr("Yet another tab"));
		preview->setCurrentIndex(1);
		preview->setMarked(2, true);
		box->addWidget(preview);
	}

	{
		auto group = addGroup(tr("Tab highlight on content change"), nullptr);
		grid->addWidget(group, 4, 0);
		options = new CheckList(this);
		options->setAccessibleName(tr("Tab highlight on content change"));
		vbox(group)->addWidget(options);
	}

	read(listItems, options);

	// Of a pair of choices one that is chosen has the other one go: it is enough to listen to one.
	for(auto* button: { dcppDraw, buttonStyle, browserTheme, closeSelected, closeAll, closeNone }) {
		connect(button, &QRadioButton::toggled, this, [this] { changed(); });
	}
	connect(heightAuto, &QCheckBox::toggled, this, [this] { changed(); });
	connect(tabWidth, &QSlider::valueChanged, this, [this] { changed(); });
	connect(tabHeight, &QSlider::valueChanged, this, [this] { changed(); });
	changed();
}

TabConfig TabsPage::choice() const {
	TabConfig config;
	config.ownerDraw = dcppDraw->isChecked();
	config.buttons = buttonStyle->isChecked();
	config.browser = browserTheme->isChecked();
	config.width = tabWidth->value();
	config.height = heightAuto->isChecked() ? 0 : tabHeight->value();
	config.closeButton = closeAll->isChecked() ? int(dcpp::SettingsManager::TAB_CLOSE_ALL) :
		closeNone->isChecked() ? int(dcpp::SettingsManager::TAB_CLOSE_NONE) : int(dcpp::SettingsManager::TAB_CLOSE_SELECTED);
	return config;
}

NoxTabBar* TabsPage::mainBar() const {
	// The strip of the window the dialog belongs to (not the preview, which is in the dialog).
	auto* dialog = window();
	auto* owner = dialog ? dialog->parentWidget() : nullptr;
	if(!owner) {
		return nullptr;
	}
	for(auto* bar: owner->findChildren<NoxTabBar*>()) {
		if(bar != preview && !dialog->isAncestorOf(bar)) {
			return bar;
		}
	}
	return nullptr;
}

void TabsPage::changed() {
	const auto config = choice();
	// Standard tabs are the system's: the style and theme choices and the height are for the tabs drawn here.
	styleGroup->setEnabled(config.ownerDraw);
	themeGroup->setEnabled(config.ownerDraw);
	heightGroup->setEnabled(config.ownerDraw);
	tabHeight->setEnabled(!heightAuto->isChecked());
	if(config.ownerDraw) {
		widthValue->setText(tr("%1 px").arg(config.width));
		heightValue->setText(config.height > 0 ? tr("%1 px").arg(config.height) : tr("%1 px (automatic)").arg(preview->tabHeight()));
	} else {
		// With standard tabs the width is a limit on the length of a title.
		const int limit = (config.width - 100) / 9;
		widthValue->setText(limit <= 3 ? tr("No limit on titles") : tr("Titles of %1 characters at most").arg(limit));
		heightValue->setText(tr("The height of the system's tabs"));
	}
	preview->setConfig(config);
	if(auto* bar = mainBar()) {
		bar->setConfig(config);
	}
	// The automatic height shows what it comes to for this style.
	if(config.ownerDraw && config.height <= 0) {
		heightValue->setText(tr("%1 px (automatic)").arg(preview->tabHeight()));
	}
}

void TabsPage::write() {
	const auto config = choice();
	int tabStyle = 0;
	if(config.ownerDraw) {
		tabStyle |= SettingsManager::TAB_STYLE_OD;
	}
	if(config.buttons) {
		tabStyle |= SettingsManager::TAB_STYLE_BUTTONS;
	}
	if(config.browser) {
		tabStyle |= SettingsManager::TAB_STYLE_BROWSER;
	}
	auto* settings = SettingsManager::getInstance();
	settings->set(SettingsManager::TAB_STYLE, tabStyle);
	settings->set(SettingsManager::TAB_WIDTH, config.width);
	settings->set(SettingsManager::TAB_HEIGHT, config.height);
	settings->set(SettingsManager::TAB_CLOSE_BUTTON, config.closeButton);

	SettingsPage::write(options);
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
confirm(nullptr),
doubleClick(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);
	grid->setRowStretch(1, 1);

	auto group = addGroup(tr("Window options"), nullptr);
	grid->addWidget(group, 0, 0);
	options = new CheckList(this);
	options->setAccessibleName(tr("Window options"));
	vbox(group)->addWidget(options);

	group = addGroup(tr("Confirm dialog options"), nullptr);
	grid->addWidget(group, 1, 0);
	confirm = new CheckList(this);
	confirm->setAccessibleName(tr("Confirm dialog options"));
	vbox(group)->addWidget(confirm);

	// What a double click on a user does (Linux): the list of users and a name in the chat.
	group = addGroup(tr("Double click on a user"), "IDH_SETTINGS_WINDOWS_USER_DOUBLE_CLICK");
	grid->addWidget(group, 2, 0);
	doubleClick = new QComboBox(this);
	doubleClick->setObjectName(QStringLiteral("userDoubleClick"));
	setHelp(doubleClick, "IDH_SETTINGS_WINDOWS_USER_DOUBLE_CLICK");
	doubleClick->addItem(tr("Get file list"), SettingsManager::USER_DOUBLE_CLICK_GET_LIST);
	doubleClick->addItem(tr("Browse file list"), SettingsManager::USER_DOUBLE_CLICK_BROWSE_LIST);
	doubleClick->addItem(tr("Send private message"), SettingsManager::USER_DOUBLE_CLICK_PRIVATE_MESSAGE);
	doubleClick->addItem(tr("Insert name in message"), SettingsManager::USER_DOUBLE_CLICK_MENTION);
	const int chosen = doubleClick->findData(SettingsManager::getInstance()->get(SettingsManager::USER_DOUBLE_CLICK));
	doubleClick->setCurrentIndex(chosen >= 0 ? chosen : 0);
	vbox(group)->addWidget(doubleClick);

	read(optionItems, options);
	read(confirmItems, confirm);
}

void WindowsPage::write() {
	SettingsPage::write(options);
	SettingsPage::write(confirm);
	SettingsManager::getInstance()->set(SettingsManager::USER_DOUBLE_CLICK, doubleClick->currentData().toInt());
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
	grid->addWidget(label, row, 0, Qt::AlignRight | Qt::AlignVCenter);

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
