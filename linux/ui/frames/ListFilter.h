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
//
// Folded, it is only the text, with room for other controls next to it; the choices of the column and the method are in a
// row above it that is there while the filter is used, as the user list of a hub has them in the Windows program.

#pragma once

#include "Core.h"

#include <QVector>
#include <QWidget>

#include <dcpp/util/text/StringMatch.h>

#include <functional>

class QAction;
class QComboBox;
class QHBoxLayout;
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

		/** The column is compared as a number, not matched as a text. */
		bool isComparison() const { return method >= dcpp::StringMatch::METHOD_LAST; }
	};

	/** What the empty box says (the list it filters). */
	void setPlaceholder(const QString& text);
	/** Puts the choices of the column and the method in a row above the text, which is there while the text box or one of the
	choices has the focus, and while there is a text. */
	void setFolded();
	/** The row of the text, for the controls next to it (folded). */
	QHBoxLayout* textRow() const { return row; }
	/** The choices of the column and the method are shown. */
	bool optionsShown() const { return !options->isHidden(); }

	bool isEmpty() const;
	/** Call once before matching a lot of rows. */
	Preparation prepare();
	/** Whether a row passes. `text(column)` is the text of a column: for a numerical column the number itself, in
	the units the column counts (bytes, not "1.5 GiB"). */
	bool match(const Preparation& preparation, const std::function<QString (int column)>& text) const;

	QLineEdit* textBox() const { return edit; }
	QComboBox* columnBox() const { return column; }
	QComboBox* methodBox() const { return method; }
	void clear();

Q_SIGNALS:
	void changed();

protected:
	void keyPressEvent(QKeyEvent* event) override;

private:
	void columnChanged();
	double prepareSize() const;
	/** Shows or hides the choices of a folded filter; `focus` is what has the focus now. */
	void updateOptions(QWidget* focus);

	int columnCount;
	QVector<bool> numerical;
	QHBoxLayout* row;
	QLineEdit* edit;
	QAction* magnifier;
	QWidget* options;
	QComboBox *column, *method;
	bool folded = false;
	mutable dcpp::StringMatch matcher;
};

} // namespace nox
