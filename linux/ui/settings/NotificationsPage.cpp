/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "NotificationsPage.h"

#include "DesktopNotifier.h"
#include "Icons.h"
#include "Notifications.h"

#include <dcpp/settings/SettingsManager.h>

#include <QApplication>
#include <QCheckBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

namespace {

// win32/Notifications.cpp
struct Notification {
	int sound;
	int balloon;
	const char* title;
	const char* helpId;
};

const Notification eventTable[] = {
	{ SettingsManager::SOUND_FINISHED_DL, SettingsManager::BALLOON_FINISHED_DL, QT_TR_NOOP("Download finished"), "IDH_SETTINGS_NOTIFICATIONS_FINISHED_DL" },
	{ SettingsManager::SOUND_FINISHED_FL, SettingsManager::BALLOON_FINISHED_FL, QT_TR_NOOP("File list downloaded"), "IDH_SETTINGS_NOTIFICATIONS_FINISHED_FL" },
	{ SettingsManager::SOUND_MAIN_CHAT, SettingsManager::BALLOON_MAIN_CHAT, QT_TR_NOOP("Main chat message received"), "IDH_SETTINGS_NOTIFICATIONS_MAIN_CHAT" },
	{ SettingsManager::SOUND_PM, SettingsManager::BALLOON_PM, QT_TR_NOOP("Private message received"), "IDH_SETTINGS_NOTIFICATIONS_PM" },
	{ SettingsManager::SOUND_PM_WINDOW, SettingsManager::BALLOON_PM_WINDOW, QT_TR_NOOP("Private message window opened"), "IDH_SETTINGS_NOTIFICATIONS_PM_WINDOW" },
};

const int notificationCount = sizeof(eventTable) / sizeof(Notification);

}

void showBalloon(QWidget* parent, const QString& title, const QString& text) {
	const auto otherwise = [parent = QPointer<QWidget>(parent), title, text] {
		if(!QSystemTrayIcon::isSystemTrayAvailable()) {
			QMessageBox::information(parent, title, text);
			return;
		}

		auto tray = new QSystemTrayIcon(resIcon("DCPlusPlus"), qApp);
		tray->show();
		tray->showMessage(title, text, resIcon("Balloon"), 5000);
		// the icon is only there for the balloon
		QTimer::singleShot(10000, tray, [tray] { tray->hide(); tray->deleteLater(); });
	};
	if(auto* desktop = notifications::desktop()) {
		desktop->show(title, text, resIcon("Balloon"), nullptr, otherwise);
	} else {
		otherwise();
	}
}

NotificationsPage::NotificationsPage(QWidget* parent) :
SettingsPage(parent, "IDH_NOTIFICATIONSPAGE"),
table(nullptr),
sound(nullptr),
balloon(nullptr),
soundGroup(nullptr),
soundFile(nullptr),
balloonGroup(nullptr),
balloonBg(nullptr),
options(notificationCount)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	{
		auto group = addGroup(tr("Notifications"), nullptr);
		grid->addWidget(group, 0, 0);
		auto cur = vbox(group);
		cur->setSpacing(grid->spacing());

		table = new Table({ tr("Event"), tr("Sound"), tr("Balloon") }, this);
		table->setAccessibleName(tr("Notifications"));
		table->setSelectionMode(QAbstractItemView::SingleSelection);
		table->setColumnWidth(ColumnSound, 100);
		table->setColumnWidth(ColumnBalloon, 100);
		table->header()->setSectionResizeMode(ColumnText, QHeaderView::Stretch);
		table->header()->setStretchLastSection(false);
		cur->addWidget(table, 1);

		auto row = hbox();
		row->setSpacing(grid->spacing());
		row->addStretch(1);
		sound = makeCheck(tr("Play a sound"), "IDH_SETTINGS_NOTIFICATIONS_SOUND", this);
		connect(sound, &QCheckBox::clicked, this, [this] { handleSoundClicked(); });
		row->addWidget(sound);
		balloon = makeCheck(tr("Display a balloon popup"), "IDH_SETTINGS_NOTIFICATIONS_BALLOON", this);
		connect(balloon, &QCheckBox::clicked, this, [this] { handleBalloonClicked(); });
		row->addWidget(balloon);
		cur->addLayout(row);
	}

	{
		soundGroup = addGroup(tr("Sound settings"), "IDH_SETTINGS_NOTIFICATIONS_SOUND_FILE");
		grid->addWidget(soundGroup, 1, 0);
		auto cur = hbox(soundGroup);

		auto play = makeButton(tr("Play"), "IDH_SETTINGS_NOTIFICATIONS_SOUND_FILE", this);
		play->setIcon(resIcon("Sound"));
		connect(play, &QPushButton::clicked, this, [this] { handlePlayClicked(); });
		cur->addWidget(play);

		soundFile = new QLineEdit(this);
		setHelp(soundFile, "IDH_SETTINGS_NOTIFICATIONS_SOUND_FILE");
		connect(soundFile, &QLineEdit::textEdited, this, [this] { handleSoundChanged(); });
		cur->addWidget(soundFile, 1);

		auto browse = makeButton(tr("&Browse..."), "IDH_SETTINGS_NOTIFICATIONS_SOUND_FILE", this);
		connect(browse, &QPushButton::clicked, this, [this] { handleBrowseClicked(); });
		cur->addWidget(browse);
	}

	{
		balloonGroup = addGroup(tr("Balloon settings"), nullptr);
		grid->addWidget(balloonGroup, 2, 0);

		balloonBg = makeCheck(tr("Display the balloon only when NoxDC++ is in the background"), "IDH_SETTINGS_NOTIFICATIONS_BALLOON_BG", this);
		connect(balloonBg, &QCheckBox::clicked, this, [this] { handleBalloonBgClicked(); });
		vbox(balloonGroup)->addWidget(balloonBg);
	}

	{
		auto button = makeButton(tr("Fire a balloon popup example"), "IDH_SETTINGS_NOTIFICATIONS_BALLOON_EXAMPLE", this);
		button->setIcon(resIcon("Balloon"));
		connect(button, &QPushButton::clicked, this, [this] { handleExampleClicked(); });
		grid->addWidget(button, 3, 0, Qt::AlignLeft);
	}

	for(int i = 0; i < notificationCount; ++i) {
		options[i].sound = QString::fromStdString(SettingsManager::getInstance()->get(static_cast<SettingsManager::StrSetting>(eventTable[i].sound)));
		options[i].balloon = SettingsManager::getInstance()->get(static_cast<SettingsManager::IntSetting>(eventTable[i].balloon));

		auto row = table->addRow({ tr(eventTable[i].title), QString(), QString() });
		setRowHelp(row, eventTable[i].helpId);

		updateSound(i);
		updateBalloon(i);
	}

	handleSelectionChanged();

	connect(table, &QTreeWidget::currentItemChanged, this, [this] { handleSelectionChanged(); });
	connect(table, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem*, int column) {
		switch(column) {
		case ColumnSound: handleSoundClicked(); break;
		case ColumnBalloon: handleBalloonClicked(); break;
		}
	});
}

void NotificationsPage::write() {
	auto settings = SettingsManager::getInstance();
	for(int i = 0; i < notificationCount; ++i) {
		settings->set(static_cast<SettingsManager::StrSetting>(eventTable[i].sound), options[i].sound.toStdString());
		settings->set(static_cast<SettingsManager::IntSetting>(eventTable[i].balloon), options[i].balloon);
	}
}

void NotificationsPage::handleSelectionChanged() {
	const int sel = table->currentItem() ? table->indexOfTopLevelItem(table->currentItem()) : -1;
	if(sel >= 0) {
		const auto& s = options[sel].sound;
		soundGroup->setEnabled(!s.isEmpty());
		soundFile->setText(s == QLatin1String("beep") ? QString() : s);

		const auto b = options[sel].balloon;
		balloonGroup->setEnabled(b != SettingsManager::BALLOON_DISABLED);
		balloonBg->setChecked(b == SettingsManager::BALLOON_BACKGROUND);

		sound->setChecked(!s.isEmpty());
		sound->setEnabled(true);

		balloon->setChecked(b != SettingsManager::BALLOON_DISABLED);
		balloon->setEnabled(true);
	} else {
		soundGroup->setEnabled(false);
		soundFile->clear();

		balloonGroup->setEnabled(false);
		balloonBg->setChecked(false);

		sound->setChecked(false);
		sound->setEnabled(false);

		balloon->setChecked(false);
		balloon->setEnabled(false);
	}
}

void NotificationsPage::handleSoundClicked() {
	const int sel = table->currentItem() ? table->indexOfTopLevelItem(table->currentItem()) : -1;
	if(sel >= 0) {
		auto& s = options[sel].sound;
		if(s.isEmpty()) {
			s = QStringLiteral("beep");
		} else {
			s.clear();
		}
		updateSound(sel);
		handleSelectionChanged();
	}
}

void NotificationsPage::handleBalloonClicked() {
	const int sel = table->currentItem() ? table->indexOfTopLevelItem(table->currentItem()) : -1;
	if(sel >= 0) {
		auto& b = options[sel].balloon;
		b = (b == SettingsManager::BALLOON_DISABLED) ? SettingsManager::BALLOON_ALWAYS : SettingsManager::BALLOON_DISABLED;
		updateBalloon(sel);
		handleSelectionChanged();
	}
}

void NotificationsPage::handlePlayClicked() {
	const int sel = table->currentItem() ? table->indexOfTopLevelItem(table->currentItem()) : -1;
	if(sel >= 0) {
		notifications::playSound(options[sel].sound);
	}
}

void NotificationsPage::handleSoundChanged() {
	if(!soundFile->isEnabled()) {
		return;
	}

	const int sel = table->currentItem() ? table->indexOfTopLevelItem(table->currentItem()) : -1;
	if(sel < 0) {
		return;
	}
	auto& s = options[sel].sound;
	s = soundFile->text();
	if(s.isEmpty()) {
		s = QStringLiteral("beep");
	}
	updateSound(sel);
}

void NotificationsPage::handleBrowseClicked() {
	const auto x = QFileDialog::getOpenFileName(this, QString(), soundFile->text());
	if(!x.isEmpty()) {
		soundFile->setText(x);
		handleSoundChanged();
	}
}

void NotificationsPage::handleBalloonBgClicked() {
	const int sel = table->currentItem() ? table->indexOfTopLevelItem(table->currentItem()) : -1;
	if(sel < 0) {
		return;
	}
	options[sel].balloon = balloonBg->isChecked() ? SettingsManager::BALLOON_BACKGROUND : SettingsManager::BALLOON_ALWAYS;
	updateBalloon(sel);
}

void NotificationsPage::handleExampleClicked() {
	showBalloon(this, tr("Balloon popup example"), tr("This is an example of a balloon popup notification!"));
}

void NotificationsPage::updateSound(int row) {
	const auto& s = options[row].sound;
	auto item = table->topLevelItem(row);
	item->setIcon(ColumnSound, resIcon(s.isEmpty() ? "Cancel" : "Sound"));
	item->setText(ColumnSound, s.isEmpty() ? tr("No") : (s == QLatin1String("beep")) ? tr("Beep") : tr("Custom"));
}

void NotificationsPage::updateBalloon(int row) {
	const auto b = options[row].balloon;
	auto item = table->topLevelItem(row);
	item->setIcon(ColumnBalloon, resIcon(b == SettingsManager::BALLOON_DISABLED ? "Cancel" : "Balloon"));
	item->setText(ColumnBalloon, (b == SettingsManager::BALLOON_DISABLED) ? tr("No") :
		(b == SettingsManager::BALLOON_ALWAYS) ? tr("Yes") : tr("Yes (bg)"));
}

}
