/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// How the tabs show that something happened in a window that is not in front (the "Tabs" settings, Bold ...): the
// caption of a marked tab, like that of the selected one, is in bold, and the tab has a tint of the highlight color
// (the Windows program's tab control). A tab is marked by its data, so that it stays marked when the tab is moved.

#pragma once

#include <QProxyStyle>

class QTabBar;

namespace nox {

class MarkedTabStyle : public QProxyStyle {
public:
	MarkedTabStyle() = default;

	/** Puts the style on the tab bar (which deletes it with itself). */
	static void install(QTabBar* bar);
	static bool isMarked(const QTabBar* bar, int index);
	static void setMarked(QTabBar* bar, int index, bool marked);

	void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override;
	QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const override;
};

} // namespace nox
