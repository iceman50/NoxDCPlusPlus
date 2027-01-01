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

#include "TableState.h"

#include <QHeaderView>
#include <QSplitter>
#include <QStringList>
#include <QTableView>
#include <QTreeView>

#include <algorithm>

namespace nox {

void setUpHeader(QHeaderView* header) {
	header->setSectionsMovable(true);
	header->setHighlightSections(false);
	header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	header->setTextElideMode(Qt::ElideRight);
}

void restoreColumns(QHeaderView* header, const QString& order, const QString& widths) {
	setUpHeader(header);
	const int count = header->count();
	const auto widthList = widths.split(QLatin1Char(','), Qt::SkipEmptyParts);
	for(int i = 0; i < widthList.size() && i < count; ++i) {
		bool ok = false;
		const int width = widthList[i].toInt(&ok);
		if(ok && width > 0) {
			header->resizeSection(i, width);
		}
	}
	const auto orderList = order.split(QLatin1Char(','), Qt::SkipEmptyParts);
	if(orderList.size() != count) {
		return;
	}
	// Every column must be named once, or the order is not one.
	QVector<bool> seen(count, false);
	QVector<int> columns;
	for(const auto& text : orderList) {
		bool ok = false;
		const int column = text.toInt(&ok);
		if(!ok || column < 0 || column >= count || seen[column]) {
			return;
		}
		seen[column] = true;
		columns.push_back(column);
	}
	for(int visual = 0; visual < columns.size(); ++visual) {
		header->moveSection(header->visualIndex(columns[visual]), visual);
	}
}

QString columnOrder(const QHeaderView* header) {
	QStringList list;
	for(int visual = 0; visual < header->count(); ++visual) {
		list << QString::number(header->logicalIndex(visual));
	}
	return list.join(QLatin1Char(','));
}

QString columnWidths(const QHeaderView* header) {
	QStringList list;
	for(int column = 0; column < header->count(); ++column) {
		list << QString::number(header->sectionSize(column));
	}
	return list.join(QLatin1Char(','));
}

int tableSortSetting(int column, bool ascending) {
	return ascending || column == -1 ? column : -column - 2;
}

namespace {

/** (-2 is the first column from the top down, -3 the second, and so on. What stands for no column is left alone.) */
template<typename View>
void restoreSort(View* view, const QHeaderView* header, int setting) {
	const bool descending = setting < -1;
	const int column = descending ? -(setting + 2) : setting;
	if(column >= 0 && column < header->count()) {
		view->sortByColumn(column, descending ? Qt::DescendingOrder : Qt::AscendingOrder);
	}
}

}

void restoreSort(QTreeView* view, int setting) {
	restoreSort(view, view->header(), setting);
}

int sortSetting(const QTreeView* view) {
	const auto* header = view->header();
	if(!header->isSortIndicatorShown() || header->sortIndicatorSection() < 0) {
		return -1;
	}
	const int column = header->sortIndicatorSection();
	return header->sortIndicatorOrder() == Qt::AscendingOrder ? column : -column - 2;
}

void restoreSort(QTableView* view, int setting) {
	restoreSort(view, view->horizontalHeader(), setting);
}

int sortSetting(const QTableView* view) {
	const auto* header = view->horizontalHeader();
	if(!header->isSortIndicatorShown() || header->sortIndicatorSection() < 0) {
		return -1;
	}
	const int column = header->sortIndicatorSection();
	return header->sortIndicatorOrder() == Qt::AscendingOrder ? column : -column - 2;
}

void keepSplitter(QSplitter* splitter, dcpp::SettingsManager::FloatSetting setting, double lowest, double highest) {
	splitter->setChildrenCollapsible(false);
	const double share = std::clamp(static_cast<double>(dcpp::SettingsManager::getInstance()->get(setting)), lowest, highest);
	// (More than a window is wide, so that the least width of a side does not change the share before the window has its size.)
	splitter->setSizes({ static_cast<int>(share * 100000), static_cast<int>((1 - share) * 100000) });
	QObject::connect(splitter, &QSplitter::splitterMoved, splitter, [splitter, setting] {
		const auto sizes = splitter->sizes();
		if(sizes.size() == 2 && sizes[0] > 0 && sizes[1] > 0) {
			dcpp::SettingsManager::getInstance()->set(setting, static_cast<float>(sizes[0]) / static_cast<float>(sizes[0] + sizes[1]));
		}
	});
}

} // namespace nox
