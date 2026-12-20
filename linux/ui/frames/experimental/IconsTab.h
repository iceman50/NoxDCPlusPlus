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

// Application icon packages: each one previewed in its own icons, on a light and a dark background, before it is used
// (win32/frames/experimental/IconsTab).

#pragma once

#include "ExperimentalTab.h"

#include <QStringList>

#include <vector>

class QComboBox;
class QLabel;
class QPushButton;
class QTreeWidget;

namespace nox {

class IconsTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit IconsTab(LiveSettings& live, QWidget* parent = nullptr);
	~IconsTab() override;

	void refresh() override;

	/** The preview sizes, in pixels. */
	static const QList<int>& previewSizes();

	// What the self-test drives.
	QTreeWidget* packageList() const { return list; }
	QPushButton* useButton() const { return use; }
	QLabel* statusLabel() const { return status; }
	QLabel* hoveredLabel() const { return hovered; }
	QComboBox* sizeBox() const { return sizes; }
	QWidget* galleryWidget() const;
	/** The number of icons the preview shows, and the ones that come from the package (not the program). */
	int galleryIconCount() const;
	/** Whether the packages have been read (that waits until the window is idle). */
	bool isFilled() const { return filled; }
	/** The ICON_PACK values of the rows, in order. */
	QStringList choiceSettings() const;
	/** List the packages again, selecting the row with this ICON_PACK value. */
	void fill(const QString& select);
	void selectRow(int row);
	void useSelected();
	/** What the preview draws under the mouse at a point of the gallery ("" when there is nothing). */
	QString iconNameAt(const QPoint& point) const;

protected:
	void build() override;

private:
	struct Choice {
		/** The ICON_PACK value: empty for automatic, "@embedded", or a package path. */
		QString setting;
		QString name;
		QString version;
		QString icons;
		QString scheme;
	};
	class Gallery;

	void addChoice(const Choice& choice);
	int selectedChoice() const;
	/** Mark the package in use and say so below the list. */
	void markInUse();
	void showSelected();
	void browse();

	QTreeWidget* list = nullptr;
	QPushButton* use = nullptr;
	QLabel* status = nullptr;
	QComboBox* sizes = nullptr;
	Gallery* gallery = nullptr;
	QLabel* hovered = nullptr;
	std::vector<Choice> choices;
	bool filled = false;
};

}
