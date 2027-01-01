/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "ConnectivityManualPage.h"

#include "ConnectivityBridge.h"

#include <dcpp/settings/SettingsManager.h>

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QRadioButton>
#include <QToolTip>
#include <QVBoxLayout>

using dcpp::SettingsManager;

namespace nox {

ConnectivityStack::ConnectivityStack(SettingsPage* page, QGroupBox* group, bool v6) :
page(page),
v6(v6),
settingIncomingConnections(v6 ? SettingsManager::INCOMING_CONNECTIONS6 : SettingsManager::INCOMING_CONNECTIONS),
settingExternalIP(v6 ? SettingsManager::EXTERNAL_IP6 : SettingsManager::EXTERNAL_IP),
settingNoIPOverride(v6 ? SettingsManager::NO_IP_OVERRIDE6 : SettingsManager::NO_IP_OVERRIDE),
settingBindAddress(v6 ? SettingsManager::BIND_ADDRESS6 : SettingsManager::BIND_ADDRESS),
settingMapper(v6 ? SettingsManager::MAPPER6 : SettingsManager::MAPPER),
settingIsBroad(v6 ? SettingsManager::BROAD_DETECTION6 : SettingsManager::BROAD_DETECTION)
{
	auto grid = vbox(group);
	grid->setSpacing(10);

	{
		auto modes = new GroupBox(QString(), group);
		auto cur = vbox(modes);

		active = makeRadio(SettingsPage::tr("Active mode (I have no router / I have configured my router)"), "IDH_SETTINGS_CONNECTIVITY_ACTIVE", page);
		upnp = makeRadio(SettingsPage::tr("Active mode (let NoxDC++ configure my router with NAT-PMP / UPnP)"), "IDH_SETTINGS_CONNECTIVITY_UPNP", page);
		passive = makeRadio(SettingsPage::tr("Passive mode (last resort - has serious limitations)"), "IDH_SETTINGS_CONNECTIVITY_PASSIVE", page);
		inactive = makeRadio(SettingsPage::tr("Disable connectivity"), "IDH_SETTINGS_CONNECTIVITY_DISABLE", page);
		// the radio buttons of the two groups are separate sets, as the windows of the page are
		choice = new QButtonGroup(modes);
		for(auto button : { active, upnp, passive, inactive }) {
			choice->addButton(button);
			cur->addWidget(button);
		}
		grid->addWidget(modes);
	}

	{
		auto external = new GroupBox(SettingsPage::tr("External / WAN IP address"), group);
		setHelp(external, "IDH_SETTINGS_CONNECTIVITY_EXTERNAL_IP");
		auto cur = vbox(external);

		auto externalIP = new QLineEdit(page);
		externalIP->setPlaceholderText(SettingsPage::tr("Enter your external address here"));
		items.push_back({ externalIP, settingExternalIP, SettingsPage::Str });
		preventSpaces(externalIP);
		cur->addWidget(externalIP);

		auto overrideIP = makeCheck(SettingsPage::tr("Don't allow hubs/NAT-PMP/UPnP to override"), "IDH_SETTINGS_CONNECTIVITY_OVERRIDE", page);
		items.push_back({ overrideIP, settingNoIPOverride, SettingsPage::Bool });
		cur->addWidget(overrideIP, 0, Qt::AlignLeft);
		grid->addWidget(external);
	}

	{
		auto cur = vbox();

		auto mapperGroup = new GroupBox(SettingsPage::tr("Preferred port mapper"), group);
		auto mapperLayout = vbox(mapperGroup);
		mapper = new QComboBox(page);
		setHelp(mapper, "IDH_SETTINGS_CONNECTIVITY_MAPPER");
		mapperLayout->addWidget(mapper);
		auto isBroad = makeCheck(SettingsPage::tr("Enable broad device detection"), "IDH_SETTINGS_CONNECTIVITY_BROADDET", page);
		items.push_back({ isBroad, settingIsBroad, SettingsPage::Bool });
		mapperLayout->addWidget(isBroad, 0, Qt::AlignLeft);
		cur->addWidget(mapperGroup, 0, Qt::AlignLeft);

		auto bindGroup = new GroupBox(SettingsPage::tr("Bind Address"), group);
		setHelp(bindGroup, "IDH_SETTINGS_CONNECTIVITY_BIND_ADDRESS");
		auto bindLayout = vbox(bindGroup);
		bind = new QComboBox(page);
		bind->setObjectName(v6 ? QStringLiteral("bind6") : QStringLiteral("bind4"));
		bindLayout->addWidget(bind);
		cur->addWidget(bindGroup, 0, Qt::AlignLeft);

		grid->addLayout(cur);
	}
}

void ConnectivityStack::read() {
	auto settings = SettingsManager::getInstance();
	switch(settings->get(static_cast<SettingsManager::IntSetting>(settingIncomingConnections))) {
	case SettingsManager::INCOMING_DISABLED: inactive->setChecked(true); break;
	case SettingsManager::INCOMING_ACTIVE: active->setChecked(true); break;
	case SettingsManager::INCOMING_ACTIVE_UPNP: upnp->setChecked(true); break;
	case SettingsManager::INCOMING_PASSIVE: passive->setChecked(true); break;
	default: break;
	}

	SettingsPage::read(items);

	{
		const auto setting = QString::fromStdString(settings->get(static_cast<SettingsManager::StrSetting>(settingMapper)));
		int sel = 0;
		for(const auto& name : ConnectivityBridge::mappers(v6)) {
			mapper->addItem(name);
			if(!sel && name == setting) {
				sel = mapper->count() - 1;
			}
		}
		mapper->setCurrentIndex(sel);
	}

	{
		const auto setting = QString::fromStdString(settings->get(static_cast<SettingsManager::StrSetting>(settingBindAddress)));
		int sel = 0;

		bind->addItem(SettingsPage::tr("Default"));

		for(const auto& address : ConnectivityBridge::addresses(v6)) {
			bind->addItem(address.adapter + QStringLiteral(" - ") + address.ip);
			if(!sel && address.ip == setting) {
				sel = bind->count() - 1;
			}
		}
		bind->setCurrentIndex(sel);
	}
}

void ConnectivityStack::write() {
	auto settings = SettingsManager::getInstance();
	SettingsPage::write(items);

	// the connection mode
	const int c = inactive->isChecked() ? SettingsManager::INCOMING_DISABLED :
		upnp->isChecked() ? SettingsManager::INCOMING_ACTIVE_UPNP :
		passive->isChecked() ? SettingsManager::INCOMING_PASSIVE :
		SettingsManager::INCOMING_ACTIVE;
	const auto incoming = static_cast<SettingsManager::IntSetting>(settingIncomingConnections);
	if(settings->get(incoming) != c) {
		settings->set(incoming, c);
	}

	settings->set(static_cast<SettingsManager::StrSetting>(settingMapper), mapper->currentText().toStdString());

	{
		auto setting = bind->currentText().toStdString();
		const auto found = setting.rfind(" - "); // "friendly_name - ip_address"
		if(found == std::string::npos) {
			setting.clear();
		} else {
			setting.erase(0, found + 3);
		}
		settings->set(static_cast<SettingsManager::StrSetting>(settingBindAddress), setting);
	}
}

void ConnectivityStack::clear() {
	// the radio buttons of an exclusive group can't be unchecked one by one
	choice->setExclusive(false);
	for(auto button : { active, upnp, passive, inactive }) {
		button->setChecked(false);
	}
	choice->setExclusive(true);
	mapper->clear();
	bind->clear();
}

ConnectivityManualPage::ConnectivityManualPage(QWidget* parent) :
SettingsPage(parent, "IDH_CONNECTIVITYMANUALPAGE"),
bridge(new ConnectivityBridge(this)),
autoGroup(nullptr),
autoDetect(nullptr),
portGrid(nullptr),
v4Group(nullptr),
v6Group(nullptr),
transferBox(nullptr),
tlstransferBox(nullptr)
{
	grid->setColumnStretch(0, 1);

	autoGroup = addGroup(tr("Automatic connectivity setup"), "IDH_SETTINGS_CONNECTIVITY_AUTODETECT");
	auto autoLayout = vbox(autoGroup);
	autoDetect = makeCheck(tr("Let NoxDC++ determine the best connectivity settings"), nullptr, this);
	connect(autoDetect, &QCheckBox::clicked, this, [](bool on) { ConnectivityBridge::setAutoDetect(on); });
	autoLayout->addWidget(autoDetect, 0, Qt::AlignLeft);
	grid->addWidget(autoGroup, 0, 0);

	portGrid = new QWidget(this);
	auto ports = hbox(portGrid);
	ports->setContentsMargins(0, 0, 0, 0);
	ports->setSpacing(grid->spacing());

	auto addPortBox = [this, ports](const QString& text, int setting, const char* helpId) {
		auto group = addGroup(tr("%1 port").arg(text), helpId);
		auto boxLayout = vbox(group);

		auto inputBox = makeNumberBox(this, 5);
		items.push_back({ inputBox, setting, Int });
		boxLayout->addWidget(inputBox);
		ports->addWidget(group);
		return inputBox;
	};

	transferBox = addPortBox(tr("Transfer"), SettingsManager::TCP_PORT, "IDH_SETTINGS_CONNECTIVITY_PORT_TCP");
	connect(transferBox, &QLineEdit::textEdited, this, [this] {
		validatePort(transferBox, tlstransferBox, tr("Transfer"), tr("encrypted transfer"));
	});

	tlstransferBox = addPortBox(tr("Encrypted transfer"), SettingsManager::TLS_PORT, "IDH_SETTINGS_CONNECTIVITY_PORT_TLS");
	connect(tlstransferBox, &QLineEdit::textEdited, this, [this] {
		validatePort(tlstransferBox, transferBox, tr("Encrypted transfer"), tr("transfer"));
	});

	addPortBox(tr("Search"), SettingsManager::UDP_PORT, "IDH_SETTINGS_CONNECTIVITY_PORT_UDP");
	ports->addStretch(1);
	grid->addWidget(portGrid, 1, 0);

	v4Group = new GroupBox(tr("IPv4"), this);
	grid->addWidget(v4Group, 2, 0);
	v6Group = new GroupBox(tr("IPv6"), this);
	grid->addWidget(v6Group, 3, 0);
	grid->setRowStretch(4, 1);

	v4.reset(new ConnectivityStack(this, v4Group, false));
	v6.reset(new ConnectivityStack(this, v6Group, true));

	read();

	updateAuto();

	connect(bridge, &ConnectivityBridge::settingChanged, this, [this] {
		updateAuto();

		// reload settings in case they have been changed (eg by the "Edit detected settings" feature).
		v4->clear();
		v6->clear();
		read();
	});
}

ConnectivityManualPage::~ConnectivityManualPage() {
}

void ConnectivityManualPage::write() {
	if(transferBox->text() == tlstransferBox->text()) {
		tlstransferBox->clear();
	}

	SettingsPage::write(items);

	v4->write();
	v6->write();
}

void ConnectivityManualPage::updateAuto() {
	const bool setting = SETTING(AUTO_DETECT_CONNECTION);
	autoDetect->setChecked(setting);

	portGrid->setEnabled(!setting);
	v4Group->setEnabled(!setting);
	v6Group->setEnabled(!setting);
}

void ConnectivityManualPage::read() {
	autoDetect->setChecked(SETTING(AUTO_DETECT_CONNECTION));

	SettingsPage::read(items);

	v4->read();
	v6->read();
}

void ConnectivityManualPage::validatePort(QLineEdit* source, QLineEdit* other, const QString& sourceName, const QString& otherName) {
	if(source->text() == other->text()) {
		QToolTip::showText(source->mapToGlobal(QPoint(0, source->height())),
			tr("Invalid value") + QStringLiteral("\n") +
			tr("%1 port cannot be the same as the %2 port").arg(sourceName, otherName), source);
	}
}

}
