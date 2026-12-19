/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ChatInput.h"

#include <QKeyEvent>

namespace nox {

namespace {
constexpr int maxHistory = 100;
}

ChatInput::ChatInput(QWidget* parent) : QLineEdit(parent) {
	setPlaceholderText(tr("Type a message and press Enter"));
}

QString ChatInput::take() {
	const QString line = text();
	clear();
	if(line.trimmed().isEmpty()) {
		return QString();
	}
	history.removeAll(line);
	history.prepend(line);
	while(history.size() > maxHistory) {
		history.removeLast();
	}
	position = -1;
	return line;
}

bool ChatInput::event(QEvent* event) {
	// Tab moves the focus unless the window wants it; with nothing typed it still does.
	if(event->type() == QEvent::KeyPress) {
		auto* key = static_cast<QKeyEvent*>(event);
		if((key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) && !text().isEmpty()) {
			Q_EMIT completionRequested(key->key() == Qt::Key_Backtab || (key->modifiers() & Qt::ShiftModifier));
			return true;
		}
	}
	return QLineEdit::event(event);
}

void ChatInput::keyPressEvent(QKeyEvent* event) {
	if(event->key() == Qt::Key_Up || event->key() == Qt::Key_Down) {
		if(!history.isEmpty()) {
			position = event->key() == Qt::Key_Up
				? qMin(position + 1, static_cast<int>(history.size()) - 1)
				: qMax(position - 1, -1);
			setText(position < 0 ? QString() : history.at(position));
		}
		return;
	}
	QLineEdit::keyPressEvent(event);
}

} // namespace nox
