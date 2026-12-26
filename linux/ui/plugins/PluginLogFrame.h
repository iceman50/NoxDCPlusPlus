/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The tab of a log a plugin opens (win32/frames/plugin_log/PluginLogFrame; DCAPI2 log_open): lines with the time, in a view
// that cannot be edited. It keeps the last lines only, and stays at the end while the reader is at the end. The log goes on
// when the user closes the tab, and the Plugins menu opens it again (PluginUiQt::showLog).

#pragma once

#include "frames/Frame.h"

#include <dcpp/plugins/PluginLogs.h>

class QPlainTextEdit;

namespace nox {

class PluginLogFrame : public Frame {
	Q_OBJECT

public:
	/** The most lines the view keeps; the oldest go first. */
	static constexpr int maxLines = 5000;

	/** The tab says "owner: title", and starts with the lines the log has already. */
	PluginLogFrame(quint64 viewId, const dcpp::PluginLogs::Log& log, QWidget* parent = nullptr);
	~PluginLogFrame() override;

	quint64 viewId() const { return id; }
	/** Adds a line, as it is shown. */
	void append(const QString& line);
	/** What the view shows. */
	QString text() const;

private:
	quint64 id;
	QPlainTextEdit* pad;
};

} // namespace nox
