/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "UCPage.h"

#include "CommandDialog.h"

#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/user_command/UserCommand.h>
#include <dcpp/settings/SettingsManager.h>

#include <QGridLayout>
#include <QHeaderView>
#include <QMouseEvent>
#include <QPushButton>
#include <QShortcut>

using namespace dcpp;

namespace nox {

namespace {

const int idRole = Qt::UserRole;

QString fromStd(const std::string& text) {
	return QString::fromStdString(text);
}

}

UCPage::UCPage(QWidget* parent) :
SettingsPage(parent, "IDH_UCPAGE"),
commands(nullptr)
{
	for(int i = 0; i < 5; ++i) {
		grid->setColumnStretch(i, 1);
	}
	grid->setRowStretch(0, 1);
	setHelp(this, "IDH_SETTINGS_UC_LIST");

	commands = new Table({ tr("Name"), tr("Command"), tr("Hub") }, this);
	commands->setAccessibleName(tr("User commands"));
	commands->setColumnWidth(0, 100);
	commands->setColumnWidth(2, 100);
	commands->header()->setSectionResizeMode(1, QHeaderView::Stretch);
	commands->header()->setStretchLastSection(false);
	grid->addWidget(commands, 0, 0, 1, 5);

	auto button = makeButton(tr("&Add"), "IDH_SETTINGS_UC_ADD", this);
	connect(button, &QPushButton::clicked, this, [this] { handleAddClicked(); });
	grid->addWidget(button, 1, 0);

	button = makeButton(tr("&Change"), "IDH_SETTINGS_UC_CHANGE", this);
	connect(button, &QPushButton::clicked, this, [this] { handleChangeClicked(); });
	grid->addWidget(button, 1, 1);

	button = makeButton(tr("Move &Up"), "IDH_SETTINGS_UC_MOVE_UP", this);
	connect(button, &QPushButton::clicked, this, [this] { handleMoveClicked(-1); });
	grid->addWidget(button, 1, 2);

	button = makeButton(tr("Move &Down"), "IDH_SETTINGS_UC_MOVE_DOWN", this);
	connect(button, &QPushButton::clicked, this, [this] { handleMoveClicked(1); });
	grid->addWidget(button, 1, 3);

	button = makeButton(tr("&Remove"), "IDH_SETTINGS_UC_REMOVE", this);
	connect(button, &QPushButton::clicked, this, [this] { handleRemoveClicked(); });
	grid->addWidget(button, 1, 4);

	for(const auto& uc : FavoriteManager::getInstance()->getUserCommands()) {
		if(!uc.isSet(UserCommand::FLAG_NOSAVE)) {
			addEntry(uc);
		}
	}

	connect(commands, &QTreeWidget::itemDoubleClicked, this, [this] { handleChangeClicked(); });
	// a double click on the empty part of the list adds a command
	commands->viewport()->installEventFilter(this);

	// Insert adds a command and Delete removes the selected one
	auto insertKey = new QShortcut(QKeySequence(Qt::Key_Insert), commands, nullptr, nullptr, Qt::WidgetShortcut);
	connect(insertKey, &QShortcut::activated, this, [this] { handleAddClicked(); });
	auto deleteKey = new QShortcut(QKeySequence(Qt::Key_Delete), commands, nullptr, nullptr, Qt::WidgetShortcut);
	connect(deleteKey, &QShortcut::activated, this, [this] { handleRemoveClicked(); });
}

bool UCPage::eventFilter(QObject* watched, QEvent* event) {
	if(watched == commands->viewport() && event->type() == QEvent::MouseButtonDblClick) {
		auto mouse = static_cast<QMouseEvent*>(event);
		if(!commands->itemAt(mouse->position().toPoint())) {
			handleAddClicked();
			return true;
		}
	}
	return SettingsPage::eventFilter(watched, event);
}

int UCPage::idOf(QTreeWidgetItem* row) {
	return row->data(0, idRole).toInt();
}

int UCPage::single() const {
	const auto rows = commands->selectedRows();
	return rows.size() == 1 ? commands->indexOfTopLevelItem(rows.front()) : -1;
}

void UCPage::handleAddClicked() {
	CommandDialog dlg(this);
	if(dlg.exec() == QDialog::Accepted) {
		addEntry(FavoriteManager::getInstance()->addUserCommand(dlg.getType(), dlg.getCtx(), 0, dlg.getName().toStdString(),
			dlg.getCommand().toStdString(), dlg.getTo().toStdString(), dlg.getHub().toStdString()));
	}
}

void UCPage::handleChangeClicked() {
	const int i = single();
	if(i < 0) {
		return;
	}

	auto row = commands->topLevelItem(i);
	UserCommand uc;
	FavoriteManager::getInstance()->getUserCommand(idOf(row), uc);

	CommandDialog dlg(this, uc.getType(), uc.getCtx(), fromStd(uc.getName()), fromStd(uc.getCommand()), fromStd(uc.getTo()), fromStd(uc.getHub()));
	if(dlg.exec() == QDialog::Accepted) {
		row->setText(0, dlg.getType() == UserCommand::TYPE_SEPARATOR ? tr("Separator") : dlg.getName());
		row->setText(1, dlg.getCommand());
		row->setText(2, dlg.getHub());

		uc.setName(dlg.getName().toStdString());
		uc.setCommand(dlg.getCommand().toStdString());
		uc.setTo(dlg.getTo().toStdString());
		uc.setHub(dlg.getHub().toStdString());
		uc.setType(dlg.getType());
		uc.setCtx(dlg.getCtx());
		FavoriteManager::getInstance()->updateUserCommand(uc);
	}
}

void UCPage::handleMoveClicked(int delta) {
	int i = single();
	if(i < 0 || i + delta < 0 || i + delta >= commands->topLevelItemCount()) {
		return;
	}

	const int n = idOf(commands->topLevelItem(i));
	FavoriteManager::getInstance()->moveUserCommand(n, delta);
	delete commands->takeTopLevelItem(i);
	UserCommand uc;
	FavoriteManager::getInstance()->getUserCommand(n, uc);
	i += delta;
	addEntry(uc, i);
	commands->clearSelection();
	commands->setCurrentItem(commands->topLevelItem(i));
	commands->topLevelItem(i)->setSelected(true);
	commands->scrollToItem(commands->topLevelItem(i));
}

void UCPage::handleRemoveClicked() {
	const int i = single();
	if(i < 0) {
		return;
	}

	FavoriteManager::getInstance()->removeUserCommand(idOf(commands->topLevelItem(i)));
	delete commands->takeTopLevelItem(i);
}

void UCPage::addEntry(const UserCommand& uc, int index) {
	auto row = new QTreeWidgetItem(QStringList {
		uc.getType() == UserCommand::TYPE_SEPARATOR ? tr("Separator") : fromStd(uc.getName()),
		fromStd(uc.getCommand()),
		fromStd(uc.getHub())
	});
	row->setData(0, idRole, uc.getId());
	if(index < 0) {
		commands->addTopLevelItem(row);
	} else {
		commands->insertTopLevelItem(index, row);
	}
}

}
