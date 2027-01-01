/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "StatusRow.h"

#include "Convert.h"
#include "Core.h"

#include <QHBoxLayout>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QToolTip>

#include <dcpp/util/Util.h>

#include <ctime>

namespace nox {

namespace {
/** How many of the last messages the tool tip lists. */
constexpr qsizetype historySize = 10;
}

ElidedLabel::ElidedLabel(QWidget* parent) : QLabel(parent) {
	setTextFormat(Qt::PlainText);
}

QString ElidedLabel::line() const {
	return text().simplified();
}

QSize ElidedLabel::sizeHint() const {
	const auto margins = contentsMargins();
	return QSize(fontMetrics().horizontalAdvance(line()) + 2 * qMax(0, indent()) + margins.left() + margins.right() + 1,
		fontMetrics().height() + margins.top() + margins.bottom());
}

QSize ElidedLabel::minimumSizeHint() const {
	return QSize(qMin(sizeHint().width(), fontMetrics().averageCharWidth() * 4), sizeHint().height());
}

bool ElidedLabel::isCut() const {
	return fontMetrics().horizontalAdvance(line()) > contentsRect().width() - 2 * qMax(0, indent());
}

void ElidedLabel::paintEvent(QPaintEvent*) {
	QPainter painter(this);
	const int inset = qMax(0, indent());
	const auto room = contentsRect().adjusted(inset, 0, -inset, 0);
	style()->drawItemText(&painter, room, static_cast<int>(QStyle::visualAlignment(layoutDirection(), alignment())) | Qt::TextSingleLine, palette(), isEnabled(),
		fontMetrics().elidedText(line(), Qt::ElideRight, room.width()), foregroundRole());
}

bool ElidedLabel::event(QEvent* event) {
	if(event->type() == QEvent::ToolTip && toolTip().isEmpty() && isCut()) {
		const auto* help = static_cast<QHelpEvent*>(event);
		QToolTip::showText(help->globalPos(), QStringLiteral("<div>") + text().toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")) + QStringLiteral("</div>"), this);
		return true;
	}
	return QLabel::event(event);
}

StatusMessage::StatusMessage(QWidget* parent) : ElidedLabel(parent) {
	setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	setMinimumWidth(60);
	setIndent(4);
}

void StatusMessage::say(const QString& text, qint64 time) {
	// As the older Windows program shows it: the time it was said in front.
	const auto at = time > 0 ? time : static_cast<qint64>(::time(nullptr));
	// (No more of it than a tool tip has room for.)
	constexpr qsizetype most = 1000;
	const auto line = QStringLiteral("[") + qs(dcpp::Util::getShortTimeString(static_cast<time_t>(at))) + QStringLiteral("] ") + (text.size() > most ? text.left(most) + QChar(0x2026) : text);
	setText(line);
	// The tool tip lists the messages before this one too (and shows one that is cut off whole).
	lines.push_back(line);
	while(lines.size() > historySize) {
		lines.removeFirst();
	}
	// Always rich text (a message with a "<" in it, escaped, would otherwise show the escape), which Qt also wraps. Each message is a
	// paragraph with a gap above it, and its further lines are set in: without that, long messages look like one block of text.
	QString shown;
	for(const auto& said: lines) {
		shown += QStringLiteral("<p style=\"margin: %1px 0 0 14px; text-indent: -14px;\">").arg(shown.isEmpty() ? 0 : 5) +
			said.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")) + QStringLiteral("</p>");
	}
	setToolTip(shown);
}

void StatusMessage::mouseDoubleClickEvent(QMouseEvent* event) {
	if(event->button() == Qt::LeftButton) {
		Q_EMIT doubleClicked();
	}
	ElidedLabel::mouseDoubleClickEvent(event);
}

StatusRow::StatusRow(QWidget* parent) : QWidget(parent), row(new QHBoxLayout(this)), messageLabel(new StatusMessage(this)) {
	messageLabel->setObjectName(QStringLiteral("statusMessage"));
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(2);
	row->addWidget(messageLabel, 1);
}

StatusCell* StatusRow::addCell(const char* name, const QIcon& icon) {
	auto* cell = new StatusCell(this);
	cell->setObjectName(QString::fromLatin1(name));
	cell->setSeparator(true);
	cell->setHiddenWhenEmpty(true);
	cell->setIcon(icon);
	row->addWidget(cell);
	return cell;
}

void StatusRow::addWidget(QWidget* widget) {
	row->addWidget(widget);
}

void StatusRow::addLeadingWidget(QWidget* widget) {
	row->insertWidget(leading++, widget);
}

} // namespace nox
