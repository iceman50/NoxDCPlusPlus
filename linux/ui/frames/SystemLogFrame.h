/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The system log (win32/frames/system/SystemFrame): what the core says about itself, with the level, the time and the
// area of each message, in the colors of the settings. It shows the messages that the program has kept (the number is
// "Max system log items"), and a file that a message names can be opened or searched for.

#pragma once

#include "Frame.h"

#include <memory>
#include <string>

#include <QUrl>

class QMenu;

namespace nox {

class ChatView;

class SystemLogFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	explicit SystemLogFrame(QWidget* parent = nullptr);
	~SystemLogFrame() override;

	ChatView* view() const { return log; }
	/** What the log shows. */
	QString text() const;
	/** The menu of the right button at a point of the log (in the coordinates of its viewport); the caller deletes it. */
	QMenu* createMenu(const QPoint& at);

Q_SIGNALS:
	void searchRequested(const QString& text, int type, const QString& hub);
	void linkRequested(const QUrl& url);
	/** A file named in the log is to be opened (a file list opens in its window). */
	void fileRequested(const QString& path);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	class Listener;
	struct Data;

	/** Shows the new messages that came from the core. */
	void flush();
	void refresh();
	std::string line(int index) const;

	ChatView* log;
	std::unique_ptr<Data> data;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
