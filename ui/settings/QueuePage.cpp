/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "QueuePage.h"

#include <dcpp/settings/SettingsManager.h>

#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

using dcpp::SettingsManager;

namespace nox {

const SettingsPage::ListItem QueuePage::optionItems[] = {
	{ SettingsManager::PRIO_LOWEST, QT_TR_NOOP("Set lowest prio for newly added files larger than Low prio size"), "IDH_SETTINGS_QUEUE_PRIO_LOWEST", nullptr, nullptr },
	{ SettingsManager::AUTODROP_ALL, QT_TR_NOOP("Autodrop slow sources for all queue items (except filelists)"), "IDH_SETTINGS_QUEUE_AUTODROP_ALL", nullptr, nullptr },
	{ SettingsManager::AUTODROP_FILELISTS, QT_TR_NOOP("Remove slow filelists"), "IDH_SETTINGS_QUEUE_AUTODROP_FILELISTS", nullptr, nullptr },
	{ SettingsManager::AUTODROP_DISCONNECT, QT_TR_NOOP("Don't remove the source when autodropping, only disconnect"), "IDH_SETTINGS_QUEUE_AUTODROP_DISCONNECT", nullptr, nullptr },
	{ SettingsManager::AUTO_SEARCH, QT_TR_NOOP("Automatically search for alternative download locations"), "IDH_SETTINGS_QUEUE_AUTO_SEARCH", nullptr, nullptr },
	{ SettingsManager::AUTO_SEARCH_AUTO_MATCH, QT_TR_NOOP("Automatically match queue for search hits"), "IDH_SETTINGS_QUEUE_AUTO_SEARCH_AUTO_MATCH", nullptr, nullptr },
	{ SettingsManager::SKIP_ZERO_BYTE, QT_TR_NOOP("Skip zero-byte files"), "IDH_SETTINGS_QUEUE_SKIP_ZERO_BYTE", nullptr, nullptr },
	{ SettingsManager::DONT_DL_ALREADY_SHARED, QT_TR_NOOP("Don't download files already in share"), "IDH_SETTINGS_QUEUE_DONT_DL_ALREADY_SHARED", nullptr, nullptr },
	{ SettingsManager::DONT_DL_ALREADY_QUEUED, QT_TR_NOOP("Don't download files already in the queue"), "IDH_SETTINGS_QUEUE_DONT_DL_ALREADY_QUEUED", nullptr, nullptr },
	{ SettingsManager::SKIP_CLONE_SOURCES, QT_TR_NOOP("Skip sources that look like the same user as an existing source"), "IDH_SETTINGS_QUEUE_SKIP_CLONE_SOURCES", nullptr, nullptr },
	{ SettingsManager::KEEP_FINISHED_FILES, QT_TR_NOOP("Keep finished files in the queue"), "IDH_SETTINGS_QUEUE_KEEP_FINISHED_FILES", nullptr, nullptr },
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

QueuePage::QueuePage(QWidget* parent) :
SettingsPage(parent, "IDH_QUEUEPAGE"),
otherOptions(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(2, 1);

	// A group of rows: the text, a number box, and the unit after it ("KiB"); two of them sit side by side,
	// as the six columns of the Windows page's grid have them.
	auto addRow = [this](QGridLayout* cur, int row, int column, const QString& text, int setting, const QString& unit, const char* helpId) {
		cur->addWidget(makeLabel(text, helpId), row, column, Qt::AlignRight | Qt::AlignVCenter);
		auto box = makeNumberBox(this, 6);
		items.push_back({ box, setting, Int });
		setHelp(box, helpId);
		cur->addWidget(box, row, column + 1);
		cur->addWidget(makeLabel(unit, helpId), row, column + 2);
	};

	{
		auto group = addGroup(tr("Auto priority settings"), "IDH_SETTINGS_QUEUE_AUTOPRIO");
		grid->addWidget(group, 0, 0);
		auto cur = gridOf(group);
		cur->setColumnStretch(2, 1);

		addRow(cur, 0, 0, tr("Highest prio max size"), SettingsManager::PRIO_HIGHEST_SIZE, tr("KiB"), "IDH_SETTINGS_QUEUE_PRIO_HIGHEST");
		addRow(cur, 0, 3, tr("High prio max size"), SettingsManager::PRIO_HIGH_SIZE, tr("KiB"), "IDH_SETTINGS_QUEUE_PRIO_HIGH");
		addRow(cur, 1, 0, tr("Normal prio max size"), SettingsManager::PRIO_NORMAL_SIZE, tr("KiB"), "IDH_SETTINGS_QUEUE_PRIO_NORMAL");
		addRow(cur, 1, 3, tr("Low prio max size"), SettingsManager::PRIO_LOW_SIZE, tr("KiB"), "IDH_SETTINGS_QUEUE_PRIO_LOW");
	}

	{
		auto group = addGroup(tr("Autodrop settings"), "IDH_SETTINGS_QUEUE_AUTODROP");
		grid->addWidget(group, 1, 0);
		auto cur = gridOf(group);
		cur->setColumnStretch(2, 1);

		addRow(cur, 0, 0, tr("Drop sources below"), SettingsManager::AUTODROP_SPEED, tr("B/s"), "IDH_SETTINGS_QUEUE_AUTODROP_SPEED");
		addRow(cur, 0, 3, tr("Check every"), SettingsManager::AUTODROP_INTERVAL, tr("s"), "IDH_SETTINGS_QUEUE_AUTODROP_INTERVAL");
		addRow(cur, 1, 0, tr("Min elapsed"), SettingsManager::AUTODROP_ELAPSED, tr("s"), "IDH_SETTINGS_QUEUE_AUTODROP_ELAPSED");
		addRow(cur, 1, 3, tr("Max inactivity"), SettingsManager::AUTODROP_INACTIVITY, tr("s"), "IDH_SETTINGS_QUEUE_AUTODROP_INACTIVITY");
		addRow(cur, 2, 0, tr("Min sources online"), SettingsManager::AUTODROP_MINSOURCES, QString(), "IDH_SETTINGS_QUEUE_AUTODROP_MINSOURCES");
		addRow(cur, 2, 3, tr("Min filesize"), SettingsManager::AUTODROP_FILESIZE, tr("KiB"), "IDH_SETTINGS_QUEUE_AUTODROP_FILESIZE");
	}

	{
		auto group = addGroup(tr("Other queue options"), nullptr);
		grid->addWidget(group, 2, 0);
		auto cur = vbox(group);
		otherOptions = new CheckList(this);
		otherOptions->setAccessibleName(tr("Other queue options"));
		cur->addWidget(otherOptions);
	}

	read(items);
	read(optionItems, otherOptions);
}

void QueuePage::write() {
	SettingsPage::write(items);
	SettingsPage::write(otherOptions);

	auto settings = SettingsManager::getInstance();
	if(SETTING(AUTODROP_INTERVAL) < 1) {
		settings->set(SettingsManager::AUTODROP_INTERVAL, 1);
	}
	if(SETTING(AUTODROP_ELAPSED) < 1) {
		settings->set(SettingsManager::AUTODROP_ELAPSED, 1);
	}
}

}
