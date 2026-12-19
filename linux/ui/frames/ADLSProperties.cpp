/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ADLSProperties.h"

#include "Convert.h"
#include "settings/SettingsPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

#include <dcpp/modules/ADLSearch.h>

namespace nox {

ADLSProperties::ADLSProperties(QWidget* parent, dcpp::ADLSearch& search) : QDialog(parent), search(search) {
	setWindowTitle(tr("ADLSearch Properties"));
	setObjectName(QStringLiteral("adlsProperties"));
	setSizeGripEnabled(true);
	setMinimumWidth(400);
	auto* layout = new QVBoxLayout(this);

	auto* box = new GroupBox(tr("Search String"), this);
	setHelp(box, "IDH_ADLSP_SEARCH_STRING");
	auto* inner = new QVBoxLayout(box);
	searchString = new QLineEdit(qs(search.searchString), box);
	searchString->setObjectName(QStringLiteral("searchString"));
	inner->addWidget(searchString);
	regex = new QCheckBox(tr("Regular Expression"), box);
	regex->setObjectName(QStringLiteral("regex"));
	setHelp(regex, "IDH_ADLSP_SEARCH_REGULAR_EXPRESSION");
	regex->setChecked(search.isRegEx());
	inner->addWidget(regex);
	layout->addWidget(box);

	box = new GroupBox(tr("Source Type"), this);
	setHelp(box, "IDH_ADLSP_SOURCE_TYPE");
	inner = new QVBoxLayout(box);
	sourceType = new QComboBox(box);
	sourceType->setObjectName(QStringLiteral("sourceType"));
	sourceType->addItems({ tr("Filename"), tr("Directory"), tr("Full Path") });
	sourceType->setCurrentIndex(search.sourceType);
	inner->addWidget(sourceType);
	layout->addWidget(box);

	auto* sizes = new QGridLayout;
	const QRegularExpression digits(QStringLiteral("[0-9]{0,18}"));
	box = new GroupBox(tr("Min FileSize"), this);
	setHelp(box, "IDH_ADLSP_MIN_FILE_SIZE");
	inner = new QVBoxLayout(box);
	minSize = new QLineEdit(search.minFileSize > 0 ? QString::number(search.minFileSize) : QString(), box);
	minSize->setObjectName(QStringLiteral("minSize"));
	minSize->setValidator(new QRegularExpressionValidator(digits, minSize));
	inner->addWidget(minSize);
	sizes->addWidget(box, 0, 0);
	box = new GroupBox(tr("Max FileSize"), this);
	setHelp(box, "IDH_ADLSP_MAX_FILE_SIZE");
	inner = new QVBoxLayout(box);
	maxSize = new QLineEdit(search.maxFileSize > 0 ? QString::number(search.maxFileSize) : QString(), box);
	maxSize->setObjectName(QStringLiteral("maxSize"));
	maxSize->setValidator(new QRegularExpressionValidator(digits, maxSize));
	inner->addWidget(maxSize);
	sizes->addWidget(box, 0, 1);
	layout->addLayout(sizes);

	box = new GroupBox(tr("Size Type"), this);
	setHelp(box, "IDH_ADLSP_SIZE_TYPE");
	inner = new QVBoxLayout(box);
	sizeType = new QComboBox(box);
	sizeType->setObjectName(QStringLiteral("sizeType"));
	sizeType->addItems({ tr("B"), tr("KiB"), tr("MiB"), tr("GiB") });
	sizeType->setCurrentIndex(search.typeFileSize);
	inner->addWidget(sizeType);
	layout->addWidget(box);

	box = new GroupBox(tr("Destination Directory"), this);
	setHelp(box, "IDH_ADLSP_DEST_DIR");
	inner = new QVBoxLayout(box);
	destDir = new QLineEdit(qs(search.destDir), box);
	destDir->setObjectName(QStringLiteral("destDir"));
	inner->addWidget(destDir);
	layout->addWidget(box);

	active = new QCheckBox(tr("Enabled"), this);
	active->setObjectName(QStringLiteral("active"));
	setHelp(active, "IDH_ADLSP_ENABLED");
	active->setChecked(search.isActive);
	layout->addWidget(active);
	autoQueue = new QCheckBox(tr("Download Matches"), this);
	autoQueue->setObjectName(QStringLiteral("autoQueue"));
	setHelp(autoQueue, "IDH_ADLSP_AUTOQUEUE");
	autoQueue->setChecked(search.isAutoQueue);
	layout->addWidget(autoQueue);

	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	layout->addWidget(buttons);
	setHelp(this, "IDH_ADLSP");
}

void ADLSProperties::done(int code) {
	if(code == QDialog::Accepted) {
		search.searchString = ss(searchString->text());
		search.setRegEx(regex->isChecked());
		search.sourceType = static_cast<dcpp::ADLSearch::SourceType>(sourceType->currentIndex());
		search.minFileSize = minSize->text().isEmpty() ? -1 : minSize->text().toLongLong();
		search.maxFileSize = maxSize->text().isEmpty() ? -1 : maxSize->text().toLongLong();
		search.typeFileSize = static_cast<dcpp::ADLSearch::SizeType>(sizeType->currentIndex());
		search.destDir = ss(destDir->text());
		search.isActive = active->isChecked();
		search.isAutoQueue = autoQueue->isChecked();
	}
	QDialog::done(code);
}

} // namespace nox
