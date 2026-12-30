/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "SearchTypesPage.h"

#include <dcpp/core/version.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

namespace {

QString fromStd(const std::string& text) {
	return QString::fromStdString(text);
}

// the extensions of a type as the list of the page shows them
QString joined(const QStringList& extensions) {
	return extensions.join(QLatin1Char(';'));
}

QStringList toQ(const StringList& list) {
	QStringList result;
	for(const auto& s : list) {
		result << fromStd(s);
	}
	return result;
}

StringList fromQ(const QStringList& list) {
	StringList result;
	for(const auto& s : list) {
		result.push_back(s.toStdString());
	}
	return result;
}

}

// ---- the extensions of a search type -------------------------------------------------------------------------

SearchTypeDialog::SearchTypeDialog(QWidget* parent, const QString& name_, const QStringList& extensions) :
StringListDialog(parent, extensions),
name(name_)
{
}

QString SearchTypeDialog::title() const {
	return tr("Extensions for the %1 search type").arg(name);
}

QString SearchTypeDialog::editTitle() const {
	return tr("Extension edition");
}

QString SearchTypeDialog::editDescription() const {
	return tr("Extension");
}

void SearchTypeDialog::add(const QString& text) {
	for(const auto& part : text.split(QLatin1Char(';'))) {
		if(!part.isEmpty()) {
			if(Util::checkExtension(part.toStdString())) {
				insert(part);
			} else {
				showError(part);
			}
		}
	}
}

void SearchTypeDialog::edit(int row, const QString& text) {
	ParamDialog dialog(this, editTitle(), editDescription(), text);
	if(dialog.exec() == QDialog::Accepted) {
		bool modified = false;
		for(const auto& part : dialog.value().split(QLatin1Char(';'))) {
			if(!part.isEmpty()) {
				if(Util::checkExtension(part.toStdString())) {
					if(!modified) {
						modify(row, part);
						modified = true;
					} else {
						insert(part, ++row);
					}
				} else {
					showError(part);
				}
			}
		}
	}
}

void SearchTypeDialog::showError(const QString& badExtension) {
	QMessageBox::critical(this, QStringLiteral(APPNAME), tr("Invalid extension: %1").arg(badExtension));
}

// ---- the page ------------------------------------------------------------------------------------------------

SearchTypesPage::SearchTypesPage(QWidget* parent) :
SettingsPage(parent, "IDH_SEARCHTYPESPAGE"),
types(nullptr),
rename(nullptr),
remove(nullptr),
modify(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	auto group = addGroup(tr("Search types"), "IDH_SETTINGS_SEARCHTYPES_LIST");
	grid->addWidget(group, 0, 0);

	auto cur = vbox(group);
	cur->setSpacing(6);

	types = new Table({ tr("Search type"), tr("Predefined"), tr("Extensions") }, this);
	types->setAccessibleName(tr("Search types"));
	types->setSelectionMode(QAbstractItemView::SingleSelection);
	types->setColumnWidth(0, 110);
	types->setColumnWidth(1, 70);
	types->header()->setSectionResizeMode(2, QHeaderView::Stretch);
	types->header()->setStretchLastSection(false);
	types->setSortingEnabled(true);
	types->sortByColumn(0, Qt::AscendingOrder);
	cur->addWidget(types, 1);

	{
		auto row = new QGridLayout();
		row->setSpacing(3);
		for(int i = 0; i < 5; ++i) {
			row->setColumnStretch(i, 1);
		}
		cur->addLayout(row);

		auto button = makeButton(tr("&Add"), "IDH_SETTINGS_SEARCHTYPES_ADD", this);
		connect(button, &QPushButton::clicked, this, [this] { handleAddClicked(); });
		row->addWidget(button, 0, 0);

		modify = makeButton(tr("M&odify"), "IDH_SETTINGS_SEARCHTYPES_MODIFY", this);
		connect(modify, &QPushButton::clicked, this, [this] { handleModClicked(); });
		row->addWidget(modify, 0, 1);

		rename = makeButton(tr("Re&name"), "IDH_SETTINGS_SEARCHTYPES_RENAME", this);
		connect(rename, &QPushButton::clicked, this, [this] { handleRenameClicked(); });
		row->addWidget(rename, 0, 2);

		remove = makeButton(tr("&Remove"), "IDH_SETTINGS_SEARCHTYPES_REMOVE", this);
		connect(remove, &QPushButton::clicked, this, [this] { handleRemoveClicked(); });
		row->addWidget(remove, 0, 3);

		button = makeButton(tr("&Defaults"), "IDH_SETTINGS_SEARCHTYPES_DEFAULTS", this);
		connect(button, &QPushButton::clicked, this, [this] { handleDefaultsClicked(); });
		row->addWidget(button, 0, 4);
	}

	cur->addWidget(makeLabel(tr("Note; Custom search types will only be applied to ADC hubs!")));

	fillList();

	handleSelectionChanged();

	connect(types, &QTreeWidget::itemDoubleClicked, this, [this] { handleModClicked(); });
	connect(types, &QTreeWidget::currentItemChanged, this, [this] { handleSelectionChanged(); });
	// a double click on the empty part of the list adds a type
	types->viewport()->installEventFilter(this);

	// Insert adds a type and Delete removes the selected one
	auto insertKey = new QShortcut(QKeySequence(Qt::Key_Insert), types, nullptr, nullptr, Qt::WidgetShortcut);
	connect(insertKey, &QShortcut::activated, this, [this] { handleAddClicked(); });
	auto deleteKey = new QShortcut(QKeySequence(Qt::Key_Delete), types, nullptr, nullptr, Qt::WidgetShortcut);
	connect(deleteKey, &QShortcut::activated, this, [this] { handleRemoveClicked(); });
}

bool SearchTypesPage::eventFilter(QObject* watched, QEvent* event) {
	if(watched == types->viewport() && event->type() == QEvent::MouseButtonDblClick) {
		auto mouse = static_cast<QMouseEvent*>(event);
		if(!types->itemAt(mouse->position().toPoint())) {
			handleAddClicked();
			return true;
		}
	}
	return SettingsPage::eventFilter(watched, event);
}

QTreeWidgetItem* SearchTypesPage::current() const {
	const auto rows = types->selectedRows();
	return rows.size() == 1 ? rows.front() : nullptr;
}

void SearchTypesPage::handleSelectionChanged() {
	auto item = current();
	const bool sel = item != nullptr;
	const bool changeable = sel && item->text(1).isEmpty();
	rename->setEnabled(changeable);
	remove->setEnabled(changeable);
	modify->setEnabled(sel);
}

void SearchTypesPage::handleAddClicked() {
	ParamDialog dlg(this, tr("New search type"), tr("Name of the new search type"), QString());
	if(dlg.exec() == QDialog::Accepted) {
		const auto name = dlg.value();
		try {
			SettingsManager::getInstance()->validateSearchTypeName(name.toStdString());
		} catch(const SearchTypeException& e) {
			showError(e.getError());
			return;
		}

		SearchTypeDialog extensions(this, name, QStringList());
		if(extensions.exec() == QDialog::Accepted) {
			const auto values = extensions.values();
			if(!values.isEmpty()) {
				try {
					SettingsManager::getInstance()->addSearchType(name.toStdString(), fromQ(values), true);
					addRow(name, false, values);
				} catch(const SearchTypeException& e) {
					showError(e.getError());
				}
			}
		}
	}
}

void SearchTypesPage::handleModClicked() {
	auto item = current();
	if(!item) {
		return;
	}

	const auto caption = item->text(0);
	std::string name = caption.toStdString();
	if(!item->text(1).isEmpty()) {
		findRealName(name);
	}

	QStringList extList;
	try {
		extList = toQ(SettingsManager::getInstance()->getExtensions(name));
	} catch(const SearchTypeException& e) {
		showError(e.getError());
		return;
	}

	SearchTypeDialog dlg(this, caption, extList);
	if(dlg.exec() == QDialog::Accepted) {
		const auto values = dlg.values();
		try {
			SettingsManager::getInstance()->modSearchType(name, fromQ(values));
			item->setText(2, joined(values));
		} catch(const SearchTypeException& e) {
			showError(e.getError());
		}
	}
}

void SearchTypesPage::handleDefaultsClicked() {
	if(QMessageBox::warning(this, QStringLiteral(APPNAME), tr("This will delete all defined search types and restore the default ones. Do you want to continue?"),
		QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes)
	{
		SettingsManager::getInstance()->setSearchTypeDefaults();
		types->clear();
		fillList();
	}
}

void SearchTypesPage::handleRenameClicked() {
	auto item = current();
	if(!item) {
		return;
	}

	ParamDialog dlg(this, tr("Rename a search type"), tr("New name"), item->text(0));
	if(dlg.exec() == QDialog::Accepted) {
		const auto newName = dlg.value();
		try {
			SettingsManager::getInstance()->renameSearchType(item->text(0).toStdString(), newName.toStdString());
			item->setText(0, newName);
		} catch(const SearchTypeException& e) {
			showError(e.getError());
		}
	}
}

void SearchTypesPage::handleRemoveClicked() {
	auto item = current();
	if(!item) {
		return;
	}

	if(QMessageBox::question(this, QStringLiteral(APPNAME), tr("Do you really want to delete this search type?")) == QMessageBox::Yes) {
		try {
			SettingsManager::getInstance()->delSearchType(item->text(0).toStdString());
			delete item;
		} catch(const SearchTypeException& e) {
			showError(e.getError());
		}
	}
}

QTreeWidgetItem* SearchTypesPage::addRow(const QString& name, bool predefined, const QStringList& extensions) {
	return types->addRow({ name, predefined ? tr("Predefined") : QString(), joined(extensions) });
}

// the predefined types are stored under the number of their kind
void SearchTypesPage::findRealName(std::string& name) const {
	for(int i = 1; i <= 6; ++i) {
		if(SearchManager::getTypeStr(i) == name) {
			name = std::string(1, static_cast<char>('0' + i));
			break;
		}
	}
}

void SearchTypesPage::fillList() {
	// adding the rows with sorting on is slow and moves them: sort when all are in
	types->setSortingEnabled(false);
	for(const auto& i : SettingsManager::getInstance()->getSearchTypes()) {
		std::string name = i.first;
		bool predefined = false;
		if(name.size() == 1 && name[0] >= '1' && name[0] <= '6') {
			name = SearchManager::getTypeStr(name[0] - '0');
			predefined = true;
		}
		addRow(fromStd(name), predefined, toQ(i.second));
	}
	types->setSortingEnabled(true);
	types->sortByColumn(0, Qt::AscendingOrder);
	types->resizeColumnToContents(0);
	types->resizeColumnToContents(1);
}

void SearchTypesPage::showError(const std::string& message) {
	QMessageBox::critical(this, QStringLiteral(APPNAME), fromStd(message));
}

}
