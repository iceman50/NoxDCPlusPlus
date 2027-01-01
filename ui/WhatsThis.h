/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// "What's This?", as the button of the Windows toolbar has it: the pointer becomes a question mark, and the control that is
// clicked next tells what it is for. The texts are those of the help (setHelp).

#pragma once

#include <QObject>

class QPoint;
class QWidget;

namespace nox {

/** One for the whole program: it answers the questions about any control, and Shift+F1 asks one. F1 in a dialog tells what the
 * control with the focus is for, or shows the page of the dialog. */
class WhatsThis : public QObject {
	Q_OBJECT

public:
	explicit WhatsThis(QObject* parent = nullptr);

	/** The next click is a question; Esc ends it. */
	static void start();
	/** The id of the help of what is at a point of a widget; empty for none. */
	static QString idAt(const QWidget* widget, const QPoint& position);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	/** The text that goes with an id, in a bubble at a point of the screen; or the page, when it is the id of one. */
	static void tell(QWidget* widget, const QString& id, const QPoint& where);
};

} // namespace nox
