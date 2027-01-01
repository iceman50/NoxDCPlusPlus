/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "CommandDialog.h"

#include "FormArea.h"
#include "HelpViewer.h"
#include "Icons.h"
#include "SettingsPage.h"

#include <dcpp/core/version.h>
#include <dcpp/hub/user_command/UserCommand.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/text/Text.h>

#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

namespace {

QString fromStd(const std::string& text) {
	return QString::fromStdString(text);
}

}

CommandDialog::CommandDialog(QWidget* parent, int type_, int ctx_, const QString& name_, const QString& command_, const QString& to_, const QString& hub_) :
QDialog(parent),
separator(nullptr),
raw(nullptr),
chat(nullptr),
pm(nullptr),
hubMenu(nullptr),
userMenu(nullptr),
searchMenu(nullptr),
fileListMenu(nullptr),
nameBox(nullptr),
commandBox(nullptr),
hubBox(nullptr),
nick(nullptr),
once(nullptr),
openHelp(nullptr),
type(type_),
ctx(ctx_),
name(name_),
command(command_),
to(to_),
hub(hub_),
helpShown(false)
{
	setHelp(this, "IDH_USER_COMMAND");
	setWindowTitle(tr("Create / Modify User Command"));

	auto outer = new QVBoxLayout(this);
	outer->setSpacing(3);

	// (the fields scroll when the screen is too low for them)
	auto form = new QWidget(this);
	auto column = new QVBoxLayout(form);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(3);

	auto makeGroup = [this, column](const QString& title, const char* helpId) {
		auto group = new GroupBox(title, this);
		if(helpId) {
			setHelp(group, helpId);
		}
		column->addWidget(group);
		return group;
	};

	{
		auto group = makeGroup(tr("Command Type"), nullptr);
		auto cur = gridOf(group);
		cur->setColumnStretch(0, 1);
		cur->setColumnStretch(1, 1);

		separator = makeRadio(tr("Separator"), "IDH_USER_COMMAND_SEPARATOR", this);
		chat = makeRadio(tr("Chat"), "IDH_USER_COMMAND_CHAT", this);
		raw = makeRadio(tr("Raw"), "IDH_USER_COMMAND_RAW", this);
		pm = makeRadio(tr("PM"), "IDH_USER_COMMAND_PM", this);
		cur->addWidget(separator, 0, 0);
		cur->addWidget(chat, 0, 1, Qt::AlignRight);
		cur->addWidget(raw, 1, 0);
		cur->addWidget(pm, 1, 1, Qt::AlignRight);

		for(auto button : { separator, chat, raw, pm }) {
			connect(button, &QRadioButton::clicked, this, [this] { updateControls(); });
		}
	}

	{
		auto group = makeGroup(tr("Context"), "IDH_USER_COMMAND_CONTEXT");
		auto cur = gridOf(group);
		cur->setColumnStretch(0, 1);
		cur->setColumnStretch(1, 1);

		hubMenu = makeCheck(tr("Hub Menu"), "IDH_USER_COMMAND_HUB_MENU", this);
		searchMenu = makeCheck(tr("Search Menu"), "IDH_USER_COMMAND_SEARCH_MENU", this);
		userMenu = makeCheck(tr("User Menu"), "IDH_USER_COMMAND_USER_MENU", this);
		fileListMenu = makeCheck(tr("Filelist Menu"), "IDH_USER_COMMAND_FILELIST_MENU", this);
		cur->addWidget(hubMenu, 0, 0);
		cur->addWidget(searchMenu, 0, 1, Qt::AlignRight);
		cur->addWidget(userMenu, 1, 0);
		cur->addWidget(fileListMenu, 1, 1, Qt::AlignRight);
	}

	{
		auto group = makeGroup(tr("Parameters"), nullptr);
		auto cur = vbox(group);

		auto label = new QLabel(tr("Name"), this);
		setHelp(label, "IDH_USER_COMMAND_NAME");
		cur->addWidget(label);
		nameBox = new QLineEdit(this);
		setHelp(nameBox, "IDH_USER_COMMAND_NAME");
		cur->addWidget(nameBox);

		label = new QLabel(tr("Command"), this);
		setHelp(label, "IDH_USER_COMMAND_COMMAND");
		cur->addWidget(label);
		commandBox = new QPlainTextEdit(this);
		setHelp(commandBox, "IDH_USER_COMMAND_COMMAND");
		commandBox->setTabChangesFocus(true);
		commandBox->setFixedHeight(commandBox->fontMetrics().lineSpacing() * 4 + 12);
		cur->addWidget(commandBox);

		label = new QLabel(tr("Hub address (see help for usage)"), this);
		setHelp(label, "IDH_USER_COMMAND_HUB");
		cur->addWidget(label);
		hubBox = new QLineEdit(this);
		setHelp(hubBox, "IDH_USER_COMMAND_HUB");
		cur->addWidget(hubBox);

		label = new QLabel(tr("To"), this);
		setHelp(label, "IDH_USER_COMMAND_NICK");
		cur->addWidget(label);
		nick = new QLineEdit(this);
		setHelp(nick, "IDH_USER_COMMAND_NICK");
		cur->addWidget(nick);

		once = makeCheck(tr("Send once per nick"), "IDH_USER_COMMAND_ONCE", this);
		cur->addWidget(once);
	}

	openHelp = new QCheckBox(tr("Always open help file with this dialog"), this);
	openHelp->setChecked(SETTING(OPEN_USER_CMD_HELP));
	outer->addWidget(new FormArea(form, this), 1);
	outer->addWidget(openHelp);

	{
		auto buttons = new QHBoxLayout();
		buttons->addStretch(1);

		auto ok = new QPushButton(resIcon("OK"), tr("OK"), this);
		ok->setDefault(true);
		connect(ok, &QPushButton::clicked, this, [this] { handleOKClicked(); });
		buttons->addWidget(ok);

		auto cancel = new QPushButton(resIcon("Cancel"), tr("Cancel"), this);
		connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
		buttons->addWidget(cancel);

		auto help = new QPushButton(resIcon("Help"), tr("Help"), this);
		help->setAutoDefault(false);
		connect(help, &QPushButton::clicked, this, [this] { showHelp(this, QStringLiteral("IDH_USER_COMMAND")); });
		buttons->addWidget(help);

		outer->addLayout(buttons);
	}

	int newType = None;
	if(type == UserCommand::TYPE_SEPARATOR) {
		separator->setChecked(true);
		newType = Separator;
	} else {
		commandBox->setPlainText(QString(command).replace(QStringLiteral("\r\n"), QStringLiteral("\n")));
		if(type == UserCommand::TYPE_RAW || type == UserCommand::TYPE_RAW_ONCE) {
			raw->setChecked(true);
			newType = Raw;
		} else if(type == UserCommand::TYPE_CHAT || type == UserCommand::TYPE_CHAT_ONCE) {
			if(to.isEmpty()) {
				chat->setChecked(true);
				newType = Chat;
			} else {
				pm->setChecked(true);
				nick->setText(to);
				newType = PM;
			}
		}
		if(type == UserCommand::TYPE_RAW_ONCE || type == UserCommand::TYPE_CHAT_ONCE) {
			once->setChecked(true);
		}
	}
	type = newType;

	hubBox->setText(hub);
	nameBox->setText(name);

	if(ctx & UserCommand::CONTEXT_HUB) {
		hubMenu->setChecked(true);
	}
	if(ctx & UserCommand::CONTEXT_USER) {
		userMenu->setChecked(true);
	}
	if(ctx & UserCommand::CONTEXT_SEARCH) {
		searchMenu->setChecked(true);
	}
	if(ctx & UserCommand::CONTEXT_FILELIST) {
		fileListMenu->setChecked(true);
	}

	updateControls();
	fitToScreen(this, 447);
}

void CommandDialog::showEvent(QShowEvent* event) {
	QDialog::showEvent(event);

	if(!helpShown && openHelp->isChecked()) {
		// launch the help file, instead of having the help in the dialog
		helpShown = true;
		showHelp(this, QStringLiteral("IDH_USER_COMMAND"));
	}
}

CommandDialog::Kind CommandDialog::kind() const {
	if(separator->isChecked()) {
		return Separator;
	} else if(raw->isChecked()) {
		return Raw;
	} else if(chat->isChecked()) {
		return Chat;
	} else if(pm->isChecked()) {
		return PM;
	}
	return None;
}

void CommandDialog::handleOKClicked() {
	const auto selected = kind();
	if(selected == None) {
		QMessageBox::warning(this, QStringLiteral(APPNAME), tr("Select a command type"));
		return;
	}
	name = nameBox->text();
	if(selected != Separator && (name.isEmpty() || commandBox->toPlainText().isEmpty())) {
		QMessageBox::warning(this, QStringLiteral(APPNAME), tr("Name and command must not be empty"));
		return;
	}

	ctx = 0;
	if(hubMenu->isChecked()) {
		ctx |= UserCommand::CONTEXT_HUB;
	}
	if(userMenu->isChecked()) {
		ctx |= UserCommand::CONTEXT_USER;
	}
	if(searchMenu->isChecked()) {
		ctx |= UserCommand::CONTEXT_SEARCH;
	}
	if(fileListMenu->isChecked()) {
		ctx |= UserCommand::CONTEXT_FILELIST;
	}

	hub = hubBox->text();

	// the text of the command as the older Windows program stores it: with DOS line ends
	command = selected == Separator ? QString() : fromStd(Text::toDOS(commandBox->toPlainText().toStdString()));
	if(selected == Raw && UserCommand::adc(hub.toStdString()) && !command.isEmpty() && !command.endsWith(QLatin1Char('\n'))) {
		command += QLatin1Char('\n');
	}

	switch(selected) {
	case Separator:
		type = UserCommand::TYPE_SEPARATOR;
		break;
	case Raw:
		type = once->isChecked() ? UserCommand::TYPE_RAW_ONCE : UserCommand::TYPE_RAW;
		break;
	case Chat:
		type = UserCommand::TYPE_CHAT;
		break;
	case PM:
		type = once->isChecked() ? UserCommand::TYPE_CHAT_ONCE : UserCommand::TYPE_CHAT;
		break;
	case None:
		break;
	}
	// only a private message has a recipient
	to = selected == PM ? nick->text() : QString();

	SettingsManager::getInstance()->set(SettingsManager::OPEN_USER_CMD_HELP, openHelp->isChecked());

	accept();
}

void CommandDialog::updateControls() {
	switch(kind()) {
	case Separator:
		nameBox->setEnabled(false);
		commandBox->setEnabled(false);
		nick->setEnabled(false);
		break;
	case Raw:
	case Chat:
		nameBox->setEnabled(true);
		commandBox->setEnabled(true);
		nick->setEnabled(false);
		break;
	case None:
	case PM:
		nameBox->setEnabled(true);
		commandBox->setEnabled(true);
		nick->setEnabled(true);
		break;
	}
}

}
