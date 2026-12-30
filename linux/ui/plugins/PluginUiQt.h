/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What nox-qt offers plugins (the DCAPI2 extension dcapi2.ui, as win32/plugins/PluginUiWin does for the Windows program), and
// the things the user does with plugins that the menu and the settings page share.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <QString>

#include <dcpp/plugins/PluginUi.h>

class QMenu;
class QWidget;

namespace dcpp {
struct PluginInfo;
}

namespace nox {

class Frame;
class MainWindow;

class PluginUiQt : public dcpp::PluginUiHost {
public:
	/** Registers with the plugin manager: after startup(), before load(), on the interface thread. */
	static void init();
	/** The main window exists: what plugins asked for meanwhile is done, and the plugins that wait for the interface are told. */
	static void attach(MainWindow* window);
	/** The window is going away: what plugins ask for from now on is ignored. */
	static void detach();
	/** Windows only: the window of the platform is another one now, or the first (interface thread). */
	static void nativeWindowChanged();

	/** A log tab went (interface thread). The log goes on until the plugin closes it. */
	static void logFrameGone(quint64 viewId);
	/** The tab of a log of a plugin (for the self-test). */
	static Frame* logFrame(quint64 viewId);
	/** The logs a plugin (by UUID) has open: ID and title. Their tabs may be closed. */
	static std::vector<std::pair<uint64_t, std::string>> logsOf(const std::string& uuid);
	/** Shows the tab of a log and goes to it: opened again, with what the log says, when the user closed it. */
	static void showLog(quint64 viewId);

	/** Whether any plugin has items for a kind of menu (DCAPI2_MENU_*) now: cheap enough to ask before a menu looks up the
	IDs it needs. */
	static bool hasMenuItems(int kind);
	/** Adds the items plugins added to a menu that is about to be shown: after a separator, the items of a plugin together (in a
	submenu when several plugins have items there). */
	static void addMenuItems(QMenu* menu, int kind, quint64 hub = 0, quint64 user = 0);
	/** Adds the items of one plugin (by UUID) for a kind of menu directly to a menu; how many. */
	static size_t addMenuItemsOf(QMenu* menu, const std::string& uuid, int kind, quint64 hub = 0, quint64 user = 0);

	// dcpp::PluginUiHost: any thread; the work is done on the interface thread.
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

/** What the user does with plugins, from the menu and from the settings page. All on the interface thread; they ask and tell as
the Windows program does, and return after they did (or could not). */
struct PluginActions {
	/** Asks for a package file and offers to install it; false when the user did not choose one. */
	static bool addPlugin(QWidget* parent);
	/** Offers to install the package at a path. */
	static void installPackage(QWidget* parent, const QString& path);
	/** The settings the plugin declared; says so when there are none. */
	static void configure(const QString& uuid, QWidget* parent);
	static void enable(const QString& uuid, QWidget* parent);
	static void disable(const QString& uuid);
	/** What a plugin is doing, in words for the user. */
	static QString stateText(const dcpp::PluginInfo& plugin);
	/** The label of a plugin in a menu: its name, and in brackets what keeps it from running. */
	static QString menuLabel(const dcpp::PluginInfo& plugin);
};

} // namespace nox
