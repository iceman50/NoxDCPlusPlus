/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "ConnectivityPage.h"

#include "ConnectivityBridge.h"
#include "Icons.h"
#include "SettingsDialog.h"

#include <dcpp/settings/SettingsManager.h>

#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

using dcpp::SettingsManager;

namespace nox {

ConnectivityPage::ConnectivityPage(QWidget* parent) :
SettingsPage(parent, "IDH_CONNECTIVITYPAGE"),
bridge(new ConnectivityBridge(this)),
autoDetect(nullptr),
detectNow(nullptr),
log(nullptr),
edit(nullptr),
firewall(nullptr),
allowFirewall(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	auto group = addGroup(tr("Automatic connectivity setup"), "IDH_SETTINGS_CONNECTIVITY_AUTODETECT");
	grid->addWidget(group, 0, 0);

	auto cur = vbox(group);

	auto top = hbox();
	autoDetect = makeCheck(tr("Let NoxDC++ determine the best connectivity settings"), nullptr, this);
	items.push_back({ autoDetect, SettingsManager::AUTO_DETECT_CONNECTION, Bool });
	connect(autoDetect, &QCheckBox::clicked, this, [this](bool on) { ConnectivityBridge::setAutoDetect(on); });
	top->addWidget(autoDetect);
	top->addStretch(1);
	detectNow = makeButton(tr("Detect now"), "IDH_SETTINGS_CONNECTIVITY_DETECT_NOW", this);
	connect(detectNow, &QPushButton::clicked, this, [] { ConnectivityBridge::detectNow(); });
	top->addWidget(detectNow);
	cur->addLayout(top);

	auto logGroup = addGroup(tr("Detection log"), "IDH_SETTINGS_CONNECTIVITY_DETECTION_LOG");
	auto logLayout = vbox(logGroup);
	log = new QPlainTextEdit(this);
	log->setReadOnly(true);
	logLayout->addWidget(log);
	cur->addWidget(logGroup, 1);

	auto bottom = hbox();
	bottom->addStretch(1);
	edit = makeButton(tr("Edit detected settings"), "IDH_SETTINGS_CONNECTIVITY_EDIT", this);
	edit->setIcon(resIcon("ConnGrey"));
	connect(edit, &QPushButton::clicked, this, &ConnectivityPage::handleEdit);
	bottom->addWidget(edit);
	cur->addLayout(bottom);

#ifdef _WIN32
	{
		auto firewallGroup = addGroup(tr("Windows Firewall"), "IDH_SETTINGS_CONNECTIVITY_FIREWALL");
		grid->addWidget(firewallGroup, 1, 0);
		auto lines = vbox(firewallGroup);
		firewall = makeLabel(QString(), "IDH_SETTINGS_CONNECTIVITY_FIREWALL");
		firewall->setObjectName(QStringLiteral("firewallStatus"));
		firewall->setTextFormat(Qt::PlainText);
		firewall->setWordWrap(true);
		firewall->setAlignment(Qt::AlignLeft | Qt::AlignTop);
		// Room for what is mostly there to say, so that nothing moves once it is known.
		firewall->setMinimumHeight(firewall->fontMetrics().lineSpacing() * 4);
		lines->addWidget(firewall);
		auto row = hbox();
		row->addStretch(1);
		allowFirewall = makeButton(tr("Allow NoxDC++ in Windows Firewall"), "IDH_SETTINGS_CONNECTIVITY_FIREWALL_ALLOW", this);
		allowFirewall->setObjectName(QStringLiteral("allowFirewall"));
		allowFirewall->setIcon(style()->standardIcon(QStyle::SP_VistaShield));
		connect(allowFirewall, &QPushButton::clicked, this, [this] { ConnectivityBridge::allowInFirewall(this); });
		row->addWidget(allowFirewall);
		lines->addLayout(row);
		connect(bridge, &ConnectivityBridge::firewallChanged, this, &ConnectivityPage::updateFirewall);
		updateFirewall();
		// It may have changed since it was last looked at.
		if(!ConnectivityBridge::isRunning()) {
			ConnectivityBridge::checkFirewall();
		}
	}
#endif

	read(items);

	updateAuto();

	if(SETTING(AUTO_DETECT_CONNECTION)) {
		const auto status4 = ConnectivityBridge::status(false);
		const auto status6 = ConnectivityBridge::status(true);
		if(!status4.isEmpty()) {
			addLogLine(tr("IPv4: %1").arg(status4));
		}
		if(!status6.isEmpty()) {
			addLogLine(tr("IPv6: %1").arg(status6));
		}
	} else {
		addLogLine(tr("Automatic connectivity setup is currently disabled"));
	}

	connect(bridge, &ConnectivityBridge::message, this, &ConnectivityPage::addLogLine);
	connect(bridge, &ConnectivityBridge::started, this, [this] {
		detectNow->setEnabled(false);
		log->clear();
		edit->setEnabled(false);
		autoDetect->setEnabled(false);
	});
	connect(bridge, &ConnectivityBridge::finished, this, [this] {
		detectNow->setEnabled(true);
		edit->setEnabled(true);
		autoDetect->setEnabled(true);
	});
	connect(bridge, &ConnectivityBridge::settingChanged, this, &ConnectivityPage::updateAuto);
}

void ConnectivityPage::handleEdit() {
	if(QMessageBox::question(this, tr("NoxDC++"),
		tr("Automatic connectivity setup will be disabled.\n\n"
			"Manually configured settings will be overwritten by automatically detected ones.\n\n"
			"Proceed?")) == QMessageBox::Yes)
	{
		ConnectivityBridge::editDetected();
		if(auto dialog = qobject_cast<SettingsDialog*>(window())) {
			dialog->activatePage(QStringLiteral("ConnectivityManualPage"));
		}
	}
}

void ConnectivityPage::updateAuto() {
	bool enable = SETTING(AUTO_DETECT_CONNECTION);
	autoDetect->setChecked(enable);

	enable = enable && !ConnectivityBridge::isRunning();
	detectNow->setEnabled(enable);
	edit->setEnabled(enable && ConnectivityBridge::hasDetected());
}

void ConnectivityPage::updateFirewall() {
	if(firewall) {
		const auto state = ConnectivityBridge::firewall();
		firewall->setText(state.text);
		allowFirewall->setEnabled(state.canAllow);
	}
}

void ConnectivityPage::addLogLine(const QString& text) {
	log->appendPlainText(text);
}

}
