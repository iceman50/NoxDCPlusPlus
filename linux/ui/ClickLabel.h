/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// A label that tells when it is clicked (the cells of the status bar that have a menu).

#pragma once

#include <QLabel>
#include <QMouseEvent>

namespace nox {

class ClickLabel : public QLabel {
	Q_OBJECT

public:
	explicit ClickLabel(QWidget* parent = nullptr) : QLabel(parent) { setCursor(Qt::PointingHandCursor); }

Q_SIGNALS:
	/** A click; `globalPosition` is where the menu goes. */
	void clicked(const QPoint& globalPosition);
	void doubleClicked();

protected:
	void mouseDoubleClickEvent(QMouseEvent* event) override {
		Q_EMIT doubleClicked();
		QLabel::mouseDoubleClickEvent(event);
	}

	void mouseReleaseEvent(QMouseEvent* event) override {
		if(rect().contains(event->position().toPoint())) {
			Q_EMIT clicked(event->globalPosition().toPoint());
		}
		QLabel::mouseReleaseEvent(event);
	}
};

} // namespace nox
