/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The automatic directory listing search (win32/frames/adl_search/ADLSearchFrame): the searches that run on every file
// list that is opened, in the order they are tried.

#pragma once

#include "Frame.h"

class QPushButton;
class QTreeWidget;

namespace nox {

class ADLSearchFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;
	enum Column { Active, Regex, SourceType, DestDir, MinSize, MaxSize, ColumnCount };

	explicit ADLSearchFrame(QWidget* parent = nullptr);
	~ADLSearchFrame() override;

	QTreeWidget* list() const { return items; }
	/** The things the buttons do. */
	void add();
	void properties();
	void move(bool up);
	void removeSelected();
	QPushButton* button(const QString& name) const;

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void fill();
	QVector<int> selectedRows() const;
	void selectRows(const QVector<int>& rows);
	void contextMenu(const QPoint& at);

	QTreeWidget* items;
};

} // namespace nox
