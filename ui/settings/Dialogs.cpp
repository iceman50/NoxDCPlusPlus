/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Dialogs.h"

#include "HelpTexts.h"
#include "Icons.h"
#include "PlainText.h"
#include "SettingsPage.h"

#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QToolTip>
#include <QVBoxLayout>

namespace nox {

namespace {

// the help of the fields of the dialogs is shown as a tooltip, as the older Windows dialogs show it
class TipFilter : public QObject {
public:
	explicit TipFilter(QObject* parent) : QObject(parent) { }

	bool eventFilter(QObject* watched, QEvent* event) override {
		if(event->type() == QEvent::ToolTip) {
			auto widget = qobject_cast<QWidget*>(watched);
			auto help = static_cast<QHelpEvent*>(event);
			auto position = help->pos();
			const auto text = widget ? helpText(helpIdOf(widget, &position)) : QString();
			if(!text.isEmpty()) {
				QToolTip::showText(help->globalPos(), text, widget);
				return true;
			}
		}
		return QObject::eventFilter(watched, event);
	}
};

void watchTips(QWidget* root) {
	auto filter = new TipFilter(root);
	root->installEventFilter(filter);
	for(auto child : root->findChildren<QWidget*>()) {
		child->installEventFilter(filter);
	}
}

QPushButton* okButton(QWidget* parent) {
	auto button = new QPushButton(resIcon("OK"), QDialog::tr("OK"), parent);
	button->setDefault(true);
	setHelp(button, "IDH_DCPP_OK");
	return button;
}

QPushButton* cancelButton(QWidget* parent) {
	auto button = new QPushButton(resIcon("Cancel"), QDialog::tr("Cancel"), parent);
	setHelp(button, "IDH_DCPP_CANCEL");
	return button;
}

}

ParamDialog::ParamDialog(QWidget* parent, const QString& title) : QDialog(parent), left(nullptr) {
	setWindowTitle(title);
	setModal(true);

	auto grid = new QHBoxLayout(this);
	grid->setContentsMargins(3, 3, 3, 3);
	grid->setSpacing(6);

	left = new QVBoxLayout;
	left->setSpacing(3);
	grid->addLayout(left, 1);

	auto buttons = new QVBoxLayout;
	buttons->setSpacing(3);
	auto ok = okButton(this);
	auto cancel = cancelButton(this);
	buttons->addWidget(ok);
	buttons->addWidget(cancel);
	buttons->addStretch(1);
	grid->addLayout(buttons);
	connect(ok, &QPushButton::clicked, this, &QDialog::accept);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

	setMinimumWidth(365);
}

ParamDialog::ParamDialog(QWidget* parent, const QString& title, const QString& name, const QString& value, bool password) :
ParamDialog(parent, title)
{
	addTextBox(name, value, password);
}

void ParamDialog::addTextBox(const QString& name, const QString& value, bool password) {
	auto group = new GroupBox(name, this);
	auto box = new QLineEdit(value, group);
	if(password) {
		box->setEchoMode(QLineEdit::Password);
	}
	vbox(group)->addWidget(box);
	left->addWidget(group);
	getters.push_back([box] { return box->text(); });
	group->setToolTip(plain(name));
}

void ParamDialog::addIntTextBox(const QString& name, const QString& value, int minimum, int maximum) {
	auto group = new GroupBox(name, this);
	auto box = new QSpinBox(group);
	box->setRange(minimum, maximum);
	box->setValue(value.toInt());
	vbox(group)->addWidget(box);
	left->addWidget(group);
	getters.push_back([box] { return QString::number(box->value()); });
	group->setToolTip(plain(name));
}

void ParamDialog::addComboBox(const QString& name, const QStringList& choices, int selected, bool editable) {
	auto group = new GroupBox(name, this);
	auto box = new QComboBox(group);
	box->setEditable(editable);
	box->addItems(choices);
	box->setCurrentIndex(selected);
	vbox(group)->addWidget(box);
	left->addWidget(group);
	getters.push_back([box] { return box->currentText(); });
	group->setToolTip(plain(name));
}

void ParamDialog::done(int code) {
	if(code == QDialog::Accepted) {
		result.clear();
		for(auto& getter : getters) {
			result << getter();
		}
	}
	QDialog::done(code);
}

StringListDialog::StringListDialog(QWidget* parent, const QStringList& initial, bool unique) :
QDialog(parent),
editBox(nullptr),
list(nullptr),
unique(unique)
{
	// the pieces are made by build(), once the subclass can answer for its texts
	pending = initial;
}

QString StringListDialog::title() const {
	return tr("List configuration");
}

QString StringListDialog::editTitle() const {
	return tr("Item edition");
}

QString StringListDialog::editDescription() const {
	return tr("Value");
}

const char* StringListDialog::helpId(HelpField field) const {
	switch(field) {
	case HelpDialog: return "IDH_STRING_LIST";
	case HelpEditBox: return "IDH_STRING_LIST_EDIT_BOX";
	case HelpList: return "IDH_STRING_LIST_LIST";
	case HelpAdd: return "IDH_STRING_LIST_ADD";
	case HelpMoveUp: return "IDH_STRING_LIST_MOVE_UP";
	case HelpMoveDown: return "IDH_STRING_LIST_MOVE_DOWN";
	case HelpEdit: return "IDH_STRING_LIST_EDIT";
	case HelpRemove: return "IDH_STRING_LIST_REMOVE";
	}
	return nullptr;
}

void StringListDialog::add(const QString& text) {
	insert(text);
}

void StringListDialog::edit(int row, const QString& text) {
	ParamDialog dialog(this, editTitle(), editDescription(), text);
	if(dialog.exec() == QDialog::Accepted) {
		modify(row, dialog.value());
	}
}

void StringListDialog::insert(const QString& line, int index) {
	if(!checkUnique(line)) {
		return;
	}
	if(index < 0) {
		index = list->count();
	}
	list->insertItem(index, line);
	list->scrollToItem(list->item(index));
}

void StringListDialog::modify(int row, const QString& text) {
	if(!checkUnique(text)) {
		return;
	}
	list->item(row)->setText(text);
}

bool StringListDialog::checkUnique(const QString& text) {
	if(!unique) {
		return true;
	}
	for(int row = 0; row < list->count(); ++row) {
		if(list->item(row)->text().compare(text, Qt::CaseInsensitive) == 0) {
			list->scrollToItem(list->item(row));
			return false;
		}
	}
	return true;
}

void StringListDialog::build() {
	if(built) {
		return;
	}
	built = true;
	setHelp(this, helpId(HelpDialog));

	auto grid = new QGridLayout(this);
	grid->setContentsMargins(3, 3, 3, 3);
	grid->setSpacing(3);
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(1, 1);

	editBox = new QLineEdit(this);
	editBox->setAccessibleName(tr("Item"));
	setHelp(editBox, helpId(HelpEditBox));
	grid->addWidget(editBox, 0, 0);

	addBtn = new QPushButton(tr("&Add"), this);
	setHelp(addBtn, helpId(HelpAdd));
	connect(addBtn, &QPushButton::clicked, this, &StringListDialog::addClicked);
	grid->addWidget(addBtn, 0, 1);

	list = new QListWidget(this);
	list->setAccessibleName(tr("Items"));
	list->setSelectionMode(QAbstractItemView::ExtendedSelection);
	setHelp(list, helpId(HelpList));
	grid->addWidget(list, 1, 0);

	auto cur = new QVBoxLayout;
	cur->setSpacing(3);
	up = new QPushButton(tr("Move &Up"), this);
	setHelp(up, helpId(HelpMoveUp));
	connect(up, &QPushButton::clicked, this, &StringListDialog::moveUp);
	down = new QPushButton(tr("Move &Down"), this);
	setHelp(down, helpId(HelpMoveDown));
	connect(down, &QPushButton::clicked, this, &StringListDialog::moveDown);
	editBtn = new QPushButton(tr("&Edit"), this);
	setHelp(editBtn, helpId(HelpEdit));
	connect(editBtn, &QPushButton::clicked, this, &StringListDialog::editSelected);
	remove = new QPushButton(tr("&Remove"), this);
	setHelp(remove, helpId(HelpRemove));
	connect(remove, &QPushButton::clicked, this, &StringListDialog::removeSelected);
	for(auto button : { up, down, editBtn, remove }) {
		button->setAutoDefault(false);
		cur->addWidget(button);
	}
	cur->addStretch(1);
	auto ok = okButton(this);
	// the default button is the "Add" button
	ok->setDefault(false);
	addBtn->setDefault(true);
	auto cancel = cancelButton(this);
	cur->addWidget(ok);
	cur->addWidget(cancel);
	connect(ok, &QPushButton::clicked, this, &QDialog::accept);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	grid->addLayout(cur, 1, 1);

	for(auto& line : pending) {
		insert(line);
	}
	pending.clear();

	connect(list, &QListWidget::itemSelectionChanged, this, &StringListDialog::updateButtons);
	connect(list, &QListWidget::itemDoubleClicked, this, [this] { editSelected(); });
	connect(editBox, &QLineEdit::textChanged, this, [this] { addBtn->setEnabled(!editBox->text().isEmpty()); });
	updateButtons();
	addBtn->setEnabled(false);

	setWindowTitle(title());
	resize(400, 316);
	watchTips(this);
}

int StringListDialog::exec() {
	build();
	return QDialog::exec();
}

void StringListDialog::keyPressEvent(QKeyEvent* event) {
	if(list && list->hasFocus() && event->key() == Qt::Key_Insert) {
		addClicked();
	} else if(list && list->hasFocus() && event->key() == Qt::Key_Delete) {
		removeSelected();
	} else {
		QDialog::keyPressEvent(event);
	}
}

void StringListDialog::updateButtons() {
	const bool enable = !list->selectedItems().isEmpty();
	up->setEnabled(enable);
	down->setEnabled(enable);
	editBtn->setEnabled(enable);
	remove->setEnabled(enable);
}

void StringListDialog::addClicked() {
	if(editBox->text().isEmpty()) {
		return;
	}
	add(editBox->text());
	editBox->setFocus();
	editBox->selectAll();
}

void StringListDialog::moveUp() {
	QList<int> rows;
	for(int i = 0; i < list->count(); ++i) {
		if(list->item(i)->isSelected()) {
			rows << i;
		}
	}
	for(auto i : rows) {
		if(i > 0) {
			auto item = list->takeItem(i);
			list->insertItem(i - 1, item);
			item->setSelected(true);
		}
	}
}

void StringListDialog::moveDown() {
	QList<int> rows;
	for(int i = list->count() - 1; i >= 0; --i) {
		if(list->item(i)->isSelected()) {
			rows << i;
		}
	}
	for(auto i : rows) {
		if(i < list->count() - 1) {
			auto item = list->takeItem(i);
			list->insertItem(i + 1, item);
			item->setSelected(true);
		}
	}
}

void StringListDialog::editSelected() {
	for(int i = 0; i < list->count(); ++i) {
		if(list->item(i)->isSelected()) {
			edit(i, list->item(i)->text());
		}
	}
}

void StringListDialog::removeSelected() {
	for(int i = list->count() - 1; i >= 0; --i) {
		if(list->item(i)->isSelected()) {
			delete list->takeItem(i);
		}
	}
}

void StringListDialog::done(int code) {
	if(code == QDialog::Accepted) {
		result.clear();
		for(int i = 0; i < list->count(); ++i) {
			result << list->item(i)->text();
		}
	}
	QDialog::done(code);
}


ItemsEditDialog::ItemsEditDialog(QWidget* parent, const QString& name, const QStringList& lines, bool unique) :
StringListDialog(parent, lines, unique),
name(name)
{
}

void ItemsEditDialog::add(const QString& text) {
	for(const auto& part : text.split(QLatin1Char(';'))) {
		if(!part.isEmpty()) {
			insert(part);
		}
	}
}

void ItemsEditDialog::edit(int row, const QString& text) {
	ParamDialog dialog(this, editTitle(), editDescription(), text);
	if(dialog.exec() == QDialog::Accepted) {
		bool modified = false;
		for(const auto& part : dialog.value().split(QLatin1Char(';'))) {
			if(!part.isEmpty()) {
				if(!modified) {
					modify(row, part);
					modified = true;
				} else {
					insert(part, ++row);
				}
			}
		}
	}
}

}
