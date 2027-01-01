/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "AdvancedPages.h"

#include "Dialogs.h"

#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/util/Util.h>

#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

// ---- Logs ----------------------------------------------------------------------------------------------------

const SettingsPage::ListItem LogPage::listItems[] = {
	{ SettingsManager::LOG_MAIN_CHAT, QT_TR_NOOP("Log main chat"), "IDH_SETTINGS_LOG_MAIN_CHAT", nullptr, nullptr },
	{ SettingsManager::LOG_PRIVATE_CHAT, QT_TR_NOOP("Log private chat"), "IDH_SETTINGS_LOG_PRIVATE_CHAT", nullptr, nullptr },
	{ SettingsManager::LOG_DOWNLOADS, QT_TR_NOOP("Log downloaded segments"), "IDH_SETTINGS_LOG_DOWNLOADS", nullptr, nullptr },
	{ SettingsManager::LOG_FINISHED_DOWNLOADS, QT_TR_NOOP("Log finished downloads"), "IDH_SETTINGS_LOG_FINISHED_DOWNLOADS", nullptr, nullptr },
	{ SettingsManager::LOG_UPLOADS, QT_TR_NOOP("Log uploaded segments"), "IDH_SETTINGS_LOG_UPLOADS", nullptr, nullptr },
	{ SettingsManager::LOG_SYSTEM, QT_TR_NOOP("Log system messages"), "IDH_SETTINGS_LOG_SYSTEM", nullptr, nullptr },
	{ SettingsManager::LOG_STATUS_MESSAGES, QT_TR_NOOP("Log status messages"), "IDH_SETTINGS_LOG_STATUS_MESSAGES", nullptr, nullptr },
	{ SettingsManager::LOG_FILELIST_TRANSFERS, QT_TR_NOOP("Log filelist transfers"), "IDH_SETTINGS_LOG_FILELIST_TRANSFERS", nullptr, nullptr },
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

LogPage::LogPage(QWidget* parent) :
SettingsPage(parent, "IDH_LOGPAGE"),
dir(nullptr),
options(nullptr),
logFormat(nullptr),
logFile(nullptr),
oldSelection(-1)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	auto group = addGroup(tr("Logging"), nullptr);
	grid->addWidget(group, 0, 0);

	auto column = vbox(group);

	{
		auto cur = gridOf();
		cur->setColumnStretch(1, 1);
		column->addLayout(cur);

		auto label = makeLabel(tr("Directory"), "IDH_SETTINGS_LOG_DIRECTORY");
		cur->addWidget(label, 0, 0, Qt::AlignRight | Qt::AlignVCenter);

		dir = new QLineEdit(this);
		setHelp(dir, "IDH_SETTINGS_LOG_DIRECTORY");
		items.push_back({ dir, SettingsManager::LOG_DIRECTORY, Str });
		cur->addWidget(dir, 0, 1);

		auto browse = makeButton(tr("&Browse..."), "IDH_SETTINGS_LOG_DIRECTORY", this);
		connect(browse, &QPushButton::clicked, this, [this] { browseDirectory(dir, SettingsManager::LOG_DIRECTORY); });
		cur->addWidget(browse, 0, 2);
	}

	options = new CheckList(this);
	options->setAccessibleName(tr("Logs"));
	column->addWidget(options, 1);

	{
		auto cur = gridOf();
		cur->setColumnStretch(1, 1);
		column->addLayout(cur);

		cur->addWidget(makeLabel(tr("Format")), 0, 0, Qt::AlignRight | Qt::AlignVCenter);
		logFormat = new QLineEdit(this);
		cur->addWidget(logFormat, 0, 1);

		cur->addWidget(makeLabel(tr("Filename")), 1, 0, Qt::AlignRight | Qt::AlignVCenter);
		logFile = new QLineEdit(this);
		cur->addWidget(logFile, 1, 1);
	}

	{
		auto check = makeCheck(tr("Do not log the direct encrypted secure private chat"), "IDH_SETTINGS_DONT_LOG_CCPM_CHAT", this);
		items.push_back({ check, SettingsManager::DONT_LOG_CCPM, Bool });
		column->addWidget(check, 0, Qt::AlignLeft);
	}

	read(items);
	read(listItems, options);

	for(int i = 0; i < LogManager::LAST; ++i) {
		logOptions.emplace_back(
			QString::fromStdString(LogManager::getInstance()->getSetting(i, LogManager::FILE)),
			QString::fromStdString(LogManager::getInstance()->getSetting(i, LogManager::FORMAT)));
	}

	logFormat->setEnabled(false);
	logFile->setEnabled(false);

	connect(options, &QListWidget::currentRowChanged, this, [this] { handleSelectionChanged(); });
	// the check box of the selected log decides if its fields can be edited
	connect(options, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
		if(item == options->currentItem()) {
			logFormat->setEnabled(item->checkState() == Qt::Checked);
			logFile->setEnabled(item->checkState() == Qt::Checked);
		}
	});
}

void LogPage::write() {
	SettingsPage::write(items);
	SettingsPage::write(options);

	const string& s = SETTING(LOG_DIRECTORY);
	if(s.length() > 0 && s[s.length() - 1] != PATH_SEPARATOR) {
		SettingsManager::getInstance()->set(SettingsManager::LOG_DIRECTORY, s + PATH_SEPARATOR);
	}
	File::ensureDirectory(SETTING(LOG_DIRECTORY));

	// make sure we save the last edit too, the user might not have changed the selection
	getValues();

	for(int i = 0; i < LogManager::LAST; ++i) {
		string tmp = logOptions[i].first.toStdString();
		if(Util::stricmp(Util::getFileExt(tmp), ".log") != 0) {
			tmp += ".log";
		}

		LogManager::getInstance()->saveSetting(i, LogManager::FILE, tmp);
		LogManager::getInstance()->saveSetting(i, LogManager::FORMAT, logOptions[i].second.toStdString());
	}
}

void LogPage::handleSelectionChanged() {
	getValues();

	const int sel = options->currentRow();
	if(sel >= 0 && sel < LogManager::LAST) {
		const bool checkState = options->isChecked(sel);
		logFormat->setEnabled(checkState);
		logFile->setEnabled(checkState);

		logFile->setText(logOptions[sel].first);
		logFormat->setText(logOptions[sel].second);
	} else {
		logFormat->setEnabled(false);
		logFile->setEnabled(false);

		logFile->clear();
		logFormat->clear();
	}
	if(sel < LogManager::LAST) {
		oldSelection = sel;
	}
}

void LogPage::getValues() {
	if(oldSelection >= 0) {
		logOptions[oldSelection].first = logFile->text();
		logOptions[oldSelection].second = logFormat->text();
	}
}

// ---- Advanced ------------------------------------------------------------------------------------------------

// The options of the Windows page in its order. The ones that register the program with Windows do it here with the desktop
// (DesktopIntegration.h); the one that has the program draw its menus itself is not here, as Qt always draws them.
const SettingsPage::ListItem AdvancedPage::listItems[] = {
	{ SettingsManager::AUTO_FOLLOW, QT_TR_NOOP("Automatically follow redirects"), "IDH_SETTINGS_ADVANCED_AUTO_FOLLOW", nullptr, nullptr },
	{ SettingsManager::CLEAR_SEARCH, QT_TR_NOOP("Clear search box after each search"), "IDH_SETTINGS_ADVANCED_CLEAR_SEARCH", nullptr, nullptr },
	{ SettingsManager::LIST_DUPES, QT_TR_NOOP("Keep duplicate files in your file list"), "IDH_SETTINGS_ADVANCED_LIST_DUPES", nullptr, nullptr },
	{ SettingsManager::URL_HANDLER, QT_TR_NOOP("Open adc://, adcs://, dchub:// and nmdcs:// links with NoxDC++"), "IDH_SETTINGS_ADVANCED_URL_HANDLER", nullptr, nullptr },
	{ SettingsManager::MAGNET_REGISTER, QT_TR_NOOP("Open magnet: links with NoxDC++"), "IDH_SETTINGS_ADVANCED_MAGNET_REGISTER", nullptr, nullptr },
	{ SettingsManager::DCEXT_REGISTER, QT_TR_NOOP("Open .dcext2 files with NoxDC++"), "IDH_SETTINGS_ADVANCED_DCEXT_REGISTER", nullptr, nullptr },
	{ SettingsManager::KEEP_LISTS, QT_TR_NOOP("Don't delete file lists when exiting"), "IDH_SETTINGS_ADVANCED_KEEP_LISTS", nullptr, nullptr },
	{ SettingsManager::AUTO_KICK, QT_TR_NOOP("Automatically disconnect users who leave the hub"), "IDH_SETTINGS_ADVANCED_AUTO_KICK", nullptr, nullptr },
	{ SettingsManager::SFV_CHECK, QT_TR_NOOP("Enable automatic SFV checking"), "IDH_SETTINGS_ADVANCED_SFV_CHECK", nullptr, nullptr },
	{ SettingsManager::NO_AWAYMSG_TO_BOTS, QT_TR_NOOP("Don't send the away message to bots"), "IDH_SETTINGS_ADVANCED_NO_AWAYMSG_TO_BOTS", nullptr, nullptr },
	{ SettingsManager::ADLS_BREAK_ON_FIRST, QT_TR_NOOP("Break on first ADLSearch match"), "IDH_SETTINGS_ADVANCED_ADLS_BREAK_ON_FIRST", nullptr, nullptr },
	{ SettingsManager::COMPRESS_TRANSFERS, QT_TR_NOOP("Enable safe and compressed transfers"), "IDH_SETTINGS_ADVANCED_COMPRESS_TRANSFERS", nullptr, nullptr },
	{ SettingsManager::HUB_USER_COMMANDS, QT_TR_NOOP("Accept custom user commands from hub"), "IDH_SETTINGS_ADVANCED_HUB_USER_COMMANDS", nullptr, nullptr },
	{ SettingsManager::SEND_UNKNOWN_COMMANDS, QT_TR_NOOP("Send unknown /commands to the hub"), "IDH_SETTINGS_ADVANCED_SEND_UNKNOWN_COMMANDS", nullptr, nullptr },
	{ SettingsManager::ADD_FINISHED_INSTANTLY, QT_TR_NOOP("Add finished files to share instantly (if shared)"), "IDH_SETTINGS_ADVANCED_ADD_FINISHED_INSTANTLY", nullptr, nullptr },
	{ SettingsManager::USE_CTRL_FOR_LINE_HISTORY, QT_TR_NOOP("Use CTRL for line history"), "IDH_SETTINGS_ADVANCED_USE_CTRL_FOR_LINE_HISTORY", nullptr, nullptr },
	{ SettingsManager::AUTO_KICK_NO_FAVS, QT_TR_NOOP("Don't automatically disconnect favorite users who leave the hub"), "IDH_SETTINGS_ADVANCED_AUTO_KICK_NO_FAVS", nullptr, nullptr },
	{ SettingsManager::USE_SYSTEM_ICONS, QT_TR_NOOP("Use system icons when browsing files"), "IDH_SETTINGS_ADVANCED_USE_SYSTEM_ICONS", nullptr, nullptr },
	{ SettingsManager::CLICKABLE_CHAT_LINKS, QT_TR_NOOP("Clickable chat links"), "IDH_SETTINGS_CLICKABLE_CHAT_LINKS", nullptr, nullptr },
	{ SettingsManager::SEGMENTED_DL, QT_TR_NOOP("Enable segmented downloads"), "IDH_SETTINGS_ADVANCED_SEGMENTED_DL", nullptr, nullptr },
	{ SettingsManager::REGISTER_SYSTEM_STARTUP, QT_TR_NOOP("Start NoxDC++ when you log in"), "IDH_SETTINGS_ADVANCED_REGISTER_SYSTEM_STARTUP", nullptr, nullptr },
	{ SettingsManager::CHECK_NEW_VERSION, QT_TR_NOOP("Look for a new version of NoxDC++ once a day"), "IDH_SETTINGS_ADVANCED_CHECK_NEW_VERSION", nullptr, nullptr },
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

AdvancedPage::AdvancedPage(QWidget* parent) :
SettingsPage(parent, "IDH_ADVANCEDPAGE"),
options(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	options = new CheckList(this);
	options->setAccessibleName(tr("Advanced settings"));
	grid->addWidget(options, 0, 0);
	read(listItems, options);
}

void AdvancedPage::write() {
	SettingsPage::write(options);
}

// ---- Experts only --------------------------------------------------------------------------------------------

ExpertsPage::ExpertsPage(QWidget* parent) :
SettingsPage(parent, "IDH_EXPERTSPAGE"),
placed(0)
{
	grid->setColumnStretch(0, 1);
	grid->setColumnStretch(1, 1);

	addItem(tr("Write buffer size"), SettingsManager::BUFFER_SIZE, "IDH_SETTINGS_EXPERT_BUFFERSIZE", tr("KiB"));
	addItem(tr("Auto-search limit"), SettingsManager::AUTO_SEARCH_LIMIT, "IDH_SETTINGS_EXPERT_AUTO_SEARCH_LIMIT");
	addItem(tr("Auto-search interval"), SettingsManager::AUTO_SEARCH_INTERVAL, "IDH_SETTINGS_EXPERT_AUTO_SEARCH_INTERVAL", tr("seconds"));
	addItem(tr("Mini slot size"), SettingsManager::SET_MINISLOT_SIZE, "IDH_SETTINGS_EXPERT_MINISLOT_SIZE", tr("KiB"));
	addItem(tr("Max filelist size"), SettingsManager::MAX_FILELIST_SIZE, "IDH_SETTINGS_EXPERT_MAX_FILELIST_SIZE", tr("MiB"));
	addPrivateIdItem();
	addItem(tr("Auto refresh time"), SettingsManager::AUTO_REFRESH_TIME, "IDH_SETTINGS_EXPERT_AUTO_REFRESH_TIME", tr("minutes"));
	addItem(tr("Settings save interval"), SettingsManager::SETTINGS_SAVE_INTERVAL, "IDH_SETTINGS_EXPERT_SETTINGS_SAVE_INTERVAL", tr("minutes"));
	addItem(tr("Socket read buffer"), SettingsManager::SOCKET_IN_BUFFER, "IDH_SETTINGS_EXPERT_SOCKET_IN_BUFFER", tr("B"));
	addItem(tr("Socket write buffer"), SettingsManager::SOCKET_OUT_BUFFER, "IDH_SETTINGS_EXPERT_SOCKET_OUT_BUFFER", tr("B"));
	addItem(tr("Max PM windows"), SettingsManager::MAX_PM_WINDOWS, "IDH_SETTINGS_EXPERT_MAX_PM_WINDOWS");
	addItem(tr("Max protocol command length"), SettingsManager::MAX_COMMAND_LENGTH, "IDH_SETTINGS_EXPERT_MAX_COMMAND_LENGTH", tr("B"));
	addWhitelistItem();

	grid->setRowStretch((placed + 1) / 2, 1);

	read(items);
}

void ExpertsPage::write() {
	SettingsPage::write(items);

	auto settings = SettingsManager::getInstance();
	if(SETTING(SET_MINISLOT_SIZE) < 64) {
		settings->set(SettingsManager::SET_MINISLOT_SIZE, 64);
	}
	if(SETTING(AUTO_SEARCH_LIMIT) > 5) {
		settings->set(SettingsManager::AUTO_SEARCH_LIMIT, 5);
	} else if(SETTING(AUTO_SEARCH_LIMIT) < 1) {
		settings->set(SettingsManager::AUTO_SEARCH_LIMIT, 1);
	}

	if(SETTING(AUTO_SEARCH_INTERVAL) < 120) {
		settings->set(SettingsManager::AUTO_SEARCH_INTERVAL, 120);
	}
}

// the groups fill the two columns of the page, row after row
void ExpertsPage::place(QGroupBox* group) {
	grid->addWidget(group, placed / 2, placed % 2);
	++placed;
}

QGroupBox* ExpertsPage::addItem(const QString& text, int setting, const char* helpId, const QString& unit) {
	auto group = addGroup(text, helpId);
	auto cur = hbox(group);

	auto box = makeNumberBox(this);
	items.push_back({ box, setting, Int });
	cur->addWidget(box, 1);

	if(!unit.isEmpty()) {
		cur->addWidget(makeLabel(unit));
	}

	place(group);
	return group;
}

QGroupBox* ExpertsPage::addPrivateIdItem() {
	auto group = addGroup(tr("PID"), "IDH_SETTINGS_EXPERT_PRIVATE_ID");
	auto cur = hbox(group);

	auto box = new QLineEdit(this);
	setHelp(box, "IDH_SETTINGS_EXPERT_PRIVATE_ID");
	items.push_back({ box, SettingsManager::PRIVATE_ID, Str });
	cur->addWidget(box, 1);

	auto generate = makeButton(tr("&Generate new..."), "IDH_SETTINGS_EXPERT_PRIVATE_ID", this);
	connect(generate, &QPushButton::clicked, this, [this, box] {
		if(QMessageBox::warning(this, tr("Generate new private ID"),
			tr("A new private ID also gives you a new CID, the identity other users and hubs know you by.\n\n"
				"After NoxDC++ restarts:\n"
				"- Other users' favorite user entries and the slots they reserved or granted for you will no longer match you.\n"
				"- Hubs that registered your account by CID may not recognize you until you register again.\n"
				"- Your current private ID is lost unless you keep a copy of it.\n\n"
				"Private IDs made by earlier versions of DC++ can be worked out from your public CID, which lets someone sign in "
				"to ADC hubs as you. The new private ID is generated securely.\n\n"
				"The change is saved when you click OK in the settings and takes effect after restarting NoxDC++. "
				"Click Cancel in the settings to keep your current private ID.\n\n"
				"Generate a new private ID?"),
			QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes)
		{
			box->setText(QString::fromStdString(CID::generate().toBase32()));
			box->setCursorPosition(0);
		}
	});
	cur->addWidget(generate);

	place(group);
	return group;
}

QGroupBox* ExpertsPage::addWhitelistItem() {
	auto group = addGroup(tr("Whitelisted URIs to open"), "IDH_SETTINGS_EXPERT_WHITELIST_OPEN_URIS");
	auto cur = hbox(group);

	auto box = new QLineEdit(this);
	setHelp(box, "IDH_SETTINGS_EXPERT_WHITELIST_OPEN_URIS");
	items.push_back({ box, SettingsManager::WHITELIST_OPEN_URIS, Str });
	box->setText(QString::fromStdString(SETTING(WHITELIST_OPEN_URIS)));
	box->setCursorPosition(0);
	cur->addWidget(box, 1);

	auto modify = makeButton(tr("M&odify"), "IDH_SETTINGS_EXPERT_WHITELIST_OPEN_URIS", this);
	connect(modify, &QPushButton::clicked, this, [this, box] {
		const auto name = tr("Whitelisted URIs to open");

		ItemsEditDialog dlg(this, name, box->text().split(QLatin1Char(';'), Qt::SkipEmptyParts));
		dlg.setTitle(name);
		dlg.setDescription(name);
		dlg.setEditTitle(name);

		if(dlg.exec() == QDialog::Accepted) {
			box->setText(dlg.values().join(QLatin1Char(';')));
			box->setCursorPosition(0);
		}
	});
	cur->addWidget(modify);

	place(group);
	return group;
}

}
