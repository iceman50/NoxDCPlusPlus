/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ChatInput.h"

#include "EmojiText.h"

#include <algorithm>

#include <QApplication>
#include <QKeyEvent>
#include <QScreen>
#if QT_VERSION < QT_VERSION_CHECK(6, 9, 0)
#include <QSyntaxHighlighter>
#endif
#include <QTextDocument>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

namespace {
constexpr int maxHistory = 100;

#if QT_VERSION < QT_VERSION_CHECK(6, 9, 0)
/** Before version 6.9, Qt takes an emoji from the font of the box if that has it: in black and white, and the joined ones in parts. */
class EmojiInColor : public QSyntaxHighlighter {
public:
	explicit EmojiInColor(QTextDocument* document) : QSyntaxHighlighter(document) { }

protected:
	void highlightBlock(const QString& text) override {
		for(qsizetype i = 0; i < text.size();) {
			const auto end = emojiRunEnd(text, i);
			if(end > i) {
				QTextCharFormat format;
				format.setFontFamilies({ emojiFamily() });
				format.setFontStyleStrategy(QFont::NoFontMerging);
				setFormat(static_cast<int>(i), static_cast<int>(end - i), format);
			}
			i = std::max(end, i + 1);
		}
	}
};
#endif
}

ChatInput::ChatInput(QWidget* parent) : QPlainTextEdit(parent) {
	setPlaceholderText(tr("Type a message and press Enter"));
	setTabChangesFocus(true);
	setLineWrapMode(QPlainTextEdit::WidgetWidth);
	setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
	setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	// The box is as tall as its text needs, so the text is the thing that changes the height.
	connect(this, &QPlainTextEdit::textChanged, this, [this] {
		refreshHeight();
		if(!programmatic) {
			Q_EMIT textEdited(text());
		}
	});
#if QT_VERSION < QT_VERSION_CHECK(6, 9, 0)
	if(!emojiFamily().isEmpty()) {
		new EmojiInColor(document());
	}
#endif
	refreshHeight();
}

void ChatInput::setText(const QString& value) {
	programmatic = true;
	setPlainText(value);
	moveCursor(QTextCursor::End);
	programmatic = false;
}

void ChatInput::clear() {
	programmatic = true;
	QPlainTextEdit::clear();
	programmatic = false;
	position = -1;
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

int ChatInput::heightFor(int lines) const {
	const int around = static_cast<int>(2 * document()->documentMargin()) + 2 * frameWidth() + contentsMargins().top() + contentsMargins().bottom();
	// However many lines the settings ask for, the box takes no more than half of the screen: the window has to fit on it.
	const auto* display = screen();
	const int most = std::max(display ? display->availableGeometry().height() / 2 : 0, fontMetrics().lineSpacing());
	return static_cast<int>(std::min<qint64>(static_cast<qint64>(lines) * fontMetrics().lineSpacing(), most)) + around;
}

int ChatInput::shownLines() const {
	auto* settings = dcpp::SettingsManager::getInstance();
	// As in the older Windows program: never fewer than one line, and the least is not above the most.
	const int least = std::max(settings->get(dcpp::SettingsManager::MIN_MESSAGE_LINES), 1);
	const int most = std::max(settings->get(dcpp::SettingsManager::MAX_MESSAGE_LINES), 1);
	return std::clamp(std::max(document()->lineCount(), 1), least, std::max(least, most));
}

void ChatInput::refreshHeight() {
	const int height = heightFor(shownLines());
	if(minimumHeight() != height || maximumHeight() != height) {
		setFixedHeight(height);
	}
}

void ChatInput::refreshAll() {
	for(auto* widget: QApplication::allWidgets()) {
		if(auto* input = qobject_cast<ChatInput*>(widget)) {
			input->refreshHeight();
		}
	}
}

QSize ChatInput::sizeHint() const {
	return QSize(QPlainTextEdit::sizeHint().width(), heightFor(shownLines()));
}

QSize ChatInput::minimumSizeHint() const {
	return QSize(QPlainTextEdit::minimumSizeHint().width(), heightFor(shownLines()));
}

void ChatInput::resizeEvent(QResizeEvent* event) {
	QPlainTextEdit::resizeEvent(event);
	// A different width wraps the text in a different number of lines.
	refreshHeight();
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
	return QPlainTextEdit::event(event);
}

void ChatInput::walkHistory(bool older) {
	if(history.isEmpty()) {
		return;
	}
	if(older) {
		if(position + 1 >= history.size()) {
			return;
		}
		if(position < 0) {
			unfinished = text();
		}
		++position;
	} else {
		if(position < 0) {
			return;
		}
		--position;
	}
	setText(position < 0 ? unfinished : history.at(position));
}

void ChatInput::jumpHistory(bool oldest) {
	if(oldest ? history.isEmpty() : position < 0) {
		return;
	}
	if(oldest && position < 0) {
		unfinished = text();
	}
	position = oldest ? static_cast<int>(history.size()) - 1 : -1;
	setText(position < 0 ? unfinished : history.at(position));
}

void ChatInput::keyPressEvent(QKeyEvent* event) {
	const auto modifiers = event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier);
	if(event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
		if(modifiers) {
			// Shift, Ctrl or Alt: a new line, not the end of the message.
			insertPlainText(QStringLiteral("\n"));
		} else {
			Q_EMIT returnPressed();
		}
		event->accept();
		return;
	}
	if(!modifiers && (event->key() == Qt::Key_PageUp || event->key() == Qt::Key_PageDown)) {
		Q_EMIT pageRequested(event->key() == Qt::Key_PageUp);
		event->accept();
		return;
	}
	// Alt always walks through what was sent, Ctrl when the setting says so.
	const bool walks = (modifiers & Qt::AltModifier) ||
		((modifiers & Qt::ControlModifier) && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::USE_CTRL_FOR_LINE_HISTORY));
	if(event->key() == Qt::Key_Up || event->key() == Qt::Key_Down) {
		// With one line in the box the arrows have nothing else to do, so they walk too.
		const bool oneLine = !modifiers && document()->lineCount() <= 1;
		if(walks || oneLine) {
			walkHistory(event->key() == Qt::Key_Up);
			event->accept();
			return;
		}
	}
	if(walks && (event->key() == Qt::Key_Home || event->key() == Qt::Key_End)) {
		jumpHistory(event->key() == Qt::Key_Home);
		event->accept();
		return;
	}
	QPlainTextEdit::keyPressEvent(event);
}

} // namespace nox
