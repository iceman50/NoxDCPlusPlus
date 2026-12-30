/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// A picture of a widget to look at single pixels of.

#pragma once

#include <QImage>
#include <QRegion>
#include <QWidget>

namespace nox {

/** The widget as it is drawn on a screen with a scale of 100 %: a pixel at x, y is the one at x, y of the widget, whatever the
 * scale of this screen is. (QWidget::grab() has more pixels than the widget has units where the scale is larger.) */
inline QImage pictureOf(QWidget* widget) {
	QImage picture(widget->size(), QImage::Format_ARGB32_Premultiplied);
	picture.fill(Qt::transparent);
	widget->render(&picture, QPoint(), QRegion(), QWidget::DrawWindowBackground | QWidget::DrawChildren | QWidget::IgnoreMask);
	return picture;
}

} // namespace nox
