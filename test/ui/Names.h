/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a screen reader has no name for. While the self-test runs, each control that comes up and can be used with the keyboard
// is asked for the name that the program gives to assistive technology: its text, its accessible name or the label beside it.
// And the dialogs that do not fit a small screen: each one that comes up is asked how small it can be made.

#pragma once

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QHeaderView>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QStringList>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>

namespace nox {

class NameWatcher : public QObject {
public:
	NameWatcher() { qApp->installEventFilter(this); }
	~NameWatcher() override { qApp->removeEventFilter(this); }

	/** The controls without a name that came up so far, as "window > class name". */
	QStringList nameless() const {
		auto list = QStringList(found.cbegin(), found.cend());
		list.sort();
		return list;
	}

	/** How many controls were looked at. */
	int looked() const { return count; }

	/** The dialogs that came up and cannot be made small enough for a screen of 1280 x 720 pixels (with the panel of a desktop and
	the title of the window on it, and in a font that is a fourth larger than the one of the test). */
	QStringList tooLarge() const {
		QStringList list;
		for(auto i = dialogs.cbegin(); i != dialogs.cend(); ++i) {
			if(i->width() > 900 || i->height() > 520) {
				list << QStringLiteral("%1 %2x%3").arg(i.key()).arg(i->width()).arg(i->height());
			}
		}
		return list;
	}
	int dialogsLooked() const { return static_cast<int>(dialogs.size()); }

	/** The controls of a window that was there before the watcher. */
	void look(QWidget* window) {
		for(auto* child : window->findChildren<QWidget*>()) {
			if(child->isVisible()) {
				note(child);
			}
		}
	}

protected:
	bool eventFilter(QObject* object, QEvent* event) override {
		if(event->type() == QEvent::Show && object->isWidgetType()) {
			auto* widget = static_cast<QWidget*>(object);
			note(widget);
			if(qobject_cast<QDialog*>(widget) && widget->isWindow()) {
				auto& least = dialogs[QString::fromLatin1(widget->metaObject()->className()) + QStringLiteral(" \"") + widget->windowTitle() + QLatin1Char('"')];
				least = least.expandedTo(widget->minimumSizeHint().expandedTo(widget->minimumSize()));
			}
		}
		return false;
	}

private:
	static bool isControl(QWidget* widget) {
		// A control that is a window by itself is one the test made to try something on.
		if(widget->isWindow()) {
			return false;
		}
		// These are not reached with the Tab key, and a screen reader finds them all the same: a toolbar, and a button inside a text box.
		if(qobject_cast<QToolBar*>(widget) || (qobject_cast<QToolButton*>(widget) && qobject_cast<QLineEdit*>(widget->parentWidget()))) {
			return true;
		}
		if(widget->focusPolicy() == Qt::NoFocus) {
			return false;
		}
		if(auto* parent = widget->parentWidget()) {
			// The parts of a combo box, of a box for numbers and of a list are named by the whole.
			if(qobject_cast<QComboBox*>(parent) || qobject_cast<QAbstractSpinBox*>(parent) || qobject_cast<QAbstractItemView*>(parent) ||
				(parent->parentWidget() && qobject_cast<QComboBox*>(parent->parentWidget())))
			{
				return false;
			}
		}
		return qobject_cast<QAbstractButton*>(widget) || qobject_cast<QComboBox*>(widget) || qobject_cast<QLineEdit*>(widget) ||
			qobject_cast<QAbstractSpinBox*>(widget) || qobject_cast<QTextEdit*>(widget) || qobject_cast<QPlainTextEdit*>(widget) ||
			// (An area that scrolls takes the focus unless it is told not to: the Tab key would stop where there is nothing to use.)
			qobject_cast<QScrollArea*>(widget) ||
			(qobject_cast<QAbstractItemView*>(widget) && !qobject_cast<QHeaderView*>(widget)) ||
			(qobject_cast<QAbstractSlider*>(widget) && !qobject_cast<QScrollBar*>(widget));
	}

	static bool isNamed(QWidget* widget) {
		if(!widget->accessibleName().isEmpty()) {
			return true;
		}
		auto* spoken = QAccessible::queryAccessibleInterface(widget);
		if(!spoken) {
			return false;
		}
		// Of a combo box Qt tells what is chosen as the name on Linux, which does not say what is being chosen.
		if(!qobject_cast<QComboBox*>(widget) && !spoken->text(QAccessible::Name).isEmpty()) {
			return true;
		}
		return !spoken->relations(QAccessible::Label).isEmpty();
	}

	void note(QWidget* widget) {
		if(!isControl(widget)) {
			return;
		}
		++count;
		if(isNamed(widget)) {
			return;
		}
		// The nearest class of the program says where it is.
		QString where;
		for(auto* above = widget->parentWidget(); above; above = above->parentWidget()) {
			const auto name = QString::fromLatin1(above->metaObject()->className());
			if(name.startsWith(QStringLiteral("nox::"))) {
				where = name.mid(5);
				break;
			}
			if(above->isWindow()) {
				where = name + QStringLiteral(" \"") + above->windowTitle() + QLatin1Char('"');
			}
		}
		found.insert(where + QStringLiteral(" > ") + QString::fromLatin1(widget->metaObject()->className()) +
			(widget->objectName().isEmpty() ? QString() : QLatin1Char(' ') + widget->objectName()));
	}

	QMap<QString, QSize> dialogs;
	QSet<QString> found;
	int count = 0;
};

} // namespace nox
