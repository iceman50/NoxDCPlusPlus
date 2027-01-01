/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a window keeps of its table between runs, in the format the older Windows program writes it (a comma separated
// list of column numbers in the order shown, and of widths), so that a profile means the same in both.

#pragma once

#include <QString>

#include <dcpp/settings/SettingsManager.h>

class QHeaderView;
class QSplitter;
class QTableView;
class QTreeView;

namespace nox {

/** The header of a list, as the older Windows program has it: the columns can be moved, their names are at the left (a model can
say otherwise for a column of numbers), and a name that has no room ends with an ellipsis. */
void setUpHeader(QHeaderView* header);

/** Puts the columns in the order, and gives them the widths, that the settings hold; an empty or short string
leaves the rest as it is. */
void restoreColumns(QHeaderView* header, const QString& order, const QString& widths);
/** The columns in the order shown, as numbers. */
QString columnOrder(const QHeaderView* header);
/** The widths of the columns by number. */
QString columnWidths(const QHeaderView* header);

/** Sorts a view by what a "sort" setting says: the column when it is ascending, -column - 2 when it is
descending, -1 for none (TableLayout::tableSortSetting in the older Windows program). */
int tableSortSetting(int column, bool ascending);
void restoreSort(QTreeView* view, int setting);
int sortSetting(const QTreeView* view);
void restoreSort(QTableView* view, int setting);
int sortSetting(const QTableView* view);

/** Puts a splitter with two sides where the setting says, which is the share of the first side, and keeps the setting when the user
moves the splitter. Both sides keep their share when the window changes. (A splitter with stretch factors gives all that changes to one
side, so its first sizes would be taken for pixels.) To be called when both sides are in it. */
void keepSplitter(QSplitter* splitter, dcpp::SettingsManager::FloatSetting setting, double lowest, double highest);

} // namespace nox
