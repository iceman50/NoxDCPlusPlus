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
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

using dcpp::SettingsManager;

namespace nox {

ConnectivityPage::ConnectivityPage(QWidget* parent) :
SettingsPage(parent, "IDH_CONNECTIVITYPAGE"),
bridge(new ConnectivityBridge(this)),
autoDetect(nullptr),
detectNow(nullptr),
log(nullptr),
edit(nullptr)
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

	// The Windows page has a group about Windows Firewall here; there is none to check on Linux.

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

void ConnectivityPage::addLogLine(const QString& text) {
	log->appendPlainText(text);
}

}
