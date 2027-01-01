/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "ProxyPage.h"

#include "ConnectivityBridge.h"

#include <dcpp/settings/SettingsManager.h>

#include <QButtonGroup>
#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QVBoxLayout>

using dcpp::SettingsManager;

namespace nox {

ProxyPage::ProxyPage(QWidget* parent) :
SettingsPage(parent, "IDH_PROXYPAGE"),
bridge(new ConnectivityBridge(this)),
autoGroup(nullptr),
autoDetect(nullptr),
directOut(nullptr),
socks5(nullptr),
socksSettings(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(1, 1);

	{
		autoGroup = addGroup(tr("Automatic connectivity setup"), "IDH_SETTINGS_CONNECTIVITY_AUTODETECT");
		auto cur = vbox(autoGroup);
		autoDetect = makeCheck(tr("Let NoxDC++ determine the best connectivity settings"), nullptr, this);
		connect(autoDetect, &QCheckBox::clicked, this, [](bool on) { ConnectivityBridge::setAutoDetect(on); });
		cur->addWidget(autoDetect, 0, Qt::AlignLeft);
		grid->addWidget(autoGroup, 0, 0);
	}

	{
		auto outer = addGroup(tr("Proxy settings for outgoing connections"), nullptr);
		grid->addWidget(outer, 1, 0, Qt::AlignTop);
		auto cur = hbox(outer);

		{
			auto outChoice = vbox();
			directOut = makeRadio(tr("Direct connection"), "IDH_SETTINGS_PROXY_DIRECT_OUT", this);
			socks5 = makeRadio(tr("SOCKS5"), "IDH_SETTINGS_PROXY_SOCKS5", this);
			auto choice = new QButtonGroup(this);
			choice->addButton(directOut);
			choice->addButton(socks5);
			outChoice->addWidget(directOut);
			outChoice->addWidget(socks5);
			outChoice->addStretch(1);
			cur->addLayout(outChoice);
		}

		cur->addStretch(1);

		socksSettings = new GroupBox(tr("SOCKS5"), this);
		cur->addWidget(socksSettings, 0, Qt::AlignRight | Qt::AlignBottom);
		auto socks = gridOf(socksSettings);

		socks->addWidget(makeLabel(tr("IP"), "IDH_SETTINGS_PROXY_SOCKS_SERVER"), 0, 0);
		socks->addWidget(makeLabel(tr("Port"), "IDH_SETTINGS_PROXY_SOCKS_PORT"), 0, 1);

		auto box = new QLineEdit(this);
		items.push_back({ box, SettingsManager::SOCKS_SERVER, Str });
		setHelp(box, "IDH_SETTINGS_PROXY_SOCKS_SERVER");
		box->setMaxLength(250);
		preventSpaces(box);
		socks->addWidget(box, 1, 0);

		box = makeNumberBox(this);
		items.push_back({ box, SettingsManager::SOCKS_PORT, Int });
		setHelp(box, "IDH_SETTINGS_PROXY_SOCKS_PORT");
		box->setMaxLength(250);
		socks->addWidget(box, 1, 1);

		socks->addWidget(makeLabel(tr("Login"), "IDH_SETTINGS_PROXY_SOCKS_USER"), 2, 0);
		socks->addWidget(makeLabel(tr("Password"), "IDH_SETTINGS_PROXY_SOCKS_PASSWORD"), 2, 1);

		box = new QLineEdit(this);
		items.push_back({ box, SettingsManager::SOCKS_USER, Str });
		setHelp(box, "IDH_SETTINGS_PROXY_SOCKS_USER");
		box->setMaxLength(250);
		socks->addWidget(box, 3, 0);

		box = new QLineEdit(this);
		items.push_back({ box, SettingsManager::SOCKS_PASSWORD, Str });
		setHelp(box, "IDH_SETTINGS_PROXY_SOCKS_PASSWORD");
		box->setMaxLength(250);
		socks->addWidget(box, 3, 1);

		auto socksResolve = makeCheck(tr("Use SOCKS5 server to resolve host names"), "IDH_SETTINGS_PROXY_SOCKS_RESOLVE", this);
		items.push_back({ socksResolve, SettingsManager::SOCKS_RESOLVE, Bool });
		socks->addWidget(socksResolve, 4, 0, 1, 2);
	}

	read();

	updateAuto();

	fixControlsOut();
	connect(directOut, &QRadioButton::clicked, this, [this] { fixControlsOut(); });
	connect(socks5, &QRadioButton::clicked, this, [this] { fixControlsOut(); });

	connect(bridge, &ConnectivityBridge::settingChanged, this, [this] {
		updateAuto();

		// reload settings in case they have been changed (eg by the "Edit detected settings" feature).
		read();
		fixControlsOut();
	});
}

void ProxyPage::write() {
	SettingsPage::write(items);

	SettingsManager::getInstance()->set(SettingsManager::OUTGOING_CONNECTIONS,
		socks5->isChecked() ? SettingsManager::OUTGOING_SOCKS5 : SettingsManager::OUTGOING_DIRECT);
}

void ProxyPage::read() {
	switch(SETTING(OUTGOING_CONNECTIONS)) {
	case SettingsManager::OUTGOING_SOCKS5: socks5->setChecked(true); break;
	default: directOut->setChecked(true); break;
	}

	SettingsPage::read(items);
}

void ProxyPage::updateAuto() {
	const bool setting = SETTING(AUTO_DETECT_CONNECTION);
	autoDetect->setChecked(setting);

	// all but the group of the automatic setup
	for(auto child : findChildren<QGroupBox*>(QString(), Qt::FindDirectChildrenOnly)) {
		if(child != autoGroup) {
			child->setEnabled(!setting);
		}
	}
}

void ProxyPage::fixControlsOut() {
	socksSettings->setEnabled(socks5->isEnabled() && socks5->isChecked());
}

}
