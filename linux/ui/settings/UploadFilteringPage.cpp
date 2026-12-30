/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "UploadFilteringPage.h"

#include "Dialogs.h"

#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/util/Util.h>

#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

using namespace dcpp;

namespace nox {

UploadFilteringPage::UploadFilteringPage(QWidget* parent) :
SettingsPage(parent, "IDH_UPLOADFILTERINGPAGE"),
shareHiddenCheckBox(nullptr),
minSizeControl(nullptr),
maxSizeControl(nullptr),
regexTextBox(nullptr),
extensionsTextBox(nullptr),
pathsTextBox(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(5, 1);

	{
		auto optionsGroup = addGroup(tr("Options"), nullptr);
		grid->addWidget(optionsGroup, 0, 0);
		shareHiddenCheckBox = makeCheck(tr("Share hidden files"), "IDH_SETTINGS_UPLOAD_SHAREHIDDEN", this);
		items.push_back({ shareHiddenCheckBox, SettingsManager::SHARE_HIDDEN, Bool });
		vbox(optionsGroup)->addWidget(shareHiddenCheckBox, 0, Qt::AlignLeft);
	}

	{
		auto fileSizeGroup = addGroup(tr("Only share files whose file size is above/below"), nullptr);
		grid->addWidget(fileSizeGroup, 1, 0);

		auto fileSizeGrid = hbox(fileSizeGroup);

		auto addSize = [this, fileSizeGrid](const QString& text, int setting, const char* helpId) {
			auto group = addGroup(text, helpId);
			auto cur = hbox(group);
			auto box = makeNumberBox(this);
			items.push_back({ box, setting, Int64 });
			cur->addWidget(box, 1);
			cur->addWidget(makeLabel(tr("B")));
			fileSizeGrid->addWidget(group, 1);
			return box;
		};
		minSizeControl = addSize(tr("Above (minimum size)"), SettingsManager::SHARING_SKIPLIST_MINSIZE, "IDH_SETTINGS_UPLOAD_SKIPLIST_MINSIZE");
		maxSizeControl = addSize(tr("Below (maximum size)"), SettingsManager::SHARING_SKIPLIST_MAXSIZE, "IDH_SETTINGS_UPLOAD_SKIPLIST_MAXSIZE");
	}

	regexTextBox = addFilter(2, tr("File name filtering with regular expressions"),
		tr("Use semicolons to separate multiple regular expressions."), SettingsManager::SHARING_SKIPLIST_REGEX,
		"IDH_SETTINGS_UPLOAD_SKIPLIST_REGEX", tr("Regular expressions"));
	extensionsTextBox = addFilter(3, tr("File extension filtering"),
		tr("Use semicolons to separate multiple extensions."), SettingsManager::SHARING_SKIPLIST_EXTENSIONS,
		"IDH_SETTINGS_UPLOAD_SKIPLIST_EXTENSIONS", tr("File extensions"));
	pathsTextBox = addFilter(4, tr("Path filtering"),
		tr("Use semicolons to separate multiple paths."), SettingsManager::SHARING_SKIPLIST_PATHS,
		"IDH_SETTINGS_UPLOAD_SKIPLIST_PATHS", tr("Paths"));

	grid->addWidget(makeLabel(tr("Changes to your shared files will be applied when you close the Settings dialog.")), 6, 0);

	read(items);
}

// a group of a text box with a button that edits it as a list, and a hint
QLineEdit* UploadFilteringPage::addFilter(int row, const QString& title, const QString& hint, int setting,
	const char* helpId, const QString& dialogName)
{
	auto group = addGroup(title, nullptr);
	grid->addWidget(group, row, 0);

	auto cur = gridOf(group);
	cur->setColumnStretch(0, 1);

	auto box = new QLineEdit(this);
	items.push_back({ box, setting, Str });
	setHelp(box, helpId);
	cur->addWidget(box, 0, 0);

	auto button = makeButton(tr("M&odify"), nullptr, this);
	connect(button, &QPushButton::clicked, this, [this, dialogName, box] { modify(dialogName, box); });
	cur->addWidget(button, 0, 1);

	cur->addWidget(makeLabel(hint), 1, 0, 1, 2);
	return box;
}

void UploadFilteringPage::write() {
	if(isModified()) {
		SettingsPage::write(items);

		// The refresh reads the new filters before it scans (also when it has to wait for a
		// refresh already running).
		ShareManager::getInstance()->setDirty();

		ShareManager::getInstance()->refresh(true);
	}
}

void UploadFilteringPage::modify(const QString& name, QLineEdit* box) {
	QStringList lines;
	for(const auto& part : box->text().split(QLatin1Char(';'))) {
		if(!part.isEmpty()) {
			lines << part;
		}
	}

	// the lines are not unique without regard to case, as paths are not
	ItemsEditDialog dialog(this, name, lines, false);
	dialog.setTitle(name);
	dialog.setDescription(name);
	dialog.setEditTitle(name);

	if(dialog.exec() == QDialog::Accepted) {
		box->setText(dialog.values().join(QLatin1Char(';')));
		box->setCursorPosition(0);
	}
}

bool UploadFilteringPage::isModified() const {
	return
		(shareHiddenCheckBox->isChecked() != SETTING(SHARE_HIDDEN)) ||
		(Util::toInt64(minSizeControl->text().toStdString()) != SETTING(SHARING_SKIPLIST_MINSIZE)) ||
		(Util::toInt64(maxSizeControl->text().toStdString()) != SETTING(SHARING_SKIPLIST_MAXSIZE)) ||
		(regexTextBox->text().toStdString() != SETTING(SHARING_SKIPLIST_REGEX)) ||
		(extensionsTextBox->text().toStdString() != SETTING(SHARING_SKIPLIST_EXTENSIONS)) ||
		(pathsTextBox->text().toStdString() != SETTING(SHARING_SKIPLIST_PATHS));
}

}
