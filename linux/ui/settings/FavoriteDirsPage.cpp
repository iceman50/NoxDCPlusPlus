/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "FavoriteDirsPage.h"

#include "Convert.h"
#include "Dialogs.h"
#include "FileDialogs.h"

#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/util/Util.h>

#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPushButton>

using dcpp::FavoriteManager;

namespace nox {

namespace {

// the path of a row is kept in its first cell, besides the name that is shown
const int pathRole = Qt::UserRole;

}

FavoriteDirsPage::FavoriteDirsPage(QWidget* parent) :
SettingsPage(parent, "IDH_FAVORITE_DIRSPAGE"),
directories(nullptr),
rename(nullptr),
remove(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	auto group = addGroup(tr("Favorite download directories"), "IDH_SETTINGS_FAVORITE_DIRS_FAVORITE_DIRECTORIES");
	grid->addWidget(group, 0, 0);
	auto cur = gridOf(group);
	cur->setColumnStretch(0, 1);
	cur->setColumnStretch(1, 1);
	cur->setColumnStretch(2, 1);
	cur->setRowStretch(0, 1);

	directories = new Table({ tr("Favorite name"), tr("Directory") }, this);
	directories->setAccessibleName(tr("Favorite download directories"));
	directories->setColumnWidth(0, 100);
	directories->installEventFilter(this);
	cur->addWidget(directories, 0, 0, 1, 3);

	auto add = makeButton(tr("&Add folder"), "IDH_SETTINGS_FAVORITE_DIRS_ADD", this);
	connect(add, &QPushButton::clicked, this, [this] { handleAddClicked(); });
	cur->addWidget(add, 1, 0);
	rename = makeButton(tr("Re&name"), "IDH_SETTINGS_FAVORITE_DIRS_RENAME", this);
	connect(rename, &QPushButton::clicked, this, [this] { handleRenameClicked(); });
	cur->addWidget(rename, 1, 1);
	remove = makeButton(tr("&Remove"), "IDH_SETTINGS_FAVORITE_DIRS_REMOVE", this);
	connect(remove, &QPushButton::clicked, this, [this] { handleRemoveClicked(); });
	cur->addWidget(remove, 1, 2);

	for(auto& j : FavoriteManager::getInstance()->getFavoriteDirs()) {
		addRow(QString::fromStdString(j.second), QString::fromStdString(j.first));
	}

	handleSelectionChanged();

	connect(directories, &QTreeWidget::itemDoubleClicked, this, [this] { handleDoubleClick(); });
	connect(directories, &QTreeWidget::itemSelectionChanged, this, [this] { handleSelectionChanged(); });
	connect(directories, &Table::pathsDropped, this, [this](const QStringList& paths) {
		for(const auto& path : paths) {
			if(QFileInfo(path).isDir()) {
				askAndAdd(path);
			}
		}
	});
}

bool FavoriteDirsPage::eventFilter(QObject* watched, QEvent* event) {
	if(watched == directories && event->type() == QEvent::KeyPress) {
		switch(static_cast<QKeyEvent*>(event)->key()) {
		case Qt::Key_Insert:
			handleAddClicked();
			return true;
		case Qt::Key_Delete:
			handleRemoveClicked();
			return true;
		default:
			break;
		}
	}
	return SettingsPage::eventFilter(watched, event);
}

void FavoriteDirsPage::handleDoubleClick() {
	if(directories->hasSelection()) {
		handleRenameClicked();
	} else {
		handleAddClicked();
	}
}

void FavoriteDirsPage::handleSelectionChanged() {
	const bool enable = directories->hasSelection();
	rename->setEnabled(enable);
	remove->setEnabled(enable);
}

void FavoriteDirsPage::handleAddClicked() {
	const auto target = filedialogs::folder(this);
	if(!target.isEmpty()) {
		askAndAdd(target);
	}
}

void FavoriteDirsPage::handleRenameClicked() {
	for(auto item : directories->selectedRows()) {
		const auto old = item->text(0);
		ParamDialog dialog(this, tr("Favorite name"), tr("Under what name you see the directory"), old);
		if(dialog.exec() == QDialog::Accepted) {
			const auto line = dialog.value();
			if(FavoriteManager::getInstance()->renameFavoriteDir(old.toStdString(), line.toStdString())) {
				item->setText(0, line);
			} else {
				QMessageBox::critical(this, tr("NoxDC++"), tr("Directory or directory name already exists"));
			}
		}
	}
}

void FavoriteDirsPage::handleRemoveClicked() {
	for(auto item : directories->selectedRows()) {
		if(FavoriteManager::getInstance()->removeFavoriteDir(item->data(0, pathRole).toString().toStdString())) {
			delete item;
		}
	}
}

void FavoriteDirsPage::addRow(const QString& name, const QString& path) {
	auto row = directories->addRow({ name, path });
	row->setData(0, pathRole, path);
}

void FavoriteDirsPage::addDirectory(const QString& path, const QString& name) {
	if(FavoriteManager::getInstance()->addFavoriteDir(path.toStdString(), name.toStdString())) {
		addRow(name, path);
	} else {
		QMessageBox::critical(this, tr("NoxDC++"), tr("Directory or directory name already exists"));
	}
}

void FavoriteDirsPage::askAndAdd(QString path) {
	path = systemFolder(path);

	// the name starts as the last folder of the path
	ParamDialog dialog(this, tr("Favorite name"), tr("Under what name you see the directory"),
		qs(dcpp::Util::getLastDir(ss(path))));
	if(dialog.exec() == QDialog::Accepted) {
		addDirectory(path, dialog.value());
	}
}

}
