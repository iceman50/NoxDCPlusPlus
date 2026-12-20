/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// One cell of the status bar, as the Windows status bar has them: a 16 pixel icon and a text, which tell when they are
// clicked, clicked with the right button, or double clicked.

#pragma once

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QWidget>

namespace nox {

class StatusCell : public QWidget {
	Q_OBJECT

public:
	explicit StatusCell(QWidget* parent = nullptr) : QWidget(parent), iconLabel(new QLabel(this)), textLabel(new QLabel(this)) {
		auto* layout = new QHBoxLayout(this);
		layout->setContentsMargins(4, 0, 4, 0);
		layout->setSpacing(4);
		iconLabel->setFixedSize(16, 16);
		iconLabel->hide();
		layout->addWidget(iconLabel);
		layout->addWidget(textLabel);
	}

	/** The icon (16 pixels); a null icon hides the place of the icon. */
	void setIcon(const QIcon& icon) {
		iconLabel->setPixmap(icon.isNull() ? QPixmap() : icon.pixmap(16, 16));
		iconLabel->setVisible(!icon.isNull());
	}

	void setText(const QString& text) {
		if(textLabel->text() != text) {
			textLabel->setText(text);
		}
	}

	QString text() const { return textLabel->text(); }

	/** The cell is at least as wide as this text, so a changing number does not move the cells next to it. */
	void reserve(const QString& sample) {
		textLabel->setMinimumWidth(textLabel->fontMetrics().horizontalAdvance(sample));
	}

	bool hasIcon() const { return !iconLabel->pixmap().isNull(); }
	QLabel* icon() const { return iconLabel; }
	QLabel* label() const { return textLabel; }

Q_SIGNALS:
	/** A click with the left button; `globalPosition` is where a menu goes. */
	void clicked(const QPoint& globalPosition);
	void rightClicked(const QPoint& globalPosition);
	void doubleClicked();

protected:
	void mouseDoubleClickEvent(QMouseEvent* event) override {
		if(event->button() == Qt::LeftButton) {
			Q_EMIT doubleClicked();
		}
		QWidget::mouseDoubleClickEvent(event);
	}

	void mouseReleaseEvent(QMouseEvent* event) override {
		if(rect().contains(event->position().toPoint())) {
			if(event->button() == Qt::LeftButton) {
				Q_EMIT clicked(event->globalPosition().toPoint());
			} else if(event->button() == Qt::RightButton) {
				Q_EMIT rightClicked(event->globalPosition().toPoint());
			}
		}
		QWidget::mouseReleaseEvent(event);
	}

private:
	QLabel* iconLabel;
	QLabel* textLabel;
};

} // namespace nox
