/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The log tab a plugin opens (win32/frames/plugin_log/PluginLogFrame; DCAPI2 log_open): lines with the time, in a view
// that cannot be edited. It keeps the last lines only, and stays at the end while the reader is at the end.

#pragma once

#include "frames/Frame.h"

class QPlainTextEdit;

namespace nox {

class PluginLogFrame : public Frame {
	Q_OBJECT

public:
	/** The most lines the view keeps; the oldest go first. */
	static const int maxLines;

	/** `owner` is the name of the plugin, `title` what it called the view; the tab says "owner: title". */
	PluginLogFrame(quint64 viewId, const QString& owner, const QString& title, QWidget* parent = nullptr);
	~PluginLogFrame() override;

	quint64 viewId() const { return id; }
	/** Adds a line (a DCAPI2_SEV_* severity says how it is marked). */
	void append(int severity, const QString& line);
	/** What the view shows. */
	QString text() const;

private:
	quint64 id;
	QPlainTextEdit* pad;
};

} // namespace nox
