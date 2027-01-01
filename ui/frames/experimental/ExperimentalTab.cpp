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

#include "ExperimentalTab.h"

#include "LiveSettings.h"
#include "settings/SettingsPage.h"

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace nox {

namespace {

/** The narrowest a column gets, before scaling: room for a label, a number field and its unit. */
constexpr int minColumnWidth = 500;

}

ExperimentalTab::ExperimentalTab(const QString& title, LiveSettings& live, QWidget* parent) :
	QWidget(parent), live(live), tabTitle(title)
{
	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setFocusPolicy(Qt::NoFocus);   // (the Tab key goes from field to field)
	outer->addWidget(scroll);

	body = new QWidget;
	auto* columns = new QHBoxLayout(body);
	columns->setContentsMargins(10, 10, 10, 10);
	columns->setSpacing(10);
	left = new QVBoxLayout;
	right = new QVBoxLayout;
	left->setSpacing(10);
	right->setSpacing(10);
	columns->addLayout(left, 1);
	columns->addLayout(right, 1);
	scroll->setWidget(body);
}

void ExperimentalTab::ensureBuilt() {
	if(built) {
		return;
	}
	built = true;
	build();
	arrange();
	Q_EMIT builtNow();
}

QGroupBox* ExperimentalTab::addGroup(Column column, const QString& title, const char* helpId, bool stretch) {
	auto* group = new GroupBox(title, body);
	auto* grid = new QGridLayout(group);
	grid->setColumnStretch(1, 0);
	grid->setColumnStretch(3, 1);
	// The same both ways: a row of its own in the grid takes its spacing from it only then.
	grid->setSpacing(6);
	group->setProperty("nextRow", 0);
	if(helpId) {
		setHelp(group, helpId);
	}
	placed.push_back({ group, column, stretch });
	return group;
}

QGridLayout* ExperimentalTab::groupGrid(QGroupBox* group) {
	return static_cast<QGridLayout*>(group->layout());
}

int ExperimentalTab::nextRow(QGroupBox* group) {
	const int row = group->property("nextRow").toInt();
	group->setProperty("nextRow", row + 1);
	return row;
}

QCheckBox* ExperimentalTab::addCheck(QGroupBox* group, const QString& text, int setting, const char* helpId) {
	auto* box = new QCheckBox(text, group);
	if(helpId) {
		setHelp(box, helpId);
	}
	groupGrid(group)->addWidget(box, nextRow(group), 0, 1, 4);
	live.addBool(box, setting);
	return box;
}

QSpinBox* ExperimentalTab::addInt(QGroupBox* group, const QString& text, int setting, const char* helpId, const QString& unit,
	int minimum, int maximum, int multiplier)
{
	const int row = nextRow(group);
	auto* label = new QLabel(text, group);
	auto* spin = new QSpinBox(group);
	spin->setRange(minimum, maximum);
	spin->setAccessibleName(text);
	spin->setKeyboardTracking(true);
	spin->setMinimumWidth(110);
	auto* unitLabel = new QLabel(unit, group);
	if(helpId) {
		setHelp(label, helpId);
		setHelp(spin, helpId);
		setHelp(unitLabel, helpId);
	}
	auto* grid = groupGrid(group);
	grid->addWidget(label, row, 0);
	grid->addWidget(spin, row, 1);
	grid->addWidget(unitLabel, row, 2, 1, 2);
	live.addInt(spin, setting, multiplier);
	return spin;
}

QLabel* ExperimentalTab::addNote(QGroupBox* group, const QString& text, const char* helpId) {
	auto* label = new QLabel(text, group);
	label->setWordWrap(true);
	if(helpId) {
		setHelp(label, helpId);
	}
	groupGrid(group)->addWidget(label, nextRow(group), 0, 1, 4);
	return label;
}

void ExperimentalTab::arrange() {
	// Two columns when there is room for two, else one with the right column's groups below the left's.
	const bool two = scroll->viewport()->width() >= 2 * minColumnWidth * (logicalDpiX() / 96.0) || scroll->viewport()->width() <= 0;
	for(const auto& item: placed) {
		item.group->setParent(body);
	}
	while(left->count()) {
		delete left->takeAt(0);
	}
	while(right->count()) {
		delete right->takeAt(0);
	}
	twoColumns = two;
	bool leftStretch = false, rightStretch = false;
	for(const auto& item: placed) {
		const bool toRight = two && item.column == Right;
		auto* column = toRight ? right : left;
		column->addWidget(item.group, item.stretch ? 1 : 0);
		item.group->show();
		(toRight ? rightStretch : leftStretch) |= item.stretch;
	}
	if(!leftStretch) left->addStretch(1);
	if(!rightStretch) right->addStretch(1);
}

void ExperimentalTab::resizeEvent(QResizeEvent* event) {
	QWidget::resizeEvent(event);
	if(!built) {
		return;
	}
	const bool two = scroll->viewport()->width() >= 2 * minColumnWidth * (logicalDpiX() / 96.0);
	if(two != twoColumns) {
		arrange();
	}
}

}
