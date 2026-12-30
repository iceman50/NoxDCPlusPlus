/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "WhatsThis.h"

#include "settings/HelpTexts.h"
#include "settings/HelpViewer.h"
#include "settings/SettingsPage.h"

#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QToolButton>
#include <QWhatsThis>
#include <QWidget>

namespace nox {

WhatsThis::WhatsThis(QObject* parent) : QObject(parent) {
	qApp->installEventFilter(this);
}

void WhatsThis::start() {
	QWhatsThis::enterWhatsThisMode();
}

QString WhatsThis::idAt(const QWidget* widget, const QPoint& position) {
	// The button of a toolbar has the help of its action.
	if(const auto* button = qobject_cast<const QToolButton*>(widget); button && button->defaultAction()) {
		const auto id = helpIdOf(button->defaultAction());
		if(!id.isEmpty()) {
			return id;
		}
	}
	return helpIdOf(widget, &position);
}

void WhatsThis::tell(QWidget* widget, const QString& id, const QPoint& where) {
	const auto text = helpText(id);
	if(text.isEmpty()) {
		// The help of a window is a page.
		QWhatsThis::leaveWhatsThisMode();
		showHelp(widget, id);
	} else {
		QWhatsThis::showText(where, QStringLiteral("<div>") + text + QStringLiteral("</div>"), widget);
	}
}

bool WhatsThis::eventFilter(QObject* watched, QEvent* event) {
	switch(event->type()) {
	case QEvent::QueryWhatsThis:
	case QEvent::WhatsThis: {
		auto* widget = qobject_cast<QWidget*>(watched);
		if(!widget) {
			break;
		}
		const auto* question = static_cast<QHelpEvent*>(event);
		const auto id = idAt(widget, question->pos());
		if(id.isEmpty()) {
			break;
		}
		event->accept();
		if(event->type() == QEvent::WhatsThis) {
			tell(widget, id, question->globalPos());
		}
		return true;
	}
	case QEvent::KeyPress: {
		const auto* key = static_cast<QKeyEvent*>(event);
		auto* widget = qobject_cast<QWidget*>(watched);
		if(!widget || key->key() != Qt::Key_F1 || QWhatsThis::inWhatsThisMode()) {
			break;
		}
		if(key->modifiers() == Qt::ShiftModifier) {
			start();
			return true;
		}
		// (The main window has pages of its own for F1, and so has the settings dialog.)
		if(const auto id = helpIdOf(widget); key->modifiers() == Qt::NoModifier && qobject_cast<QDialog*>(widget->window()) && !id.isEmpty()) {
			tell(widget, id, widget->mapToGlobal(QPoint(widget->width() / 2, widget->height())));
			return true;
		}
		break;
	}
	default:
		break;
	}
	return QObject::eventFilter(watched, event);
}

} // namespace nox
