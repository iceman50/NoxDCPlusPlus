/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "GeneralPage.h"

#include "DesktopIntegration.h"

#include <dcpp/settings/SettingsManager.h>

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>

using dcpp::SettingsManager;

namespace nox {

GeneralPage::GeneralPage(QWidget* parent) :
SettingsPage(parent, "IDH_GENERALPAGE"),
connections(nullptr)
{
	grid->setColumnStretch(0, 1);

	{
		auto group = addGroup(tr("Personal information"), "IDH_SETTINGS_GENERAL_PERSONAL_INFORMATION");
		grid->addWidget(group, 0, 0);

		auto cur = gridOf(group);
		cur->setSpacing(grid->spacing());
		cur->setColumnStretch(1, 1);

		cur->addWidget(makeLabel(tr("Nick"), "IDH_SETTINGS_GENERAL_NICK"), 0, 0, Qt::AlignRight | Qt::AlignVCenter);
		auto nick = new QLineEdit(this);
		items.push_back({ nick, SettingsManager::NICK, Str });
		setHelp(nick, "IDH_SETTINGS_GENERAL_NICK");
		preventSpaces(nick);
		cur->addWidget(nick, 0, 1);

		cur->addWidget(makeLabel(tr("Description"), "IDH_SETTINGS_GENERAL_DESCRIPTION"), 1, 0, Qt::AlignRight | Qt::AlignVCenter);
		auto box = new QLineEdit(this);
		items.push_back({ box, SettingsManager::DESCRIPTION, Str });
		setHelp(box, "IDH_SETTINGS_GENERAL_DESCRIPTION");
		cur->addWidget(box, 1, 1);

		cur->addWidget(makeLabel(tr("Email"), "IDH_SETTINGS_GENERAL_EMAIL"), 2, 0, Qt::AlignRight | Qt::AlignVCenter);
		box = new QLineEdit(this);
		items.push_back({ box, SettingsManager::EMAIL, Str });
		setHelp(box, "IDH_SETTINGS_GENERAL_EMAIL");
		cur->addWidget(box, 2, 1);

		cur->addWidget(makeLabel(tr("Line speed (upload)"), "IDH_SETTINGS_GENERAL_CONNECTION"), 3, 0, Qt::AlignRight | Qt::AlignVCenter);
		auto conn = hbox();
		connections = new QComboBox(this);
		connections->setSizeAdjustPolicy(QComboBox::AdjustToContents);
		setHelp(connections, "IDH_SETTINGS_GENERAL_CONNECTION");
		conn->addWidget(connections);
		conn->addWidget(makeLabel(tr("MiBits/s")));
		conn->addStretch(1);
		cur->addLayout(conn, 3, 1);
	}

	{
		auto group = addGroup(tr("Away mode"), "IDH_SETTINGS_GENERAL_AWAY_MODE");
		grid->addWidget(group, 1, 0);

		auto cur = vbox(group);
		cur->setSpacing(grid->spacing());

		{
			auto message = addGroup(tr("Away message (empty = no away message)"), "IDH_SETTINGS_GENERAL_DEFAULT_AWAY_MESSAGE");
			cur->addWidget(message);

			auto cur2 = vbox(message);

			auto text = new QPlainTextEdit(this);
			text->setTabChangesFocus(true);
			// one line high, as the text box of the Windows page is
			text->setFixedHeight(QLineEdit().sizeHint().height());
			items.push_back({ text, SettingsManager::DEFAULT_AWAY_MESSAGE, Str });
			cur2->addWidget(text);

			auto box = new QCheckBox(tr("Add timestamp to the end of away messages"), this);
			setHelp(box, "IDH_SETTINGS_GENERAL_AWAY_TIMESTAMP");
			items.push_back({ box, SettingsManager::AWAY_TIMESTAMP, Bool });
			cur2->addWidget(box, 0, Qt::AlignLeft);
		}

		auto box = new QCheckBox(tr("Enable away mode when NoxDC++ is minimized"), this);
		setHelp(box, "IDH_SETTINGS_GENERAL_AUTO_AWAY");
		box->setToolTip(desktop::minimizeNote());
		items.push_back({ box, SettingsManager::AUTO_AWAY, Bool });
		cur->addWidget(box, 0, Qt::AlignLeft);

		box = new QCheckBox(tr("Enable away mode when the desktop session is locked"), this);
		setHelp(box, "IDH_SETTINGS_GENERAL_AWAY_COMP_LOCK");
		items.push_back({ box, SettingsManager::AWAY_COMP_LOCK, Bool });
		cur->addWidget(box, 0, Qt::AlignLeft);

		{
			auto idle = hbox();
			auto before = makeLabel(tr("Enable away mode after"), "IDH_SETTINGS_GENERAL_AWAY_IDLE");
			idle->addWidget(before);
			auto minutes = makeSpinBox(0, 32767, this);
			setHelp(minutes, "IDH_SETTINGS_GENERAL_AWAY_IDLE");
			items.push_back({ minutes, SettingsManager::AWAY_IDLE, IntSpin });
			idle->addWidget(minutes);
			idle->addWidget(makeLabel(tr("minutes of inactivity (0 = disabled)"), "IDH_SETTINGS_GENERAL_AWAY_IDLE"));
			idle->addStretch(1);
			cur->addLayout(idle);
		}
	}

	grid->setRowStretch(2, 1);

	read(items);

	if(SETTING(NICK).empty()) {
		// fill the Nick field with the name of the user's account.
#ifdef _WIN32
		auto name = qEnvironmentVariable("USERNAME");
#else
		auto name = qEnvironmentVariable("USER");
		if(name.isEmpty()) {
			name = qEnvironmentVariable("LOGNAME");
		}
#endif
		if(!name.isEmpty()) {
			static_cast<QLineEdit*>(items[0].widget)->setText(name);
		}
	}

	int selected = 0, j = 0;
	for(auto i = SettingsManager::connectionSpeeds.begin(); i != SettingsManager::connectionSpeeds.end(); ++i, ++j) {
		connections->addItem(QString::fromStdString(*i));
		if(selected == 0 && SETTING(UPLOAD_SPEED) == *i) {
			selected = j;
		}
	}
	connections->setCurrentIndex(selected);
}

void GeneralPage::write() {
	SettingsPage::write(items);

	SettingsManager::getInstance()->set(SettingsManager::UPLOAD_SPEED, connections->currentText().toStdString());
}

}
