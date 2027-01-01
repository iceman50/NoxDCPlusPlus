/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ChatKeys.h"

#include "ChatInput.h"
#include "ChatView.h"
#include "EmojiPicker.h"

#include <QKeyEvent>
#include <QScrollBar>
#include <QShortcut>
#include <QWidget>

namespace nox {

ChatKeys::ChatKeys(QWidget* window, ChatView* chat, ChatInput* input, EmojiButton* emoji) : QObject(window), window(window), chat(chat), input(input) {
	const auto key = [this, window](const QKeySequence& keys, auto action) {
		auto* shortcut = new QShortcut(keys, window);
		shortcut->setContext(Qt::WidgetWithChildrenShortcut);
		connect(shortcut, &QShortcut::activated, this, action);
	};
	key(QKeySequence(Qt::ALT | Qt::Key_C), [chat] { chat->setFocus(); });
	key(QKeySequence(Qt::ALT | Qt::Key_M), [input] { input->setFocus(); });
	key(QKeySequence(Qt::ALT | Qt::Key_S), [input] { Q_EMIT input->returnPressed(); });
	key(QKeySequence(Qt::CTRL | Qt::Key_F), [chat] { chat->askFind(); });
	key(QKeySequence(Qt::Key_F3), [chat] { chat->findNext(); });
	key(QKeySequence(Qt::CTRL | Qt::Key_Period), [emoji] { emoji->toggle(); });
	connect(input, &ChatInput::pageRequested, this, [chat](bool up) {
		chat->verticalScrollBar()->triggerAction(up ? QAbstractSlider::SliderPageStepSub : QAbstractSlider::SliderPageStepAdd);
	});
	window->installEventFilter(this);
}

bool ChatKeys::eventFilter(QObject* watched, QEvent* event) {
	// Esc gets here when nothing in the window had a use for it (the filter of the users empties itself with it).
	if(watched == window && event->type() == QEvent::KeyPress) {
		const auto* pressed = static_cast<QKeyEvent*>(event);
		if(pressed->key() == Qt::Key_Escape && pressed->modifiers() == Qt::NoModifier) {
			chat->endFind();
			input->setFocus();
			return true;
		}
	}
	return QObject::eventFilter(watched, event);
}

} // namespace nox
