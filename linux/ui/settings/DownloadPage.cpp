/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "DownloadPage.h"

#include "Dialogs.h"

#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/settings/SettingsManager.h>

#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>

using dcpp::FavoriteManager;
using dcpp::SettingsManager;

namespace nox {

namespace {

// the list of public hub lists (win32/frames/hublist/HubListsDlg)
class HubListsDialog : public ItemsEditDialog {
public:
	explicit HubListsDialog(QWidget* parent) : ItemsEditDialog(parent, QString(), hubLists()) {
		setTitle(tr("Configured Public Hub Lists"));
		setEditTitle(tr("Hublist"));
		setDescription(tr("Address"));
	}

	/** Saves the lists when the dialog is accepted. */
	int exec() override {
		const auto ret = ItemsEditDialog::exec();
		if(ret == QDialog::Accepted) {
			SettingsManager::getInstance()->set(SettingsManager::HUBLIST_SERVERS, values().join(QLatin1Char(';')).toStdString());
		}
		return ret;
	}

protected:
	const char* helpId(HelpField field) const override {
		switch(field) {
		case HelpDialog: return "IDH_PUBLIC_HUB_LISTS";
		case HelpEditBox: return "IDH_PUBLIC_HUB_LISTS_EDIT_BOX";
		case HelpList: return "IDH_PUBLIC_HUB_LISTS_LIST";
		case HelpAdd: return "IDH_PUBLIC_HUB_LISTS_ADD";
		case HelpMoveUp: return "IDH_PUBLIC_HUB_LISTS_MOVE_UP";
		case HelpMoveDown: return "IDH_PUBLIC_HUB_LISTS_MOVE_DOWN";
		case HelpEdit: return "IDH_PUBLIC_HUB_LISTS_EDIT";
		case HelpRemove: return "IDH_PUBLIC_HUB_LISTS_REMOVE";
		}
		return nullptr;
	}

private:
	static QStringList hubLists() {
		QStringList lists;
		for(const auto& list : FavoriteManager::getInstance()->getHubLists()) {
			lists << QString::fromStdString(list);
		}
		return lists;
	}
};

}

DownloadPage::DownloadPage(QWidget* parent) :
SettingsPage(parent, "IDH_DOWNLOADPAGE"),
magnetAction(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(4, 1);

	{
		auto group = addGroup(tr("Directories"), "IDH_SETTINGS_DOWNLOAD_DOWNLOADDIR");
		grid->addWidget(group, 0, 0);

		auto cur = gridOf(group);
		cur->setColumnStretch(0, 1);

		auto addDirectory = [this, cur](int row, const QString& label, int setting, const char* helpId) {
			cur->addWidget(makeLabel(label, helpId), row, 0, 1, 2);

			auto box = new QLineEdit(this);
			items.push_back({ box, setting, Str });
			setHelp(box, helpId);
			cur->addWidget(box, row + 1, 0);

			auto browse = makeButton(tr("Browse..."), helpId, this);
			connect(browse, &QPushButton::clicked, this, [this, box, setting] { browseDirectory(box, setting); });
			cur->addWidget(browse, row + 1, 1);
		};
		addDirectory(0, tr("Default download directory"), SettingsManager::DOWNLOAD_DIRECTORY, "IDH_SETTINGS_DOWNLOAD_DOWNLOADDIR");
		addDirectory(2, tr("Unfinished downloads directory"), SettingsManager::TEMP_DOWNLOAD_DIRECTORY, "IDH_SETTINGS_DOWNLOAD_TEMP_DOWNLOAD_DIRECTORY");
	}

	{
		auto group = addGroup(tr("Limits"), "IDH_SETTINGS_DOWNLOAD_LIMITS");
		grid->addWidget(group, 1, 0);

		auto cur = vbox(group);
		auto cur2 = gridOf();
		cur2->setColumnStretch(1, 1);

		auto spin = makeSpinBox(0, 100, this);
		items.push_back({ spin, SettingsManager::DOWNLOAD_SLOTS, IntSpin });
		setHelp(spin, "IDH_SETTINGS_DOWNLOAD_DOWNLOADS");
		cur2->addWidget(spin, 0, 0);
		cur2->addWidget(makeLabel(tr("Maximum simultaneous downloads (0 = infinite)"), "IDH_SETTINGS_DOWNLOAD_DOWNLOADS"), 0, 1);

		spin = makeSpinBox(0, 10000, this);
		items.push_back({ spin, SettingsManager::MAX_DOWNLOAD_SPEED, IntSpin });
		setHelp(spin, "IDH_SETTINGS_DOWNLOAD_MAXSPEED");
		cur2->addWidget(spin, 1, 0);
		cur2->addWidget(makeLabel(tr("No new downloads if speed exceeds (KiB/s, 0 = disable)"), "IDH_SETTINGS_DOWNLOAD_MAXSPEED"), 1, 1);
		cur->addLayout(cur2);

		cur->addWidget(makeLabel(tr("Note; because of changing download speeds, this is not 100% accurate..."), "IDH_SETTINGS_DOWNLOAD_LIMITS"));
	}

	{
		auto group = addGroup(tr("Public Hubs list"), nullptr);
		grid->addWidget(group, 2, 0);
		auto cur = vbox(group);

		cur->addWidget(makeLabel(tr("Public Hubs list URL")));

		auto cur2 = hbox();
		auto configure = makeButton(tr("Configure Public Hub Lists"), nullptr, this);
		connect(configure, &QPushButton::clicked, this, [this] { handleConfigHubLists(); });
		cur2->addWidget(configure);
		cur2->addStretch(1);
		auto resetList = makeButton(tr("Reset Public Hub Lists"), "IDH_SETTINGS_DOWNLOAD_RESETLISTS", this);
		connect(resetList, &QPushButton::clicked, this, [this] { handleResetHubLists(); });
		cur2->addWidget(resetList);
		cur->addLayout(cur2);

		cur->addWidget(makeLabel(tr("HTTP proxy (hub lists and GeoLite2)"), "IDH_SETTINGS_DOWNLOAD_PROXY"));
		auto box = new QLineEdit(this);
		items.push_back({ box, SettingsManager::HTTP_PROXY, Str });
		setHelp(box, "IDH_SETTINGS_DOWNLOAD_PROXY");
		cur->addWidget(box);
	}

	{
		auto group = addGroup(tr("Magnet links"), nullptr);
		grid->addWidget(group, 3, 0);
		auto cur = vbox(group);
		magnetAction = new QComboBox(this);
		magnetAction->addItem(tr("Ask each time"));
		magnetAction->addItem(tr("Always search"));
		magnetAction->addItem(tr("Always download complete links"));
		const auto action = SETTING(MAGNET_ACTION);
		magnetAction->setCurrentIndex(SETTING(MAGNET_ASK) ? 0 :
			action == SettingsManager::MAGNET_AUTO_SEARCH ? 1 : action == SettingsManager::MAGNET_AUTO_DOWNLOAD ? 2 : 0);
		cur->addWidget(magnetAction);
		cur->addWidget(makeLabel(tr("Incomplete links still ask. Downloads use the default directory.")));
	}

	read(items);
}

void DownloadPage::write() {
	SettingsPage::write(items);
	const auto action = magnetAction->currentIndex();
	SettingsManager::getInstance()->set(SettingsManager::MAGNET_ASK, action <= 0);
	if(action > 0) {
		SettingsManager::getInstance()->set(SettingsManager::MAGNET_ACTION,
			action == 2 ? SettingsManager::MAGNET_AUTO_DOWNLOAD : SettingsManager::MAGNET_AUTO_SEARCH);
	}

	// the folders end with a separator
	const std::string& s = SETTING(DOWNLOAD_DIRECTORY);
	if(s.length() > 0 && s[s.length() - 1] != '/') {
		SettingsManager::getInstance()->set(SettingsManager::DOWNLOAD_DIRECTORY, s + '/');
	}
	const std::string& t = SETTING(TEMP_DOWNLOAD_DIRECTORY);
	if(t.length() > 0 && t[t.length() - 1] != '/') {
		SettingsManager::getInstance()->set(SettingsManager::TEMP_DOWNLOAD_DIRECTORY, t + '/');
	}
}

void DownloadPage::handleConfigHubLists() {
	HubListsDialog(this).exec();
}

void DownloadPage::handleResetHubLists() {
	if(QMessageBox::question(this, tr("Public Hubs list"),
		tr("This will remove all existing hublist entries and reset to the default preconfigured ones. Do you really want to proceed?")) == QMessageBox::Yes)
	{
		SettingsManager::getInstance()->unset(SettingsManager::HUBLIST_SERVERS);
	}
}

}
