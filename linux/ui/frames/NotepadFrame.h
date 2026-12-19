/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The notepad (win32/frames/notepad/NotepadFrame): one text for the whole program, kept in the profile folder
// (Notepad.txt) and saved when the window closes and with the settings.

#pragma once

#include "Frame.h"

#include <memory>

#include <QUrl>

class QLabel;
class QPlainTextEdit;

namespace nox {

class NotepadFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	explicit NotepadFrame(QWidget* parent = nullptr);
	~NotepadFrame() override;

	QPlainTextEdit* pad() const { return view; }
	/** What the line under the text says (an error of loading, else nothing). */
	QString statusText() const;
	/** Writes the text when it was changed. */
	void save();
	/** The menu of the right button for a point of the text, as the window shows it (the caller deletes it). */
	QMenu* createMenu(const QPoint& at);

Q_SIGNALS:
	/** A search for a text of the notepad: `type` is a SearchManager::TypeModes, `hub` is empty for all hubs. */
	void searchRequested(const QString& text, int type, const QString& hub);
	/** A link was double clicked. */
	void linkRequested(const QUrl& url);

private:
	class Listener;

	QPlainTextEdit* view;
	QLabel* status;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
