/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "CertificatesPage.h"

#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/settings/SettingsManager.h>

#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

const SettingsPage::ListItem CertificatesPage::listItems[] = {
	{ SettingsManager::REQUIRE_TLS, QT_TR_NOOP("Require TLS ADC client-client connections"), "IDH_SETTINGS_CERTIFICATES_REQUIRE_TLS", nullptr, nullptr },
	{ SettingsManager::NMDC_TLS, QT_TR_NOOP("Use TLS with NMDC users who support it"), "IDH_SETTINGS_CERTIFICATES_NMDC_TLS", nullptr, nullptr },
	{ SettingsManager::ALLOW_UNTRUSTED_HUBS, QT_TR_NOOP("Allow TLS connections to hubs without trusted certificate"), "IDH_SETTINGS_CERTIFICATES_ALLOW_UNTRUSTED_HUBS", nullptr, nullptr },
	{ SettingsManager::ALLOW_UNTRUSTED_CLIENTS, QT_TR_NOOP("Allow TLS connections to clients without trusted certificate"), "IDH_SETTINGS_CERTIFICATES_ALLOW_UNTRUSTED_CLIENTS", nullptr, nullptr },
	{ SettingsManager::ENABLE_CCPM, QT_TR_NOOP("Support direct encrypted private message channels"), "IDH_SETTINGS_CERTIFICATES_ENABLE_CCPM", nullptr, nullptr },
	{ SettingsManager::ALWAYS_CCPM, QT_TR_NOOP("Always attempt to establish direct encrypted private message channels"), "IDH_SETTINGS_CERTIFICATES_ALWAYS_CCPM", nullptr, nullptr },
	{ SettingsManager::ENABLE_SUDP, QT_TR_NOOP("Enable encrypted active search results in ADCS hubs"), "IDH_SETTINGS_ADVANCED_ENABLE_SUDP", nullptr, nullptr },
	{ 0, nullptr, nullptr, nullptr, nullptr }
};

CertificatesPage::CertificatesPage(QWidget* parent) :
SettingsPage(parent, "IDH_CERTIFICATESPAGE"),
options(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(1, 1);

	{
		auto group = addGroup(tr("Security certificates"), "IDH_SETTINGS_CERTIFICATES_CERTIFICATES");
		grid->addWidget(group, 0, 0);
		auto cert = vbox(group);

		auto cur = gridOf();
		cur->setColumnStretch(1, 1);
		cert->addLayout(cur);

		struct Row {
			QString label;
			int setting;
			const char* helpId;
			bool directory;
		};
		const Row rows[] = {
			{ tr("Private key file"), SettingsManager::TLS_PRIVATE_KEY_FILE, "IDH_SETTINGS_CERTIFICATES_PRIVATE_KEY_FILE", false },
			{ tr("Own certificate file"), SettingsManager::TLS_CERTIFICATE_FILE, "IDH_SETTINGS_CERTIFICATES_CERTIFICATE_FILE", false },
			{ tr("Trusted certificates path"), SettingsManager::TLS_TRUSTED_CERTIFICATES_PATH, "IDH_SETTINGS_CERTIFICATES_TRUSTED_CERTIFICATES_PATH", true },
		};

		int row = 0;
		for(const auto& r : rows) {
			cur->addWidget(makeLabel(r.label, r.helpId), row, 0, Qt::AlignRight | Qt::AlignVCenter);

			auto box = new QLineEdit(this);
			setHelp(box, r.helpId);
			items.push_back({ box, r.setting, Str });
			cur->addWidget(box, row, 1);

			auto button = makeButton(QStringLiteral("..."), r.helpId, this);
			button->setMinimumWidth(button->fontMetrics().horizontalAdvance(button->text()) + 20 + 8);
			const int setting = r.setting;
			if(r.directory) {
				connect(button, &QPushButton::clicked, this, [this, box, setting] { browseDirectory(box, setting); });
			} else {
				connect(button, &QPushButton::clicked, this, [this, box, setting] { browseFile(box, setting); });
			}
			cur->addWidget(button, row, 2);
			++row;
		}

		auto generate = new QPushButton(tr("Generate certificates"), this);
		connect(generate, &QPushButton::clicked, this, [this] { handleGenerateCertsClicked(); });
		cert->addWidget(generate, 0, Qt::AlignRight);
	}

	{
		auto group = addGroup(tr("Secure connection settings"), nullptr);
		grid->addWidget(group, 1, 0);
		options = new CheckList(this);
		options->setAccessibleName(tr("Secure connection settings"));
		vbox(group)->addWidget(options);
	}

	grid->addWidget(makeLabel(tr("Most of these options require that you restart NoxDC++.")), 2, 0);
	grid->addWidget(makeLabel(tr("Note: TLS might not protect search results and non-keyprinted hubs.")), 3, 0);

	read(items);
	read(listItems, options);
}

void CertificatesPage::write() {
	SettingsPage::write(items);
	SettingsPage::write(options);
}

void CertificatesPage::handleGenerateCertsClicked() {
	try {
		CryptoManager::getInstance()->generateCertificate();
		QMessageBox::information(this, tr("Certificate generation"), tr("New certificates are successfully generated."));
	} catch(const CryptoException& e) {
		QMessageBox::critical(this, tr("Error generating certificate"), QString::fromStdString(e.getError()));
	}
}

}
