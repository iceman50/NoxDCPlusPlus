/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "UserMatchPage.h"

#include "HelpViewer.h"
#include "Icons.h"
#include "SettingsDialog.h"
#include "frames/ExperimentalFrame.h"

#include <dcpp/core/version.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/text/StringMatch.h>

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

#include <algorithm>

using namespace dcpp;

namespace nox {

namespace {

QString fromStd(const std::string& text) {
	return QString::fromStdString(text);
}

QStringList fieldNames() {
	return {
		QCoreApplication::translate("UserMatchDialog", "Nick"),
		QCoreApplication::translate("UserMatchDialog", "CID"),
		QCoreApplication::translate("UserMatchDialog", "IP"),
		QCoreApplication::translate("UserMatchDialog", "Hub address")
	};
}

QStringList methodNames() {
	return {
		QCoreApplication::translate("UserMatchDialog", "Partial match"),
		QCoreApplication::translate("UserMatchDialog", "Exact match"),
		QCoreApplication::translate("UserMatchDialog", "Regular Expression")
	};
}

}

// ---- the dialog ----------------------------------------------------------------------------------------------

UserMatchDialog::UserMatchDialog(QWidget* parent, const UserMatch* initialMatcher) :
QDialog(parent),
name(nullptr),
favs(nullptr),
ops(nullptr),
bots(nullptr),
rules(nullptr),
forceChat(nullptr),
ignoreChat(nullptr)
{
	setHelp(this, "IDH_USER_MATCH");
	setWindowTitle(tr("User matching definition"));
	setMinimumWidth(560);

	auto column = new QVBoxLayout(this);
	column->setSpacing(8);

	{
		auto group = new GroupBox(tr("Name"), this);
		column->addWidget(group);
		name = new QLineEdit(this);
		setHelp(name, "IDH_USER_MATCH_NAME");
		vbox(group)->addWidget(name);
	}

	{
		auto group = new GroupBox(QString(), this);
		column->addWidget(group);
		auto cur = hbox(group);
		cur->setSpacing(8);

		favs = makeCheck(tr("Match favorite users"), "IDH_USER_MATCH_FAVS", this);
		cur->addWidget(favs);
		ops = makeCheck(tr("Match operators"), "IDH_USER_MATCH_OPS", this);
		cur->addWidget(ops);
		bots = makeCheck(tr("Match bots"), "IDH_USER_MATCH_BOTS", this);
		cur->addWidget(bots);
		cur->addStretch(1);
	}

	{
		auto group = new GroupBox(QString(), this);
		column->addWidget(group);
		auto cur = vbox(group);

		rules = new QVBoxLayout();
		rules->setSpacing(3);
		cur->addLayout(rules);

		auto button = makeButton(tr("Add a rule"), "IDH_USER_MATCH_ADD_RULE", this);
		connect(button, &QPushButton::clicked, this, [this] { addRow(); });
		cur->addWidget(button, 0, Qt::AlignLeft);
	}

	{
		auto group = new GroupBox(QString(), this);
		column->addWidget(group);
		auto cur = hbox(group);
		cur->setSpacing(8);

		forceChat = makeCheck(tr("Always show chat messages"), "IDH_USER_MATCH_FORCE_CHAT", this);
		connect(forceChat, &QCheckBox::clicked, this, [this] { if(forceChat->isChecked()) ignoreChat->setChecked(false); });
		cur->addWidget(forceChat);

		ignoreChat = makeCheck(tr("Ignore chat messages"), "IDH_USER_MATCH_IGNORE_CHAT", this);
		connect(ignoreChat, &QCheckBox::clicked, this, [this] { if(ignoreChat->isChecked()) forceChat->setChecked(false); });
		cur->addWidget(ignoreChat);
		cur->addStretch(1);
	}

	{
		auto cur = hbox();
		cur->setSpacing(8);
		cur->addStretch(1);

		auto ok = new QPushButton(resIcon("OK"), tr("OK"), this);
		ok->setDefault(true);
		connect(ok, &QPushButton::clicked, this, [this] { handleOKClicked(); });
		cur->addWidget(ok);

		auto cancel = new QPushButton(resIcon("Cancel"), tr("Cancel"), this);
		connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
		cur->addWidget(cancel);

		auto help = new QPushButton(resIcon("Help"), tr("Help"), this);
		help->setAutoDefault(false);
		connect(help, &QPushButton::clicked, this, [this] { showHelp(this, QStringLiteral("IDH_USER_MATCH")); });
		cur->addWidget(help);

		column->addLayout(cur);
	}

	if(initialMatcher) {
		name->setText(fromStd(initialMatcher->name));

		favs->setChecked(initialMatcher->isSet(UserMatch::FAVS));
		ops->setChecked(initialMatcher->isSet(UserMatch::OPS));
		bots->setChecked(initialMatcher->isSet(UserMatch::BOTS));

		for(const auto& i : initialMatcher->rules) {
			addRow(&i);
		}

		if(initialMatcher->isSet(UserMatch::FORCE_CHAT)) {
			forceChat->setChecked(true);
		} else if(initialMatcher->isSet(UserMatch::IGNORE_CHAT)) {
			ignoreChat->setChecked(true);
		}

		result.style = initialMatcher->style;
		result.styleId = initialMatcher->styleId;
	}
}

void UserMatchDialog::handleOKClicked() {
	result.name = name->text().toStdString();

	if(result.name.empty()) {
		QMessageBox::warning(this, QStringLiteral(APPNAME), tr("Specify a name for this user matching definition"));
		return;
	}

	if(favs->isChecked()) { result.setFlag(UserMatch::FAVS); }
	if(ops->isChecked()) { result.setFlag(UserMatch::OPS); }
	if(bots->isChecked()) { result.setFlag(UserMatch::BOTS); }

	// each row of the rules is a widget with the field, the pattern, the method and the remove button
	for(int i = 0; i < rules->count(); ++i) {
		auto row = rules->itemAt(i)->widget();
		auto boxes = row->findChildren<QComboBox*>(QString(), Qt::FindDirectChildrenOnly);
		auto edit = row->findChild<QLineEdit*>(QString(), Qt::FindDirectChildrenOnly);

		UserMatch::Rule rule;
		rule.field = static_cast<decltype(rule.field)>(boxes.at(0)->currentIndex());
		rule.pattern = edit->text().toStdString();
		rule.setMethod(static_cast<UserMatch::Rule::Method>(boxes.at(1)->currentIndex()));
		result.addRule(std::move(rule));
	}

	if(forceChat->isChecked()) { result.setFlag(UserMatch::FORCE_CHAT); }
	else if(ignoreChat->isChecked()) { result.setFlag(UserMatch::IGNORE_CHAT); }

	accept();
}

void UserMatchDialog::addRow(const UserMatch::Rule* rule) {
	auto row = new QWidget(this);
	auto cur = hbox(row);
	cur->setContentsMargins(0, 0, 0, 0);

	auto field = new QComboBox(row);
	field->setAccessibleName(tr("What to match"));
	setHelp(field, "IDH_USER_MATCH_RULE_FIELD");
	field->addItems(fieldNames());
	field->setCurrentIndex(rule ? rule->field : 0);
	cur->addWidget(field);

	auto search = new QLineEdit(row);
	search->setAccessibleName(tr("Pattern"));
	setHelp(search, "IDH_USER_MATCH_RULE_PATTERN");
	if(rule) {
		search->setText(fromStd(rule->pattern));
	}
	cur->addWidget(search, 1);

	auto method = new QComboBox(row);
	method->setAccessibleName(tr("How to match"));
	setHelp(method, "IDH_USER_MATCH_RULE_METHOD");
	method->addItems(methodNames());
	method->setCurrentIndex(rule ? rule->getMethod() : 0);
	cur->addWidget(method);

	auto remove = makeButton(QStringLiteral("X"), "IDH_USER_MATCH_RULE_REMOVE", row);
	remove->setMinimumWidth(remove->fontMetrics().horizontalAdvance(remove->text()) + 20 + 8);
	connect(remove, &QPushButton::clicked, this, [this, row] {
		// the row goes once the click is done with its button
		rules->removeWidget(row);
		row->hide();
		row->deleteLater();
		layout()->activate();
		adjustSize();
	});
	cur->addWidget(remove);

	rules->addWidget(row);
	layout()->activate();
	adjustSize();
}

// ---- the page ------------------------------------------------------------------------------------------------

UserMatchPage::UserMatchPage(QWidget* parent) :
SettingsPage(parent, "IDH_USERMATCHPAGE"),
table(nullptr),
edit(nullptr),
up(nullptr),
down(nullptr),
remove(nullptr),
dirty(false)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	auto group = addGroup(tr("User matching definitions"), "IDH_SETTINGS_USER_MATCH_LIST");
	grid->addWidget(group, 0, 0);
	auto cur = vbox(group);
	cur->setSpacing(grid->spacing());

	table = new Table({ QString() }, this);
	table->setAccessibleName(tr("User matching definitions"));
	table->setHeaderHidden(true);
	cur->addWidget(table, 1);

	{
		auto row = new QGridLayout();
		row->setSpacing(cur->spacing());
		for(int i = 0; i < 5; ++i) {
			row->setColumnStretch(i, 1);
		}
		cur->addLayout(row);

		auto button = makeButton(tr("&Add"), "IDH_SETTINGS_USER_MATCH_ADD", this);
		connect(button, &QPushButton::clicked, this, [this] { handleAddClicked(); });
		row->addWidget(button, 0, 0);

		edit = makeButton(tr("&Edit"), "IDH_SETTINGS_USER_MATCH_EDIT", this);
		connect(edit, &QPushButton::clicked, this, [this] { handleEditClicked(); });
		row->addWidget(edit, 0, 1);

		up = makeButton(tr("Move &Up"), "IDH_SETTINGS_USER_MATCH_MOVE_UP", this);
		connect(up, &QPushButton::clicked, this, [this] { handleMoveClicked(-1); });
		row->addWidget(up, 0, 2);

		down = makeButton(tr("Move &Down"), "IDH_SETTINGS_USER_MATCH_MOVE_DOWN", this);
		connect(down, &QPushButton::clicked, this, [this] { handleMoveClicked(1); });
		row->addWidget(down, 0, 3);

		remove = makeButton(tr("&Remove"), "IDH_SETTINGS_USER_MATCH_REMOVE", this);
		connect(remove, &QPushButton::clicked, this, [this] { handleRemoveClicked(); });
		row->addWidget(remove, 0, 4);
	}

	{
		// the styles are edited in the Themes tab of the Experimental window
		auto button = makeButton(tr("Edit user-match appearance in the Experimental window"), "IDH_SETTINGS_USER_MATCH_STYLES", this);
		button->setIcon(resIcon("Users"));
		connect(button, &QPushButton::clicked, this, [this] {
			if(auto* dialog = qobject_cast<SettingsDialog*>(window())) {
				dialog->closeAndOpenExperimental(ExperimentalFrame::Themes);
			}
		});
		cur->addWidget(button, 0, Qt::AlignLeft);
	}

	list = UserMatchManager::getInstance()->getList();
	for(const auto& i : list) {
		addEntry(i);
	}

	handleSelectionChanged();

	connect(table, &QTreeWidget::itemSelectionChanged, this, [this] { handleSelectionChanged(); });
	connect(table, &QTreeWidget::itemDoubleClicked, this, [this] { handleEditClicked(); });
	// a double click on the empty part of the list adds a definition
	table->viewport()->installEventFilter(this);

	// Insert adds a definition and Delete removes the selected ones
	auto insertKey = new QShortcut(QKeySequence(Qt::Key_Insert), table, nullptr, nullptr, Qt::WidgetShortcut);
	connect(insertKey, &QShortcut::activated, this, [this] { handleAddClicked(); });
	auto deleteKey = new QShortcut(QKeySequence(Qt::Key_Delete), table, nullptr, nullptr, Qt::WidgetShortcut);
	connect(deleteKey, &QShortcut::activated, this, [this] { handleRemoveClicked(); });
}

bool UserMatchPage::eventFilter(QObject* watched, QEvent* event) {
	if(watched == table->viewport() && event->type() == QEvent::MouseButtonDblClick) {
		auto mouse = static_cast<QMouseEvent*>(event);
		if(!table->itemAt(mouse->position().toPoint())) {
			handleAddClicked();
			return true;
		}
	}
	return SettingsPage::eventFilter(watched, event);
}

void UserMatchPage::write() {
	if(dirty) {
		UserMatchManager::getInstance()->setList(std::move(list));
	}
}

std::vector<int> UserMatchPage::selection() const {
	std::vector<int> rows;
	for(auto item : table->selectedRows()) {
		rows.push_back(table->indexOfTopLevelItem(item));
	}
	return rows;
}

void UserMatchPage::handleSelectionChanged() {
	const auto sel = selection();

	bool predef = false;
	for(auto i : sel) {
		if(list[i].isSet(UserMatch::PREDEFINED)) {
			predef = true;
			break;
		}
	}

	edit->setEnabled(sel.size() == 1 && !predef);
	up->setEnabled(!sel.empty());
	down->setEnabled(!sel.empty());
	remove->setEnabled(!sel.empty() && !predef);
}

QString UserMatchPage::tooltipOf(const UserMatch& matcher) {
	const auto tr = [](const char* text) { return QCoreApplication::translate("UserMatchPage", text); };

	QStringList lines;
	lines << tr("Name: %1").arg(fromStd(matcher.name));

	if(matcher.isSet(UserMatch::PREDEFINED)) {
		lines << tr("Predefined");
	}
	if(matcher.isSet(UserMatch::GENERATED)) {
		lines << tr("Generated by %1").arg(QStringLiteral(APPNAME));
	}

	if(matcher.empty()) {
		lines << tr("Match every user");
	}

	if(matcher.isSet(UserMatch::FAVS)) {
		lines << tr("Match favorite users");
	}
	if(matcher.isSet(UserMatch::OPS)) {
		lines << tr("Match operators");
	}
	if(matcher.isSet(UserMatch::BOTS)) {
		lines << tr("Match bots");
	}

	const auto fields = fieldNames();
	const auto methods = methodNames();
	for(const auto& rule : matcher.rules) {
		lines << tr("%1 %2: %3").arg(fields[rule.field], methods[rule.getMethod()], fromStd(rule.pattern));
	}

	if(matcher.isSet(UserMatch::FORCE_CHAT)) {
		lines << tr("Always show chat messages");
	} else if(matcher.isSet(UserMatch::IGNORE_CHAT)) {
		lines << tr("Ignore chat messages");
	}

	if(!matcher.style.font.empty()) {
		lines << tr("Custom font");
	}
	if(matcher.style.textColor >= 0) {
		lines << tr("Custom text color");
	}
	if(matcher.style.bgColor >= 0) {
		lines << tr("Custom background color");
	}

	// a line of a tip is cut at 100 characters, as in the older Windows program
	for(auto& line : lines) {
		if(line.size() > 100) {
			line = line.left(97) + QStringLiteral("...");
		}
	}
	return lines.join(QLatin1Char('\n'));
}

void UserMatchPage::handleAddClicked() {
	UserMatchDialog dlg(this);
	if(dlg.exec() == QDialog::Accepted) {
		list.push_back(dlg.getResult());

		addEntry(dlg.getResult());

		setDirty();
	}
}

void UserMatchPage::handleEditClicked() {
	const auto sel = selection();
	if(sel.size() != 1) {
		return;
	}

	const int row = sel.front();
	if(list[row].isSet(UserMatch::PREDEFINED)) {
		return;
	}

	UserMatchDialog dlg(this, &list[row]);
	if(dlg.exec() == QDialog::Accepted) {
		list[row] = dlg.getResult();

		delete table->takeTopLevelItem(row);
		addEntry(dlg.getResult(), row);
		table->setCurrentItem(table->topLevelItem(row));

		setDirty();
	}
}

void UserMatchPage::handleMoveClicked(int delta) {
	const auto sel = selection();
	if(sel.empty()) {
		return;
	}

	const int count = table->topLevelItemCount();
	std::vector<int> moved;
	// the one that goes first is the one nearest to the end it is going to
	auto order = sel;
	if(delta > 0) {
		std::reverse(order.begin(), order.end());
	}
	for(auto i : order) {
		const int target = i + delta;
		if(target < 0 || target >= count) {
			continue;
		}

		std::swap(list[i], list[target]);

		delete table->takeTopLevelItem(i);
		addEntry(list[target], target);
		moved.push_back(target);
	}

	table->clearSelection();
	for(auto i : moved) {
		table->topLevelItem(i)->setSelected(true);
	}
	handleSelectionChanged();

	setDirty();
}

void UserMatchPage::handleRemoveClicked() {
	if(!table->hasSelection()) {
		return;
	}

	if(QMessageBox::question(this, QStringLiteral(APPNAME), tr("Do you really want to delete selected user matching definitions?")) == QMessageBox::Yes) {
		// the predefined definitions stay
		auto sel = selection();
		for(auto it = sel.rbegin(); it != sel.rend(); ++it) {
			const int i = *it;
			if(list[i].isSet(UserMatch::PREDEFINED)) {
				continue;
			}

			list.erase(list.begin() + i);
			delete table->takeTopLevelItem(i);
		}
	}

	setDirty();
}

void UserMatchPage::addEntry(const UserMatch& matcher, int index) {
	auto row = new QTreeWidgetItem(QStringList { fromStd(matcher.name) });
	row->setToolTip(0, tooltipOf(matcher));
	if(index < 0) {
		table->addTopLevelItem(row);
	} else {
		table->insertTopLevelItem(index, row);
	}
}

}
