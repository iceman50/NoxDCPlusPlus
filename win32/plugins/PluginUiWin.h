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

/** @file What the Windows interface offers plugins (DCAPI2 extensions dcapi2.ui and dcapi2.ui.win32), and the
things the user does with plugins that the menu and the settings page share. */

#ifndef DCPLUSPLUS_WIN32_PLUGIN_UI_WIN_H
#define DCPLUSPLUS_WIN32_PLUGIN_UI_WIN_H

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <dcpp/plugins/PluginUi.h>

namespace dwt { class Menu; class Widget; }
namespace dcpp { struct PluginInfo; }

class PluginUiWin : public dcpp::PluginUiHost {
public:
	/** Register with the plugin manager: after startup(), before load(). */
	static void init();
	/** The main window exists: plugins that wait for the interface are told. */
	static void mainWindowReady(void* handle);
	/** The interface is going away: what plugins ask for from now on is ignored. */
	static void uninit();

	/** A log tab has been destroyed (interface thread). */
	static void logFrameGone(uint64_t viewId);
	/** The logs a plugin (by UUID) has open: ID and title. Their tabs may be closed. */
	static std::vector<std::pair<uint64_t, std::string>> logsOf(const std::string& uuid);
	/** Show the tab of a log and go to it: opened again, with what the log says, if the user closed it. */
	static void showLog(uint64_t viewId);

	/** Whether any plugin has items for a kind of menu now (cheap enough to ask before looking up the IDs a menu needs). */
	static bool hasMenuItems(int kind);
	/** Append the items plugins added to a menu (DCAPI2_MENU_*) to a menu that is about to be shown: after a
	separator, one plugin's items together (in a submenu when several plugins have items there). */
	static void addMenuItems(dwt::Menu* menu, int kind, uint64_t hub = 0, uint64_t user = 0);
	/** Append the items of one plugin (by UUID) for a menu kind, directly to a menu. Returns how many. */
	static size_t addMenuItemsOf(dwt::Menu* menu, const std::string& uuid, int kind, uint64_t hub = 0, uint64_t user = 0);

	// PluginUiHost (any thread; the work happens on the interface thread)
	void pluginsChanged() override;
	void notify(const std::string& title, const std::string& text) override;
	void playSound(const std::string& file) override;
	void openLog(uint64_t id, const std::string& owner, const std::string& ownerName, const std::string& title) override;
	void appendLog(uint64_t id, int severity, const std::string& line) override;
	void closeLog(uint64_t id) override;
	bool connectHub(const std::string& url, const std::string& nick) override;
	bool post(std::function<void ()> work) override;
	void* nativeMainWindow() override;
	uint32_t nativeFlags() const override;
};

/** What the user does with plugins, from the menu and from the settings page. All on the interface thread. */
struct PluginActions {
	/** Ask for a package and offer to install it. */
	static void addPlugin(dwt::Widget* parent);
	/** Offer to install the package at a path (what a double click on a .dcext2 file does). */
	static void installPackage(dwt::Widget* parent, const std::string& path);
	/** The settings the plugin declared; says so if there are none. */
	static void configure(const std::string& uuid, dwt::Widget* parent);
	static void enable(const std::string& uuid, dwt::Widget* parent);
	static void disable(const std::string& uuid, dwt::Widget* parent);
	/** What a plugin is doing, in words for the user. */
	static std::string stateText(const dcpp::PluginInfo& plugin);
};

#endif
