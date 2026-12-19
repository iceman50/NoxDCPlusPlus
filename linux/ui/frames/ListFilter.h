/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The filter of the lists that have one (public hubs, the queue, search results, ...): a text, the column it applies
// to (or any), and how it is matched; for the columns that are numbers also a comparison (win32/components/ListFilter).

#pragma once

#include "Core.h"

#include <QVector>
#include <QWidget>

#include <dcpp/util/text/StringMatch.h>

#include <functional>

class QComboBox;
class QLineEdit;

namespace nox {

class ListFilter : public QWidget {
	Q_OBJECT

public:
	/** `columns` are the headers of the columns the filter can look at; `numerical` tells which of them are numbers. */
	ListFilter(const QStringList& columns, const QVector<bool>& numerical, QWidget* parent = nullptr);

	struct Preparation {
		int column = 0;
		int method = 0;
		double size = 0;
	};

	bool isEmpty() const;
	/** Call once before matching a lot of rows. */
	Preparation prepare();
	/** Whether a row passes. `text(column)` is the text of a column: for a numerical column the number itself, in
	the units the column counts (bytes, not "1.5 GiB"). */
	bool match(const Preparation& preparation, const std::function<QString (int column)>& text) const;

	QLineEdit* textBox() const { return edit; }
	void clear();

Q_SIGNALS:
	void changed();

private:
	void columnChanged();
	double prepareSize() const;

	int columnCount;
	QVector<bool> numerical;
	QLineEdit* edit;
	QComboBox *column, *method;
	mutable dcpp::StringMatch matcher;
};

} // namespace nox
