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

#ifndef DCPLUSPLUS_WIN32_PLUGIN_LOG_FRAME_H
#define DCPLUSPLUS_WIN32_PLUGIN_LOG_FRAME_H

#include <cstdint>

#include <win32/frames/MDIChildFrame.h>

/** A read-only log tab that a plugin opened (log_open of the dcapi2.ui extension). It is not saved with the
open windows: the plugin opens it again when it starts. */
class PluginLogFrame : public MDIChildFrame<PluginLogFrame>
{
	typedef MDIChildFrame<PluginLogFrame> BaseType;
public:
	enum Status {
		STATUS_STATUS,
		STATUS_LAST
	};

	static PluginLogFrame* openWindow(TabViewPtr parent, uint64_t viewId, const string& owner, const string& title);

	/** Add a line (severity is DCAPI2_SEV_*). Keeps the newest part of a long log. */
	void append(int severity, const string& line);
	/** The plugin closed the log. */
	void closeFromPlugin();

	uint64_t getViewId() const { return viewId; }

private:
	friend class MDIChildFrame<PluginLogFrame>;

	PluginLogFrame(TabViewPtr parent, uint64_t viewId, const string& owner, const string& title);
	virtual ~PluginLogFrame();

	void layout();
	bool handleMenu(dwt::ScreenCoordinate pt);

	GridPtr grid;
	TextBoxPtr pad;
	const uint64_t viewId;
};

#endif
