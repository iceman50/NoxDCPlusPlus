/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The place of a form that can be higher than the room there is: never narrower than the form needs, so that nothing is cut off
// at the side, and scrolled down when it is too low for all of it. With it a window with a long form fits a small screen.

#pragma once

#include <QApplication>
#include <QEvent>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>

#include <algorithm>

namespace nox {

class FormArea : public QScrollArea {
public:
	FormArea(QWidget* form, QWidget* parent) : QScrollArea(parent) {
		setFrameShape(QFrame::NoFrame);
		setWidgetResizable(true);
		setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		// (The Tab key goes from field to field: there is nothing to use in the area itself.)
		setFocusPolicy(Qt::NoFocus);
		setWidget(form);
		// What the focus comes to is brought into sight, also when it comes from outside (Shift+Tab from the buttons below). Not
		// with a click: the form would move away under the pointer.
		followFocus = connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) {
			if(now && widget() && widget()->isAncestorOf(now) && QApplication::mouseButtons() == Qt::NoButton) {
				ensureWidgetVisible(now);
			}
		});
	}

	/** Ends that before any of the widgets goes. */
	~FormArea() override { disconnect(followFocus); }

	/** All of the form (a QScrollArea asks for a part of it only). */
	QSize sizeHint() const override {
		return widget() ? QSize(widget()->sizeHint().width() + barWidth(), widget()->sizeHint().height()) : QScrollArea::sizeHint();
	}

	QSize minimumSizeHint() const override {
		const auto least = QScrollArea::minimumSizeHint();
		return widget() ? QSize(widget()->minimumSizeHint().width() + barWidth(), least.height()) : least;
	}

protected:
	bool eventFilter(QObject* watched, QEvent* event) override {
		if(watched == widget() && event->type() == QEvent::LayoutRequest) {
			// What the form needs may be more now (a larger font).
			updateGeometry();
		}
		return QScrollArea::eventFilter(watched, event);
	}

private:
	int barWidth() const { return verticalScrollBar()->sizeHint().width(); }

	QMetaObject::Connection followFocus;
};

/** Gives a new dialog the size it asks for: at least this wide, and at most nine tenths of the height of the screen it opens on. */
inline void fitToScreen(QWidget* dialog, int width) {
	const auto* screen = (dialog->parentWidget() ? dialog->parentWidget() : dialog)->screen();
	const auto least = dialog->minimumSizeHint();
	const auto wanted = dialog->sizeHint().expandedTo(least);
	const int room = screen ? screen->availableGeometry().height() * 9 / 10 : wanted.height();
	dialog->resize(std::max(width, wanted.width()), std::max(least.height(), std::min(wanted.height(), room)));
}

} // namespace nox
