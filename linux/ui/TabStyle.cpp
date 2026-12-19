/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TabStyle.h"

#include <algorithm>

#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QPainter>
#include <QStyleOptionTab>
#include <QTabBar>

namespace nox {

void MarkedTabStyle::install(QTabBar* bar) {
	auto* style = new MarkedTabStyle;
	style->setParent(bar);
	bar->setStyle(style);
}

bool MarkedTabStyle::isMarked(const QTabBar* bar, int index) {
	return index >= 0 && index < bar->count() && bar->tabData(index).toBool();
}

void MarkedTabStyle::setMarked(QTabBar* bar, int index, bool marked) {
	if(index >= 0 && index < bar->count() && bar->tabData(index).toBool() != marked) {
		bar->setTabData(index, marked);
		bar->update();
	}
}

void MarkedTabStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const {
	const auto* bar = qobject_cast<const QTabBar*>(widget);
	const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option);
	if(bar && tab && (element == CE_TabBarTabShape || element == CE_TabBarTabLabel)) {
		const bool marked = isMarked(bar, bar->tabAt(tab->rect.center()));
		if(element == CE_TabBarTabShape) {
			QProxyStyle::drawControl(element, option, painter, widget);
			if(marked) {
				painter->save();
				auto tint = tab->palette.color(QPalette::Highlight);
				tint.setAlpha(55);
				painter->fillRect(tab->rect.adjusted(1, 1, -1, 0), tint);
				painter->restore();
			}
			return;
		}
		if(marked || (tab->state & State_Selected)) {
			painter->save();
			auto font = painter->font();
			font.setBold(true);
			painter->setFont(font);
			QProxyStyle::drawControl(element, option, painter, widget);
			painter->restore();
			return;
		}
	}
	QProxyStyle::drawControl(element, option, painter, widget);
}

QSize MarkedTabStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const {
	auto result = QProxyStyle::sizeFromContents(type, option, size, widget);
	if(type == CT_TabBarTab) {
		if(const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option)) {
			// Room for the caption in bold, whichever tab is in front or marked.
			auto font = widget ? widget->font() : QGuiApplication::font();
			font.setBold(true);
			const int more = QFontMetrics(font).horizontalAdvance(tab->text) - tab->fontMetrics.horizontalAdvance(tab->text);
			result.rwidth() += std::max(0, more);
		}
	}
	return result;
}

} // namespace nox
