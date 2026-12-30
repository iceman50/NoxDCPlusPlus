/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <QPainter>
#include <QTreeWidget>

namespace nox {

/** A list that says why it is empty, or what to do about it, while it has no rows. */
class EmptyTextTree : public QTreeWidget {
public:
	explicit EmptyTextTree(QWidget* parent) : QTreeWidget(parent) { }

	void setEmptyText(const QString& text) {
		emptyText = text;
		viewport()->update();
	}
	/** What it shows now instead of rows; empty when it has some. */
	QString shownText() const { return topLevelItemCount() == 0 ? emptyText : QString(); }

protected:
	void paintEvent(QPaintEvent* event) override {
		QTreeWidget::paintEvent(event);
		if(const auto text = shownText(); !text.isEmpty()) {
			QPainter painter(viewport());
			painter.setPen(palette().color(QPalette::Disabled, QPalette::Text));
			painter.drawText(viewport()->rect().adjusted(8, 8, -8, -8), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text);
		}
	}

private:
	QString emptyText;
};

} // namespace nox
