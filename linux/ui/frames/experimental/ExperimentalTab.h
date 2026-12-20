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

// A tab of the Experimental window: groups of options in two columns that use the whole width (one column when it is
// narrow), scrolled when they do not fit. Its fields change the settings as they are edited (LiveSettings), and the
// window shows the help of the one that has the focus.

#pragma once

#include <QList>
#include <QString>
#include <QWidget>

class QCheckBox;
class QGridLayout;
class QGroupBox;
class QLabel;
class QScrollArea;
class QSpinBox;
class QVBoxLayout;

namespace nox {

class LiveSettings;

class ExperimentalTab : public QWidget {
	Q_OBJECT

public:
	enum Column { Left, Right };

	ExperimentalTab(const QString& title, LiveSettings& live, QWidget* parent = nullptr);

	QString title() const { return tabTitle; }

	/** Show again what may have changed elsewhere: settings not bound to LiveSettings, lists and statuses. Only called once
	 * the tab is built. */
	virtual void refresh() { }

	/** Apply an edit that still waits for its typing pause, as the window closes. Only called once the tab is built. */
	virtual void commit() { }

	/** Create the tab's controls if they do not exist yet: a tab does that when it is first shown, so the window opens with
	 * only the tab in front built. */
	void ensureBuilt();
	bool isBuilt() const { return built; }

	/** The widest a number field of a count can be made to count. */
	static constexpr int noLimit = 0x7fffffff;

Q_SIGNALS:
	/** The controls were just created (so the window can watch them for the help). */
	void builtNow();

protected:
	LiveSettings& live;

	/** Create the controls; see ensureBuilt. */
	virtual void build() = 0;

	/** A group in a column. A stretching group takes the height its column has left. */
	QGroupBox* addGroup(Column column, const QString& title, const char* helpId = nullptr, bool stretch = false);
	/** The rows of a group (label, field, unit) are in a grid; the next free row. */
	static QGridLayout* groupGrid(QGroupBox* group);
	static int nextRow(QGroupBox* group);

	QCheckBox* addCheck(QGroupBox* group, const QString& text, int setting, const char* helpId = nullptr);
	/** A labelled number field with a unit; see LiveSettings::addInt. */
	QSpinBox* addInt(QGroupBox* group, const QString& text, int setting, const char* helpId, const QString& unit, int minimum,
		int maximum, int multiplier = 1);
	/** A line of text across the group. */
	QLabel* addNote(QGroupBox* group, const QString& text, const char* helpId = nullptr);

	void resizeEvent(QResizeEvent* event) override;

private:
	struct Placed {
		QGroupBox* group;
		Column column;
		bool stretch;
	};

	void arrange();

	QString tabTitle;
	bool built = false;
	QScrollArea* scroll;
	QWidget* body;
	QVBoxLayout* left;
	QVBoxLayout* right;
	QList<Placed> placed;
	bool twoColumns = true;
};

}
