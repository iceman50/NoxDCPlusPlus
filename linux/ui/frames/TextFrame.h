/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// The text viewer (win32/frames/text/TextFrame): the first 64 KiB of a file in a window that cannot be edited. It
// shows the files of "View as text" (downloaded to the temporary folder and deleted when the window closes) and
// the finished transfers.

#pragma once

#include "Frame.h"

#include <QFont>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace nox {

class TextFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;
	/** The most of a file the window shows (bytes). */
	static const int maxBytes;

	/** `temporary` is for a file that was fetched only to be seen here: it is deleted when the window goes. */
	explicit TextFrame(const QString& path, bool temporary = false, QWidget* parent = nullptr);
	~TextFrame() override;

	QString path() const { return filePath; }
	bool isTemporary() const { return temporary; }
	/** What the window shows (the error when the file could not be read). */
	QString text() const;
	/** The line under the text ("Viewing text file: ..."). */
	QString statusText() const;
	QPlainTextEdit* pad() const { return view; }
	QPushButton* fontButton() const { return fontChange; }

	/** The font of the viewer from the settings; the default font of the program when none was chosen. */
	static QFont viewerFont();

private:
	void chooseFont();
	void load();

	QString filePath;
	bool temporary;
	QPlainTextEdit* view;
	QPushButton* fontChange;
	QLabel* status;
};

} // namespace nox
