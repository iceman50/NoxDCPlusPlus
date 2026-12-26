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

#include <dcpp/plugins/PluginLogs.h>

#include <win32/frames/MDIChildFrame.h>

/** The tab of a log that a plugin opened (log_open of the dcapi2.ui extension), read-only. The log goes on when the
user closes the tab, and the Plugins menu opens it again (PluginUiWin::showLog). It is not saved with the open
windows: the plugin opens it again when it starts. */
class PluginLogFrame : public MDIChildFrame<PluginLogFrame>
{
	typedef MDIChildFrame<PluginLogFrame> BaseType;
public:
	enum Status {
		STATUS_STATUS,
		STATUS_LAST
	};

	/** Does not take the focus. It starts with what the log says already. */
	static PluginLogFrame* openWindow(TabViewPtr parent, uint64_t viewId, const dcpp::PluginLogs::Log& log);

	/** Add a line, as it is shown. Keeps the newest part of a long log. */
	void append(const string& line);
	/** The plugin closed the log. */
	void closeFromPlugin();

	uint64_t getViewId() const { return viewId; }
	using BaseType::activate;

private:
	friend class MDIChildFrame<PluginLogFrame>;

	PluginLogFrame(TabViewPtr parent, uint64_t viewId, const dcpp::PluginLogs::Log& log);
	virtual ~PluginLogFrame();

	void layout();
	bool handleMenu(dwt::ScreenCoordinate pt);

	GridPtr grid;
	TextBoxPtr pad;
	const uint64_t viewId;
};

#endif
