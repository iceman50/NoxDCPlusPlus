/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "SettingsPage.h"

#include "FileDialogs.h"

#include <dcpp/settings/SettingsManager.h>

#include <QAbstractItemView>
#include <algorithm>
#include <QCheckBox>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QVBoxLayout>

using dcpp::SettingsManager;

namespace nox {

namespace {

const char* const helpProperty = "noxHelp";
const int helpRole = Qt::UserRole + 100;

QString textOf(const QWidget* widget) {
	if(auto line = qobject_cast<const QLineEdit*>(widget)) {
		return line->text();
	}
	if(auto plain = qobject_cast<const QPlainTextEdit*>(widget)) {
		auto text = plain->toPlainText();
#ifdef _WIN32
		// The current program, which can use the same profile, shows a line break only where both characters are.
		text.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
#endif
		return text;
	}
	return QString();
}

void setTextOf(QWidget* widget, const QString& text) {
	if(auto line = qobject_cast<QLineEdit*>(widget)) {
		line->setText(text);
		// (a long text is read from its start)
		line->setCursorPosition(0);
	} else if(auto plain = qobject_cast<QPlainTextEdit*>(widget)) {
		plain->setPlainText(text);
	}
}

std::string utf8(const QString& text) {
	return text.toStdString();
}

}

void setHelp(QWidget* widget, const char* id) {
	widget->setProperty(helpProperty, QString::fromLatin1(id));
}

void setHelp(QAction* action, const char* id) {
	action->setProperty(helpProperty, QString::fromLatin1(id));
}

QString helpIdOf(const QAction* action) {
	return action->property(helpProperty).toString();
}

void setRowHelp(QTreeWidgetItem* row, const char* id) {
	for(int i = 0; i < row->columnCount(); ++i) {
		row->setData(i, helpRole, QString::fromLatin1(id));
	}
}

QString helpIdOf(const QWidget* widget, const QPoint* position) {
	// (up to the window: the one that a dialog belongs to has another help)
	for(auto w = widget; w; w = w->isWindow() ? nullptr : w->parentWidget()) {
		// the viewport of a list or table belongs to the view
		auto view = qobject_cast<const QAbstractItemView*>(w);
		if(!view && w->parentWidget()) {
			view = qobject_cast<const QAbstractItemView*>(w->parentWidget());
			if(view && view->viewport() != w) {
				view = nullptr;
			}
		}
		if(view) {
			const auto index = position ? view->indexAt(*position) : view->currentIndex();
			const auto row = index.isValid() ? index.data(helpRole).toString() : QString();
			if(!row.isEmpty()) {
				return row;
			}
		}
		const auto id = w->property(helpProperty).toString();
		if(!id.isEmpty()) {
			return id;
		}
	}
	return QString();
}

QSize GroupBox::minimumSizeHint() const {
	auto size = QGroupBox::minimumSizeHint();
	size.setWidth(std::max(size.width(), fontMetrics().horizontalAdvance(title()) + 28));
	return size;
}

QSize GroupBox::sizeHint() const {
	auto size = QGroupBox::sizeHint();
	size.setWidth(std::max(size.width(), fontMetrics().horizontalAdvance(title()) + 28));
	return size;
}

QVBoxLayout* vbox(QWidget* parent) {
	auto layout = new QVBoxLayout(parent);
	layout->setSpacing(3);
	return layout;
}

QHBoxLayout* hbox(QWidget* parent) {
	auto layout = new QHBoxLayout(parent);
	layout->setSpacing(3);
	return layout;
}

QGridLayout* gridOf(QWidget* parent) {
	auto layout = new QGridLayout(parent);
	layout->setSpacing(3);
	return layout;
}

QLineEdit* makeNumberBox(QWidget* parent, int digits) {
	auto box = new QLineEdit(parent);
	box->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[0-9]*")), box));
	if(digits > 0) {
		// (The frame, the margins and the cursor take the rest.)
		box->setFixedWidth(box->fontMetrics().horizontalAdvance(QString(digits, QLatin1Char('0'))) + 16);
	}
	return box;
}

QSpinBox* makeSpinBox(int minimum, int maximum, QWidget* parent) {
	auto box = new QSpinBox(parent);
	box->setRange(minimum, maximum);
	box->setAlignment(Qt::AlignRight);
	return box;
}

void limitWidth(QComboBox* box, int letters) {
	box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	box->setMinimumContentsLength(letters);
}

void preventSpaces(QLineEdit* box) {
	QObject::connect(box, &QLineEdit::textEdited, box, [box](const QString& text) {
		if(text.contains(QLatin1Char(' '))) {
			auto caret = box->cursorPosition() - 1;
			box->setText(QString(text).remove(QLatin1Char(' ')));
			box->setCursorPosition(std::max(caret, 0));
		}
	});
}

QCheckBox* makeCheck(const QString& text, const char* helpId, QWidget* parent) {
	auto box = new QCheckBox(text, parent);
	if(helpId) {
		setHelp(box, helpId);
	}
	return box;
}

QRadioButton* makeRadio(const QString& text, const char* helpId, QWidget* parent) {
	auto button = new QRadioButton(text, parent);
	if(helpId) {
		setHelp(button, helpId);
	}
	return button;
}

QPushButton* makeButton(const QString& text, const char* helpId, QWidget* parent) {
	auto button = new QPushButton(text, parent);
	button->setAutoDefault(false);
	if(helpId) {
		setHelp(button, helpId);
	}
	return button;
}

Table::Table(const QStringList& columns, QWidget* parent) : QTreeWidget(parent) {
	setColumnCount(columns.size());
	setHeaderLabels(columns);
	setRootIsDecorated(false);
	setUniformRowHeights(true);
	setAllColumnsShowFocus(true);
	setSelectionMode(QAbstractItemView::ExtendedSelection);
	setAcceptDrops(true);
}

QTreeWidgetItem* Table::addRow(const QStringList& cells) {
	return new QTreeWidgetItem(this, cells);
}

QList<QTreeWidgetItem*> Table::selectedRows() const {
	auto rows = selectedItems();
	std::sort(rows.begin(), rows.end(), [this](QTreeWidgetItem* a, QTreeWidgetItem* b) {
		return indexOfTopLevelItem(a) < indexOfTopLevelItem(b);
	});
	return rows;
}

void Table::dragEnterEvent(QDragEnterEvent* event) {
	if(event->mimeData()->hasUrls()) {
		event->acceptProposedAction();
	}
}

void Table::dragMoveEvent(QDragMoveEvent* event) {
	if(event->mimeData()->hasUrls()) {
		event->acceptProposedAction();
	}
}

void Table::dropEvent(QDropEvent* event) {
	QStringList paths;
	for(const auto& url : event->mimeData()->urls()) {
		if(url.isLocalFile()) {
			paths << systemPath(url.toLocalFile());
		}
	}
	if(!paths.isEmpty()) {
		event->acceptProposedAction();
		Q_EMIT pathsDropped(paths);
	}
}

CheckList::CheckList(QWidget* parent) : QListWidget(parent) {
	setUniformItemSizes(true);
}

QListWidgetItem* CheckList::add(const QString& text, bool checked, const char* helpId) {
	auto item = new QListWidgetItem(text, this);
	item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
	item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
	// a row is a little higher than the text, as in the Windows list
	item->setSizeHint(QSize(0, fontMetrics().height() + 7));
	if(helpId) {
		item->setData(helpRole, QString::fromLatin1(helpId));
	}
	return item;
}

bool CheckList::isChecked(int row) const {
	return item(row)->checkState() == Qt::Checked;
}

SettingsPage::SettingsPage(QWidget* parent, const char* pageHelpId) :
QWidget(parent),
grid(new QGridLayout(this)),
pageHelpId(QString::fromLatin1(pageHelpId))
{
	// the spacing and the padding of win32/settings/base/PropPage.cpp
	grid->setSpacing(10);
	grid->setContentsMargins(7, 4, 7, 8);
	setHelp(this, pageHelpId);
}

void SettingsPage::read(const Items& items) {
	auto settings = SettingsManager::getInstance();

	for(auto& i : items) {
		switch(i.type) {
		case Str:
			{
				auto setting = static_cast<SettingsManager::StrSetting>(i.setting);
				if(!settings->isDefault(setting)) {
					setTextOf(i.widget, QString::fromStdString(settings->get(setting)));
				}
				break;
			}
		case Int:
			{
				auto setting = static_cast<SettingsManager::IntSetting>(i.setting);
				if(!settings->isDefault(setting)) {
					setTextOf(i.widget, QString::number(settings->get(setting)));
				}
				break;
			}
		case IntSpin:
			{
				auto setting = static_cast<SettingsManager::IntSetting>(i.setting);
				static_cast<QSpinBox*>(i.widget)->setValue(settings->get(setting));
				break;
			}
		case Int64:
			{
				auto setting = static_cast<SettingsManager::Int64Setting>(i.setting);
				if(!settings->isDefault(setting)) {
					setTextOf(i.widget, QString::number(settings->get(setting)));
				}
				break;
			}
		case Int64Spin:
			{
				auto setting = static_cast<SettingsManager::Int64Setting>(i.setting);
				setTextOf(i.widget, QString::number(settings->get(setting)));
				break;
			}
		case Bool:
			{
				auto setting = static_cast<SettingsManager::BoolSetting>(i.setting);
				static_cast<QCheckBox*>(i.widget)->setChecked(settings->get(setting));
				break;
			}
		}
	}
}

void SettingsPage::write(const Items& items) {
	auto settings = SettingsManager::getInstance();

	for(auto& i : items) {
		switch(i.type) {
		case Str:
			settings->set(static_cast<SettingsManager::StrSetting>(i.setting), utf8(textOf(i.widget)));
			break;
		case Int:
			settings->set(static_cast<SettingsManager::IntSetting>(i.setting), utf8(textOf(i.widget)));
			break;
		case IntSpin:
			settings->set(static_cast<SettingsManager::IntSetting>(i.setting),
				std::to_string(static_cast<QSpinBox*>(i.widget)->value()));
			break;
		case Int64:
		case Int64Spin:
			settings->set(static_cast<SettingsManager::Int64Setting>(i.setting), utf8(textOf(i.widget)));
			break;
		case Bool:
			settings->set(static_cast<SettingsManager::BoolSetting>(i.setting),
				static_cast<QCheckBox*>(i.widget)->isChecked());
			break;
		}
	}
}

void SettingsPage::read(const ListItem* listItems, CheckList* list) {
	lists.emplace_back(list, listItems);

	auto settings = SettingsManager::getInstance();
	for(size_t i = 0; listItems[i].setting != 0; ++i) {
		list->add(tr(listItems[i].description),
			listItems[i].readF ? listItems[i].readF() :
			settings->get(static_cast<SettingsManager::BoolSetting>(listItems[i].setting), true),
			listItems[i].helpId);
	}
}

void SettingsPage::write(CheckList* list) {
	const ListItem* listItems = nullptr;
	for(auto& entry : lists) {
		if(entry.first == list) {
			listItems = entry.second;
		}
	}
	if(!listItems) {
		return;
	}

	auto settings = SettingsManager::getInstance();
	for(size_t i = 0; listItems[i].setting != 0; ++i) {
		const auto checked = list->isChecked(static_cast<int>(i));
		if(listItems[i].writeF) {
			listItems[i].writeF(checked);
		} else {
			settings->set(static_cast<SettingsManager::BoolSetting>(listItems[i].setting), checked);
		}
	}
}

void SettingsPage::browseDirectory(QLineEdit* box, int setting) {
	auto dir = box->text();
	if(dir.isEmpty()) {
		dir = QString::fromStdString(SettingsManager::getInstance()->get(static_cast<SettingsManager::StrSetting>(setting)));
	}
	dir = filedialogs::folder(this, QString(), dir);
	if(!dir.isEmpty()) {
		box->setText(dir);
	}
}

void SettingsPage::browseFile(QLineEdit* box, int setting) {
	auto target = box->text();
	if(target.isEmpty()) {
		target = QString::fromStdString(SettingsManager::getInstance()->get(static_cast<SettingsManager::StrSetting>(setting)));
	}
	target = filedialogs::openFile(this, QString(), target);
	if(!target.isEmpty()) {
		box->setText(target);
	}
}

QGroupBox* SettingsPage::addGroup(const QString& title, const char* helpId) {
	auto group = new GroupBox(title, this);
	if(helpId) {
		setHelp(group, helpId);
	}
	return group;
}

QLabel* SettingsPage::makeLabel(const QString& text, const char* helpId) {
	auto label = new QLabel(text, this);
	if(helpId) {
		setHelp(label, helpId);
	}
	return label;
}

}
