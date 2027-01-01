/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "PlainText.h"

#include <algorithm>

#include <QAbstractItemDelegate>
#include <QAbstractItemView>
#include <QApplication>
#include <QHelpEvent>
#include <QLabel>
#include <QMessageBox>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTextDocument>
#include <QToolTip>

namespace nox {

namespace {

const int LongestLine = 100;

class TextWatch : public QObject {
public:
	using QObject::QObject;

	bool eventFilter(QObject* watched, QEvent* event) override {
		if(event->type() == QEvent::Polish) {
			if(auto* box = qobject_cast<QMessageBox*>(watched)) {
				box->setTextFormat(Qt::PlainText);
			} else if(auto* label = qobject_cast<QLabel*>(watched); label && label->textFormat() == Qt::AutoText && !label->inherits("QTipLabel")) {
				// (The window in which Qt shows the tool tips is a label too: as plain text it would show the HTML of each of them, also of
				// those that plain() made.)
				label->setTextFormat(Qt::PlainText);
			}
		} else if(event->type() == QEvent::ToolTip) {
			auto* view = qobject_cast<QAbstractItemView*>(watched->parent());
			return view && view->viewport() == watched && showTip(view, static_cast<QHelpEvent*>(event));
		}
		return false;
	}

private:
	static bool showTip(QAbstractItemView* view, const QHelpEvent* event) {
		const auto index = view->indexAt(event->pos());
		if(!index.isValid()) {
			return false;
		}
		auto text = index.data(Qt::ToolTipRole).toString();
		if(text.isEmpty() && isCut(view, index)) {
			text = index.data(Qt::DisplayRole).toString();
		}
		if(text.isEmpty()) {
			return false;
		}
		QToolTip::showText(event->globalPos(), plain(text), view->viewport(), view->visualRect(index));
		return true;
	}

	/** The cell is narrower than what it shows, or a part of it is out of sight. */
	static bool isCut(const QAbstractItemView* view, const QModelIndex& index) {
		const auto* delegate = view->itemDelegateForIndex(index);
		if(!delegate) {
			return false;
		}
		QStyleOptionViewItem option;
		option.initFrom(view);
		option.widget = view;
		option.font = view->font();
		const int side = view->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, view);
		option.decorationSize = view->iconSize().isValid() ? view->iconSize() : QSize(side, side);
		return delegate->sizeHint(option, index).width() > view->visualRect(index).intersected(view->viewport()->rect()).width();
	}
};

} // namespace

QString plain(const QString& text) {
	const auto lines = QStringView(text).split(QLatin1Char('\n'));
	const bool tooLong = std::any_of(lines.begin(), lines.end(), [](QStringView line) { return line.size() > LongestLine; });
	return tooLong || Qt::mightBeRichText(text) ? Qt::convertFromPlainText(text, Qt::WhiteSpaceNormal) : text;
}

void watchTexts() {
	qApp->installEventFilter(new TextWatch(qApp));
}

} // namespace nox
