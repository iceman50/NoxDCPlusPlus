/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The row at the bottom of a window, as the windows of the older Windows program have it: the last message at the left, with
// the room that is left, and the cells next to it, each as wide as what it says.

#pragma once

#include "StatusCell.h"

#include <QLabel>
#include <QStringList>
#include <QWidget>

class QHBoxLayout;

namespace nox {

/** A text of one line that ends with an ellipsis when there is no room for all of it (a plain label is cut off, or asks for
the room). text() is the whole text, and the tool tip shows it while it is cut, unless the label has a tool tip of its own. */
class ElidedLabel : public QLabel {
	Q_OBJECT

public:
	explicit ElidedLabel(QWidget* parent = nullptr);

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
	/** Whether the text has no room now. */
	bool isCut() const;

protected:
	void paintEvent(QPaintEvent* event) override;
	bool event(QEvent* event) override;

private:
	/** The text in one line. */
	QString line() const;
};

/** The last thing a window has said, with the time in front; the tool tip lists the ones before it too. */
class StatusMessage : public ElidedLabel {
	Q_OBJECT

public:
	explicit StatusMessage(QWidget* parent = nullptr);

	/** Shows a message; `time` is when it was said (seconds since the epoch, zero for now). */
	void say(const QString& text, qint64 time = 0);
	/** The last messages, the newest at the end. */
	QStringList history() const { return lines; }

Q_SIGNALS:
	void doubleClicked();

protected:
	void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
	QStringList lines;
};

class StatusRow : public QWidget {
	Q_OBJECT

public:
	explicit StatusRow(QWidget* parent = nullptr);

	/** The message, at the left. */
	StatusMessage* message() const { return messageLabel; }
	/** A cell more at the right end, with a line between it and what is before it. A cell without an icon and a text is not there. */
	StatusCell* addCell(const char* name, const QIcon& icon = QIcon());
	/** A control more at the right end (a check box). */
	void addWidget(QWidget* widget);
	/** A control in front of the message. */
	void addLeadingWidget(QWidget* widget);

private:
	QHBoxLayout* row;
	StatusMessage* messageLabel;
	int leading = 0;
};

} // namespace nox
