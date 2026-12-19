/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "BandwidthLimitPage.h"

#include <dcpp/connection/ThrottleManager.h>
#include <dcpp/settings/SettingsManager.h>

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>

using dcpp::SettingsManager;
using dcpp::ThrottleManager;

namespace nox {

BandwidthLimitPage::BandwidthLimitPage(QWidget* parent) :
SettingsPage(parent, "IDH_BWLIMITPAGE"),
secondary(nullptr),
throttleTime(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(3, 1);

	// a row of a group: a spin box, and what it sets
	auto addRow = [this](QGridLayout* cur, int row, int setting, int maximum, const QString& text, const char* helpId) {
		auto spin = makeSpinBox(0, maximum, this);
		spin->setMinimumWidth(70);
		setHelp(spin, helpId);
		items.push_back({ spin, setting, IntSpin });
		cur->addWidget(spin, row, 0);
		cur->addWidget(makeLabel(text, helpId), row, 1);
	};

	{
		auto main = addGroup(tr("Transfer Rate Limiting"), nullptr);
		grid->addWidget(main, 0, 0);
		auto cur = gridOf(main);
		cur->setColumnStretch(1, 1);
		addRow(cur, 0, SettingsManager::MAX_UPLOAD_SPEED_MAIN, ThrottleManager::MAX_LIMIT,
			tr("Maximum Upload Rate (KiB/s) (0 = infinite)"), "IDH_SETTINGS_BWLIMIT_UPLOAD");
		addRow(cur, 1, SettingsManager::MAX_DOWNLOAD_SPEED_MAIN, ThrottleManager::MAX_LIMIT,
			tr("Maximum Download Rate (KiB/s) (0 = infinite)"), "IDH_SETTINGS_BWLIMIT_DOWNLOAD");
	}

	{
		auto toggle = addGroup(tr("Secondary Transfer Rate Limiting"), nullptr);
		grid->addWidget(toggle, 1, 0);
		auto cur = hbox(toggle);

		throttleTime = makeCheck(tr("Use second set of bandwidth limits from"), "IDH_SETTINGS_BWLIMIT_SECONDARY_ENABLE", this);
		items.push_back({ throttleTime, SettingsManager::TIME_DEPENDENT_THROTTLE, Bool });
		connect(throttleTime, &QCheckBox::clicked, this, [this] { fixControls(); });
		cur->addWidget(throttleTime);

		timeBound[0] = new QComboBox(this);
		cur->addWidget(timeBound[0]);
		cur->addWidget(makeLabel(tr("to"), "IDH_SETTINGS_BWLIMIT_SECONDARY_ENABLE"));
		timeBound[1] = new QComboBox(this);
		cur->addWidget(timeBound[1]);
		cur->addStretch(1);
	}

	for(int i = 0; i < 2; ++i) {
		timeBound[i]->addItem(tr("Midnight"));
		for(int j = 1; j < 12; ++j) {
			timeBound[i]->addItem(tr("%1 AM").arg(j)); ///@todo use the user locale
		}
		timeBound[i]->addItem(tr("Noon"));
		for(int j = 1; j < 12; ++j) {
			timeBound[i]->addItem(tr("%1 PM").arg(j)); ///@todo use the user locale
		}
		timeBound[i]->setCurrentIndex(i ? SETTING(BANDWIDTH_LIMIT_END) : SETTING(BANDWIDTH_LIMIT_START));
		setHelp(timeBound[i], "IDH_SETTINGS_BWLIMIT_SECONDARY_ENABLE");
	}

	{
		secondary = addGroup(tr("Secondary Transfer Rate Limiting Settings"), nullptr);
		grid->addWidget(secondary, 2, 0);
		auto cur = gridOf(secondary);
		cur->setColumnStretch(1, 1);
		addRow(cur, 0, SettingsManager::MAX_UPLOAD_SPEED_ALTERNATE, ThrottleManager::MAX_LIMIT,
			tr("Maximum Upload Rate (KiB/s) (0 = infinite)"), "IDH_SETTINGS_BWLIMIT_SECONDARY_UPLOAD");
		addRow(cur, 1, SettingsManager::MAX_DOWNLOAD_SPEED_ALTERNATE, ThrottleManager::MAX_LIMIT,
			tr("Maximum Download Rate (KiB/s) (0 = infinite)"), "IDH_SETTINGS_BWLIMIT_SECONDARY_DOWNLOAD");
		addRow(cur, 2, SettingsManager::SLOTS_ALTERNATE_LIMITING, 32767,
			tr("Upload Slots"), "IDH_SETTINGS_BWLIMIT_SECONDARY_SLOTS");
	}

	read(items);

	fixControls();
}

void BandwidthLimitPage::write() {
	SettingsPage::write(items);

	SettingsManager::getInstance()->set(SettingsManager::BANDWIDTH_LIMIT_START, timeBound[0]->currentIndex());
	SettingsManager::getInstance()->set(SettingsManager::BANDWIDTH_LIMIT_END, timeBound[1]->currentIndex());
}

void BandwidthLimitPage::fixControls() {
	secondary->setEnabled(throttleTime->isChecked());
}

}
