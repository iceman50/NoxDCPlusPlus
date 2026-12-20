/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "Core.h"
#include "EmoticonPackDialog.h"

#include "Convert.h"
#include "settings/Icons.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

#include <dcpp/core/version.h>
#include <dcpp/core/classes/Exception.h>
#include <dcpp/message/EmoticonManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

using dcpp::EmoticonManager;
using dcpp::Exception;

EmoticonPackDialog::EmoticonPackDialog(QWidget* parent, const QString& initialImport, const QString& defaultExport) :
	QDialog(parent), defaultExport(defaultExport)
{
	setObjectName(QStringLiteral("emoticonPackDialog"));
	setWindowTitle(tr("Build emoticon package"));
	resize(680, 500);
	auto* layout = new QVBoxLayout(this);

	{
		auto* group = new QGroupBox(tr("Package information"), this);
		auto* fields = new QGridLayout(group);
		fields->setColumnStretch(1, 1);
		fields->addWidget(new QLabel(tr("Name"), group), 0, 0);
		packageName = new QLineEdit(group);
		packageName->setAccessibleName(tr("Package name"));
		fields->addWidget(packageName, 0, 1);
		fields->addWidget(new QLabel(tr("Version"), group), 1, 0);
		packageVersion = new QLineEdit(group);
		packageVersion->setAccessibleName(tr("Package version"));
		packageVersion->setText(qs(dcpp::versionString));
		packageVersion->setReadOnly(true);
		fields->addWidget(packageVersion, 1, 1);
		layout->addWidget(group);
	}

	{
		auto* group = new QGroupBox(tr("Emoticon rule"), this);
		auto* fields = new QGridLayout(group);
		fields->setColumnStretch(1, 1);
		fields->addWidget(new QLabel(tr("Emoticon name"), group), 0, 0);
		emoticonName = new QLineEdit(group);
		emoticonName->setAccessibleName(tr("Emoticon name"));
		fields->addWidget(emoticonName, 0, 1, 1, 2);
		fields->addWidget(new QLabel(tr("Shortcut"), group), 1, 0);
		shortcut = new QLineEdit(group);
		shortcut->setAccessibleName(tr("Emoticon shortcut"));
		fields->addWidget(shortcut, 1, 1, 1, 2);
		fields->addWidget(new QLabel(tr("Image"), group), 2, 0);
		iconPath = new QLineEdit(group);
		iconPath->setAccessibleName(tr("Emoticon image"));
		fields->addWidget(iconPath, 2, 1);
		auto* browse = new QPushButton(tr("Browse..."), group);
		fields->addWidget(browse, 2, 2);
		connect(browse, &QPushButton::clicked, this, [this] { browseIcon(); });
		layout->addWidget(group);
	}

	{
		auto* buttons = new QHBoxLayout;
		addRuleButton = new QPushButton(tr("&Add rule"), this);
		updateRuleButton = new QPushButton(tr("&Update selected"), this);
		removeRuleButton = new QPushButton(tr("&Remove selected"), this);
		auto* import = new QPushButton(tr("&Import..."), this);
		for(auto* button: { addRuleButton, updateRuleButton, removeRuleButton, import }) {
			buttons->addWidget(button);
		}
		buttons->addStretch(1);
		layout->addLayout(buttons);
		connect(addRuleButton, &QPushButton::clicked, this, [this] { addRule(); });
		connect(updateRuleButton, &QPushButton::clicked, this, [this] { updateRule(); });
		connect(removeRuleButton, &QPushButton::clicked, this, [this] { removeRule(); });
		connect(import, &QPushButton::clicked, this, [this] { importPackage(); });
	}

	rules = new QTreeWidget(this);
	rules->setColumnCount(3);
	rules->setHeaderLabels({ tr("Name"), tr("Shortcut"), tr("Image file") });
	rules->setRootIsDecorated(false);
	rules->setSelectionMode(QAbstractItemView::SingleSelection);
	rules->setAccessibleName(tr("Emoticon rules"));
	rules->header()->resizeSection(0, 130);
	rules->header()->resizeSection(1, 100);
	rules->header()->setStretchLastSection(true);
	layout->addWidget(rules, 1);
	connect(rules, &QTreeWidget::itemSelectionChanged, this, [this] { selectRule(); });

	{
		auto* buttons = new QHBoxLayout;
		buttons->addStretch(1);
		auto* exportButton = new QPushButton(tr("&Export .dcemo..."), this);
		auto* cancel = new QPushButton(tr("Cancel"), this);
		buttons->addWidget(exportButton);
		buttons->addWidget(cancel);
		layout->addLayout(buttons);
		connect(exportButton, &QPushButton::clicked, this, [this] { exportPackage(); });
		connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	}

	updateButtons();
	if(!initialImport.isEmpty()) {
		importPackage(initialImport);
	}
}

void EmoticonPackDialog::addRule() {
	if(emoticonName->text().isEmpty() || shortcut->text().isEmpty() || iconPath->text().isEmpty()) {
		QMessageBox::warning(this, tr("Emoticon package"), tr("Name, shortcut, and image are required."));
		return;
	}
	insertRule(emoticonName->text(), shortcut->text(), iconPath->text());
}

void EmoticonPackDialog::insertRule(const QString& name, const QString& shortcutText, const QString& image) {
	auto* item = new QTreeWidgetItem(rules, { name, shortcutText, image });
	rules->setCurrentItem(item);
}

void EmoticonPackDialog::updateRule() {
	auto* item = rules->currentItem();
	if(!item || emoticonName->text().isEmpty() || shortcut->text().isEmpty() || iconPath->text().isEmpty()) {
		return;
	}
	item->setText(0, emoticonName->text());
	item->setText(1, shortcut->text());
	item->setText(2, iconPath->text());
}

void EmoticonPackDialog::removeRule() {
	if(auto* item = rules->currentItem()) {
		delete item;
	}
	updateButtons();
}

void EmoticonPackDialog::selectRule() {
	if(auto* item = rules->currentItem(); item && item->isSelected()) {
		emoticonName->setText(item->text(0));
		shortcut->setText(item->text(1));
		iconPath->setText(item->text(2));
	}
	updateButtons();
}

void EmoticonPackDialog::browseIcon() {
	const auto path = QFileDialog::getOpenFileName(this, tr("Image"), iconPath->text(), tr("Emoticon images (*.bmp *.ico *.png);;All files (*)"));
	if(!path.isEmpty()) {
		iconPath->setText(path);
	}
}

void EmoticonPackDialog::importPackage() {
	const auto path = QFileDialog::getOpenFileName(this, tr("Import"), QString(),
		tr("NoxDC++ emoticon packages (*.dcemo);;XML emoticon packages (*.xml);;All files (*)"));
	if(!path.isEmpty()) {
		importPackage(path);
	}
}

void EmoticonPackDialog::importPackage(const QString& path) {
	try {
		EmoticonManager::ImportPackage imported;
		if(dcpp::Text::toLower(dcpp::Util::getFileExt(ss(path))) == ".dcemo") {
			const auto package = EmoticonManager::previewPackage(ss(path));
			imported.name = package.name;
			imported.version = package.version;
			imported.items = package.items;
		} else {
			imported = EmoticonManager::importEmoticonPackage(ss(path));
		}
		packageName->setText(qs(imported.name));
		rules->clear();
		for(const auto& item: imported.items) {
			for(const auto& rule: item.rules) {
				insertRule(qs(item.name), qs(rule), qs(item.iconPath));
			}
		}
		if(rules->topLevelItemCount()) {
			rules->setCurrentItem(rules->topLevelItem(0));
		}
		if(imported.skipped) {
			QMessageBox::information(this, tr("XML emoticon import"),
				tr("%1 unsupported, missing, or duplicate rules were skipped.").arg(imported.skipped));
		}
	} catch(const Exception& e) {
		QMessageBox::critical(this, tr("Cannot import emoticons"), qs(e.getError()));
	}
}

bool EmoticonPackDialog::exportTo(const QString& path) {
	std::vector<EmoticonManager::ExportItem> items;
	try {
		for(int row = 0; row < rules->topLevelItemCount(); ++row) {
			const auto* item = rules->topLevelItem(row);
			const auto name = ss(item->text(0));
			const auto rule = ss(item->text(1));
			const auto image = ss(item->text(2));
			auto existing = std::find_if(items.begin(), items.end(), [&name](const auto& entry) { return entry.name == name; });
			if(existing == items.end()) {
				items.push_back({ name, { rule }, image });
			} else {
				if(existing->iconPath != image) {
					throw Exception("Rules with the same emoticon name must use the same image");
				}
				existing->rules.push_back(rule);
			}
		}
		EmoticonManager::exportPackage(ss(path), ss(packageName->text()), items);
		exported = path;
		return true;
	} catch(const Exception& e) {
		QMessageBox::critical(this, tr("Cannot export emoticon package"), qs(e.getError()));
		return false;
	}
}

void EmoticonPackDialog::exportPackage() {
	auto path = QFileDialog::getSaveFileName(this, tr("Export .dcemo"), defaultExport, tr("NoxDC++ emoticon packages (*.dcemo)"));
	if(path.isEmpty()) {
		return;
	}
	if(QFileInfo(path).suffix().isEmpty()) {
		path += QStringLiteral(".dcemo");
	}
	if(exportTo(path)) {
		accept();
	}
}

void EmoticonPackDialog::updateButtons() {
	const bool selected = rules && !rules->selectedItems().isEmpty();
	if(updateRuleButton) {
		updateRuleButton->setEnabled(selected);
	}
	if(removeRuleButton) {
		removeRuleButton->setEnabled(selected);
	}
}

}
