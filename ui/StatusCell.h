/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// One cell of a status bar, as the status bars of the older Windows program have them: a 16 pixel icon and a text, which tell when
// they are clicked, clicked with the right button, or double clicked. A cell is as wide as the widest text it has had, so
// that a number that changes does not move the cells next to it all the time. A screen reader says what the tool tip says,
// because an icon and a number alone do not tell what the number is of.

#pragma once

#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QTextDocumentFragment>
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
		// What hubs and users say of themselves is in some of the cells.
		textLabel->setTextFormat(Qt::PlainText);
		layout->addWidget(textLabel);
	}

	/** The icon (16 pixels). Without one its place goes too, unless `keepPlace` says it is only not shown (a blinking icon). */
	void setIcon(const QIcon& icon, bool keepPlace = false) {
		iconLabel->setPixmap(icon.isNull() ? QPixmap() : icon.pixmap(QSize(16, 16), devicePixelRatioF()));
		iconLabel->setVisible(!icon.isNull() || keepPlace);
		update();
		updateShown();
	}

	/** The text. The cell grows with it, and gets narrower only with `fit`, which gives it the width of this text. */
	void setText(const QString& text, bool fit = false) {
		if(textLabel->text() != text) {
			textLabel->setText(text);
		}
		const int needed = text.isEmpty() ? 0 : textLabel->fontMetrics().horizontalAdvance(text) + 1;
		if(fit || needed > widest) {
			widest = needed;
			textLabel->setMinimumWidth(widest);
		}
		textLabel->setVisible(widest > 0);
		updateShown();
		updateName();
	}

	QString text() const { return textLabel->text(); }

	/** A line at the left edge, between this cell and the one before it. */
	void setSeparator(bool on) {
		separator = on;
		layout()->setContentsMargins(on ? 6 : 4, 0, 4, 0);
		update();
	}

	/** The cell is there only while it has an icon or a text. */
	void setHiddenWhenEmpty(bool on) {
		hiddenWhenEmpty = on;
		updateShown();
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
	bool event(QEvent* event) override {
		if(event->type() == QEvent::ToolTipChange) {
			updateName();
		}
		return QWidget::event(event);
	}

	void paintEvent(QPaintEvent* event) override {
		QWidget::paintEvent(event);
		if(separator) {
			QPainter painter(this);
			painter.setPen(palette().color(QPalette::Mid));
			const int at = layoutDirection() == Qt::RightToLeft ? width() - 1 : 0;
			painter.drawLine(at, 2, at, height() - 3);
		}
	}

	void changeEvent(QEvent* event) override {
		QWidget::changeEvent(event);
		if(event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
			setText(textLabel->text(), true);
		}
	}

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
	void updateName() {
		const auto tip = toolTip();
		const auto name = tip.isEmpty() ? text() : Qt::mightBeRichText(tip) ? QTextDocumentFragment::fromHtml(tip).toPlainText() : tip;
		if(accessibleName() != name) {
			setAccessibleName(name);
		}
	}

	void updateShown() {
		if(hiddenWhenEmpty) {
			setVisible(hasIcon() || !text().isEmpty());
		}
	}

	QLabel* iconLabel;
	QLabel* textLabel;
	int widest = 0;
	bool separator = false;
	bool hiddenWhenEmpty = false;
};

} // namespace nox
