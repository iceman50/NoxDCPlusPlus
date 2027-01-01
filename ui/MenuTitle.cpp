/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "MenuTitle.h"

#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QStyle>
#include <QWidget>
#include <QWidgetAction>

namespace nox {

namespace {

const int Margin = 6;

class TitleLine : public QWidget {
public:
	TitleLine(const QIcon& icon, const QString& text) : icon(icon), text(QString(text).replace(QLatin1Char('\n'), QLatin1Char(' '))) {
		setAccessibleName(text);
	}

	QSize sizeHint() const override {
		const QFontMetrics metrics(bold());
		const int side = iconSide();
		// As wide as its text, up to what is still the width of a menu. The icon has its place on both sides, as the text is in the middle.
		const int room = icon.isNull() ? 0 : 2 * (side + Margin);
		const int width = qMin(metrics.horizontalAdvance(text) + metrics.averageCharWidth(), metrics.averageCharWidth() * 44);
		return QSize(width + room + 2 * Margin, qMax(metrics.height(), icon.isNull() ? 0 : side) + Margin);
	}
	QSize minimumSizeHint() const override { return sizeHint(); }

protected:
	void paintEvent(QPaintEvent*) override {
		QPainter painter(this);
		// The line is disabled, so that the keys pass it by, but it does not look so.
		const auto ink = palette().color(QPalette::Active, QPalette::WindowText);
		auto band = ink;
		band.setAlphaF(0.08f);
		painter.fillRect(rect(), band);
		QRect area = rect().adjusted(Margin, 0, -Margin, 0);
		if(!icon.isNull()) {
			const int side = iconSide();
			icon.paint(&painter, QStyle::visualRect(layoutDirection(), rect(), QRect(Margin, (height() - side) / 2, side, side)));
			area.adjust(side + Margin, 0, -(side + Margin), 0);
		}
		painter.setFont(bold());
		painter.setPen(ink);
		const QFontMetrics metrics(painter.font());
		// The end of the name of a file says what it is, so a long title loses its middle.
		painter.drawText(area, Qt::AlignCenter | Qt::TextSingleLine, metrics.elidedText(text, Qt::ElideMiddle, area.width()));
	}

private:
	QFont bold() const {
		auto result = font();
		result.setBold(true);
		return result;
	}
	int iconSide() const { return style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, this); }

	const QIcon icon;
	const QString text;
};

} // unnamed namespace

QAction* setMenuTitle(QMenu* menu, const QIcon& icon, const QString& text) {
	auto* action = new QWidgetAction(menu);
	action->setObjectName(QStringLiteral("menuTitle"));
	action->setIcon(icon);
	action->setText(QString(text).replace(QLatin1Char('&'), QStringLiteral("&&")));
	action->setEnabled(false);
	action->setDefaultWidget(new TitleLine(icon, text));
	menu->insertAction(menu->actions().value(0), action);
	return action;
}

} // namespace nox
