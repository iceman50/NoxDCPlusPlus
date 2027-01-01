/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ADLSearchFrame.h"

#include "ADLSProperties.h"
#include "Convert.h"
#include "Core.h"
#include "MenuTitle.h"
#include "TableState.h"
#include "settings/HelpViewer.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <algorithm>

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <dcpp/core/version.h>
#include <dcpp/modules/ADLSearch.h>
#include <dcpp/settings/SettingsManager.h>

namespace nox {

const char* const ADLSearchFrame::id = "ADLSearch";

ADLSearchFrame::ADLSearchFrame(QWidget* parent) : Frame(QString::fromLatin1(id), parent) {
	setTitle(tr("Automatic Directory Listing Search"));
	setIcon(resIcon("ADLSearch"));
	setHelpId("IDH_ADL_SEARCH");

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	layout->setSpacing(4);
	items = new QTreeWidget(this);
	items->setAccessibleName(tr("Automatic Directory Listing Search"));
	items->setObjectName(QStringLiteral("adlSearches"));
	items->setColumnCount(ColumnCount);
	items->setHeaderLabels({ tr("Enabled / Search String"), tr("Regular Expression"), tr("Source Type"), tr("Destination Directory"), tr("Min Size"), tr("Max Size") });
	items->setRootIsDecorated(false);
	items->setUniformRowHeights(true);
	items->setSelectionMode(QAbstractItemView::ExtendedSelection);
	items->setContextMenuPolicy(Qt::CustomContextMenu);
	items->installEventFilter(this);
	items->viewport()->installEventFilter(this);
	const int widths[ColumnCount] = { 200, 100, 100, 100, 100, 100 };
	for(int i = 0; i < ColumnCount; ++i) {
		items->header()->resizeSection(i, widths[i]);
	}
	auto* settings = dcpp::SettingsManager::getInstance();
	restoreColumns(items->header(), qs(settings->get(dcpp::SettingsManager::ADLSEARCHFRAME_ORDER)), qs(settings->get(dcpp::SettingsManager::ADLSEARCHFRAME_WIDTHS)));
	setHelp(items, "IDH_ADL_SEARCH");
	layout->addWidget(items, 1);

	auto* row = new QHBoxLayout;
	const auto makeButton = [this, row](const QString& text, const char* name, const char* help, auto slot) {
		auto* button = new QPushButton(text, this);
		button->setObjectName(QString::fromLatin1(name));
		setHelp(button, help);
		connect(button, &QPushButton::clicked, this, slot);
		row->addWidget(button);
		return button;
	};
	makeButton(tr("&New..."), "new", "IDH_ADLS_NEW", [this] { add(); });
	makeButton(tr("&Properties"), "properties", "IDH_ADLS_PROPERTIES", [this] { properties(); });
	makeButton(tr("Move &Up"), "up", "IDH_ADLS_MOVE_UP", [this] { move(true); });
	makeButton(tr("Move &Down"), "down", "IDH_ADLS_MOVE_DOWN", [this] { move(false); });
	makeButton(tr("&Remove"), "remove", "IDH_ADLS_REMOVE", [this] { removeSelected(); });
	makeButton(tr("Help"), "help", "IDH_ADL_SEARCH", [this] { showHelp(this, QStringLiteral("IDH_ADL_SEARCH")); });
	row->addStretch(1);
	layout->addLayout(row);

	fill();
	connect(items, &QTreeWidget::customContextMenuRequested, this, &ADLSearchFrame::contextMenu);
	// The check box in front of a search turns it on and off.
	connect(items, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int column) {
		if(column != Active) {
			return;
		}
		auto& collection = dcpp::ADLSearchManager::getInstance()->collection;
		const int index = items->indexOfTopLevelItem(item);
		if(index >= 0 && static_cast<size_t>(index) < collection.size()) {
			collection[static_cast<size_t>(index)].isActive = item->checkState(Active) == Qt::Checked;
			dcpp::ADLSearchManager::getInstance()->save();
		}
	});
}

ADLSearchFrame::~ADLSearchFrame() {
	dcpp::ADLSearchManager::getInstance()->save();
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::ADLSEARCHFRAME_ORDER, ss(columnOrder(items->header())));
	settings->set(dcpp::SettingsManager::ADLSEARCHFRAME_WIDTHS, ss(columnWidths(items->header())));
}

QPushButton* ADLSearchFrame::button(const QString& name) const {
	return findChild<QPushButton*>(name);
}

void ADLSearchFrame::fill() {
	const QSignalBlocker blocker(items);
	items->clear();
	for(auto& search : dcpp::ADLSearchManager::getInstance()->collection) {
		const auto size = [&search](int64_t value) {
			return value >= 0 ? QString::number(value) + QLatin1Char(' ') + qs(search.SizeTypeToString(search.typeFileSize)) : QString();
		};
		auto* item = new QTreeWidgetItem(items);
		item->setText(Active, qs(search.searchString));
		item->setCheckState(Active, search.isActive ? Qt::Checked : Qt::Unchecked);
		item->setText(Regex, search.isRegEx() ? tr("Yes") : tr("No"));
		item->setText(SourceType, qs(search.SourceTypeToString(search.sourceType)));
		item->setText(DestDir, qs(search.destDir));
		item->setText(MinSize, size(search.minFileSize));
		item->setText(MaxSize, size(search.maxFileSize));
		item->setTextAlignment(MinSize, Qt::AlignRight | Qt::AlignVCenter);
		item->setTextAlignment(MaxSize, Qt::AlignRight | Qt::AlignVCenter);
	}
}

QVector<int> ADLSearchFrame::selectedRows() const {
	QVector<int> rows;
	for(auto* item : items->selectedItems()) {
		rows.push_back(items->indexOfTopLevelItem(item));
	}
	std::sort(rows.begin(), rows.end());
	return rows;
}

void ADLSearchFrame::selectRows(const QVector<int>& rows) {
	items->clearSelection();
	for(const int row : rows) {
		if(auto* item = items->topLevelItem(row)) {
			item->setSelected(true);
			items->scrollToItem(item);
		}
	}
}

void ADLSearchFrame::add() {
	dcpp::ADLSearch search;
	ADLSProperties dialog(this, search);
	if(dialog.exec() != QDialog::Accepted) {
		return;
	}
	auto& collection = dcpp::ADLSearchManager::getInstance()->collection;
	int index;
	// At the end, or just before the one that is selected.
	if(selectedRows().size() == 1) {
		index = selectedRows().front();
		collection.insert(collection.begin() + index, search);
	} else {
		index = static_cast<int>(collection.size());
		collection.push_back(search);
	}
	dcpp::ADLSearchManager::getInstance()->save();
	fill();
	selectRows({ index });
}

void ADLSearchFrame::properties() {
	auto& collection = dcpp::ADLSearchManager::getInstance()->collection;
	const auto rows = selectedRows();
	bool changed = false;
	for(const int row : rows) {
		if(row < 0 || static_cast<size_t>(row) >= collection.size()) {
			continue;
		}
		dcpp::ADLSearch search = collection[static_cast<size_t>(row)];
		ADLSProperties dialog(this, search);
		if(dialog.exec() == QDialog::Accepted) {
			collection[static_cast<size_t>(row)] = search;
			changed = true;
		}
	}
	if(changed) {
		dcpp::ADLSearchManager::getInstance()->save();
		fill();
		selectRows(rows);
	}
}

void ADLSearchFrame::move(bool up) {
	auto& collection = dcpp::ADLSearchManager::getInstance()->collection;
	auto rows = selectedRows();
	if(!up) {
		std::reverse(rows.begin(), rows.end());
	}
	QVector<int> now;
	bool changed = false;
	for(const int row : rows) {
		const int target = up ? row - 1 : row + 1;
		if(target >= 0 && static_cast<size_t>(target) < collection.size()) {
			std::swap(collection[static_cast<size_t>(row)], collection[static_cast<size_t>(target)]);
			now.push_back(target);
			changed = true;
		} else {
			now.push_back(row);
		}
	}
	if(changed) {
		dcpp::ADLSearchManager::getInstance()->save();
		fill();
		selectRows(now);
	}
}

void ADLSearchFrame::removeSelected() {
	const auto rows = selectedRows();
	if(rows.isEmpty()) {
		return;
	}
	if(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CONFIRM_ADLS_REMOVAL) &&
		QMessageBox::question(this, QStringLiteral(APPNAME), tr("Really remove?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
	{
		return;
	}
	auto& collection = dcpp::ADLSearchManager::getInstance()->collection;
	for(auto row = rows.crbegin(); row != rows.crend(); ++row) {
		if(*row >= 0 && static_cast<size_t>(*row) < collection.size()) {
			collection.erase(collection.begin() + *row);
		}
	}
	dcpp::ADLSearchManager::getInstance()->save();
	fill();
}

bool ADLSearchFrame::eventFilter(QObject* watched, QEvent* event) {
	if(watched == items && event->type() == QEvent::KeyPress) {
		switch(static_cast<QKeyEvent*>(event)->key()) {
		case Qt::Key_Insert:
			add();
			return true;
		case Qt::Key_Delete:
			removeSelected();
			return true;
		case Qt::Key_Return:
		case Qt::Key_Enter:
			properties();
			return true;
		}
	} else if(watched == items->viewport() && event->type() == QEvent::MouseButtonDblClick) {
		// A double click on a search changes it; on nothing, it makes a new one.
		if(items->itemAt(static_cast<QMouseEvent*>(event)->position().toPoint())) {
			properties();
		} else {
			add();
		}
		return true;
	}
	return Frame::eventFilter(watched, event);
}

void ADLSearchFrame::contextMenu(const QPoint& at) {
	const int count = selectedRows().size();
	QMenu menu(this);
	setMenuTitle(&menu, icon(), count == 0 ? title() : count == 1 ? items->selectedItems().front()->text(Active) : tr("%1 items").arg(count));
	menu.addAction(tr("&New..."), this, [this] { add(); });
	menu.addAction(tr("&Properties"), this, [this] { properties(); })->setEnabled(count > 0);
	menu.addAction(tr("&Remove"), this, [this] { removeSelected(); })->setEnabled(count > 0);
	addCopyMenu(&menu, items);
	menu.exec(items->viewport()->mapToGlobal(at));
}

} // namespace nox
