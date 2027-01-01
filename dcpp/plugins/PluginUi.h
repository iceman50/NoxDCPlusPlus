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

#ifndef DCPLUSPLUS_DCPP_PLUGIN_UI_H
#define DCPLUSPLUS_DCPP_PLUGIN_UI_H

#include <cstdint>
#include <functional>
#include <string>

namespace dcpp {

using std::string;

/** What a user interface (the Windows one, noxdcpp) provides to plugins that use the dcapi2.ui extension.
The manager calls these from any thread; an implementation moves the work to its interface thread. There
is none in the daemon, which is why the extension is then not offered. */
class PluginUiHost {
public:
	virtual ~PluginUiHost() = default;

	/** The menu items or the plugin list changed: rebuild menus when they are next shown. */
	virtual void pluginsChanged() = 0;
	virtual void notify(const string& title, const string& text) = 0;
	virtual void playSound(const string& file) = 0;
	/** A read-only log tab. `owner` is the plugin's UUID. The log is there until closeLog, whatever the user does with the
	tab (see PluginLogs). */
	virtual void openLog(uint64_t id, const string& owner, const string& ownerName, const string& title) = 0;
	virtual void appendLog(uint64_t id, int severity, const string& line) = 0;
	virtual void closeLog(uint64_t id) = 0;
	/** Open a hub window (what the user does with "connect"). False if the interface cannot. */
	virtual bool connectHub(const string& url, const string& nick) { (void)url; (void)nick; return false; }
	/** Run later on the interface thread. False if that is not possible any more. */
	virtual bool post(std::function<void()> work) = 0;
	/** The native main window (an HWND on Windows), or null. */
	virtual void* nativeMainWindow() { return nullptr; }
	/** DCAPI2_UIF_* flags of the native extensions this interface offers. */
	virtual uint32_t nativeFlags() const { return 0; }
};

/** A menu item a plugin added. */
struct PluginMenuItem {
	uint64_t id = 0;
	string owner;        // the plugin's UUID
	string ownerName;
	int menu = 0;        // DCAPI2_MENU_*
	string label;
	string icon;         // a file in the plugin's install folder, or empty
};

} // namespace dcpp

#endif
