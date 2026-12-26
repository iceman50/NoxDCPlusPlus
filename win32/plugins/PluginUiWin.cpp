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

#include "stdafx.h"
#include <win32/plugins/PluginUiWin.h>

#include <atomic>
#include <map>
#include <mutex>
#include <vector>

#include <dcpp/core/header/format.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/version.h>
#include <dcpp/plugins/PluginLogs.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/dcapi2.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/util/Util.h>

#include <dwt/Application.h>
#include <dwt/widgets/LoadDialog.h>
#include <dwt/widgets/Menu.h>
#include <dwt/util/StringUtils.h>
#include <dwt/widgets/MessageBox.h>

#include <win32/MainWindow.h>
#include <win32/Notifications.h>
#include <win32/frames/hub/HubFrame.h>
#include <win32/frames/plugin_log/PluginLogFrame.h>
#include <win32/plugins/PluginInfoDlg.h>
#include <win32/plugins/PluginSettingsDlg.h>
#include <win32/util/UiServices.h>

namespace {

std::atomic<bool> active { false };            // the interface can be used
std::atomic<bool> menuRefreshQueued { false };
std::atomic<void*> mainHandle { nullptr };
// The interface thread only: the logs plugins have open, and the tabs of those that the user did not close.
PluginLogs logs { 0, 256 * 1024 };
std::map<uint64_t, PluginLogFrame*> logFrames;

// What plugins ask for while the program starts, before the main window exists (a plugin may open a log in its
// start function): it is kept and done once the window is there.
std::mutex pendingMutex;
std::vector<std::function<void ()>> pending;
bool windowUp = false;
const size_t maxPending = 1000;

bool interfaceUp() {
	return active.load() && UiServices::mainWindow && !UiServices::mainWindow->closing();
}

void postToInterface(std::function<void ()> work) {
	dwt::Application::instance().callAsync([work = std::move(work)] {
		if(interfaceUp())
			work();
	});
}

/** Run something on the interface thread later, if the interface is still there then. */
void toInterface(std::function<void ()> work) {
	if(!active.load())
		return;
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		if(!windowUp) {
			if(pending.size() < maxPending)
				pending.push_back(std::move(work));
			return;
		}
	}
	postToInterface(std::move(work));
}

dwt::IconPtr itemIcon(const string& path) {
	if(path.empty())
		return dwt::IconPtr();
	try {
		return new dwt::Icon(File::toNativePath(path), dwt::Point(16, 16));
	} catch(const dwt::DWTException&) {
		return dwt::IconPtr();
	}
}

void appendItem(dwt::Menu* menu, const PluginMenuItem& item, uint64_t hub, uint64_t user) {
	const auto id = item.id;
	menu->appendItem(dwt::util::escapeMenu(Text::toT(item.label)), [id, hub, user] {
		PluginManager::getInstance()->activateMenuItem(id, hub, user);
	}, itemIcon(item.icon));
}

}

// ---- the host the manager talks to -----------------------------------------------------------------------

void PluginUiWin::init() {
	static PluginUiWin instance;
	active = true;
	PluginManager::getInstance()->setUiHost(&instance);
}

void PluginUiWin::mainWindowReady(void* handle) {
	mainHandle = handle;
	std::vector<std::function<void ()>> early;
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		windowUp = true;
		early.swap(pending);
	}
	// The window is still being made: its address is known to UiServices when these run.
	for(auto& work: early)
		postToInterface(std::move(work));
	PluginManager::getInstance()->uiReady();
}

void PluginUiWin::uninit() {
	active = false;
	mainHandle = nullptr;
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		windowUp = false;
		pending.clear();
	}
	logFrames.clear();
	logs.clear();
}

void PluginUiWin::logFrameGone(uint64_t viewId) {
	logFrames.erase(viewId);
}

std::vector<std::pair<uint64_t, string>> PluginUiWin::logsOf(const string& uuid) {
	return logs.of(uuid);
}

void PluginUiWin::showLog(uint64_t viewId) {
	const auto* log = logs.find(viewId);
	if(!log)
		return;
	auto frame = logFrames.find(viewId);
	if(frame == logFrames.end())
		frame = logFrames.emplace(viewId, PluginLogFrame::openWindow(UiServices::mainWindow->getTabView(), viewId, *log)).first;
	frame->second->activate();
}

void PluginUiWin::pluginsChanged() {
	// A plugin that adds many items asks many times: the menu is rebuilt once for all of them.
	if(!active.load() || menuRefreshQueued.exchange(true))
		return;
	dwt::Application::instance().callAsync([] {
		menuRefreshQueued = false;
		if(interfaceUp())
			UiServices::mainWindow->refreshPluginMenu();
	});
}

void PluginUiWin::notify(const string& title, const string& text) {
	toInterface([title, text] { UiServices::mainWindow->notify(Text::toT(title), Text::toT(text)); });
}

void PluginUiWin::playSound(const string& file) {
	toInterface([file] { Notifications::playSound(Text::toT(file)); });
}

void PluginUiWin::openLog(uint64_t id, const string& owner, const string& ownerName, const string& title) {
	toInterface([this, id, owner, ownerName, title] {
		if(!logs.open(id, owner, ownerName, title))
			return;
		logFrames[id] = PluginLogFrame::openWindow(UiServices::mainWindow->getTabView(), id, *logs.find(id));
		pluginsChanged();
	});
}

void PluginUiWin::appendLog(uint64_t id, int severity, const string& line) {
	toInterface([id, severity, line] {
		const auto* shown = logs.append(id, severity, line);
		const auto frame = logFrames.find(id);
		if(shown && frame != logFrames.end())
			frame->second->append(*shown);
	});
}

void PluginUiWin::closeLog(uint64_t id) {
	toInterface([this, id] {
		if(logs.close(id))
			pluginsChanged();
		const auto frame = logFrames.find(id);
		if(frame != logFrames.end()) {
			auto* window = frame->second;
			logFrames.erase(frame);
			window->closeFromPlugin();
		}
	});
}

bool PluginUiWin::connectHub(const string& url, const string&) {
	// The window opens without taking the focus; its tab is marked, as for a hub the web API opens.
	if(!active.load())
		return false;
	toInterface([url] { HubFrame::openInBackground(UiServices::mainWindow->getTabView(), url); });
	return true;
}

bool PluginUiWin::post(std::function<void ()> work) {
	if(!active.load())
		return false;
	toInterface(std::move(work));
	return true;
}

void* PluginUiWin::nativeMainWindow() {
	return mainHandle.load();
}

uint32_t PluginUiWin::nativeFlags() const {
	return DCAPI2_UIF_WIN32;
}

// ---- menus -----------------------------------------------------------------------------------------------

size_t PluginUiWin::addMenuItemsOf(dwt::Menu* menu, const string& uuid, int kind, uint64_t hub, uint64_t user) {
	size_t count = 0;
	for(const auto& item: PluginManager::getInstance()->menuItems(kind)) {
		if(item.owner != uuid)
			continue;
		appendItem(menu, item, hub, user);
		++count;
	}
	return count;
}

bool PluginUiWin::hasMenuItems(int kind) {
	return !PluginManager::getInstance()->menuItems(kind).empty();
}

void PluginUiWin::addMenuItems(dwt::Menu* menu, int kind, uint64_t hub, uint64_t user) {
	const auto items = PluginManager::getInstance()->menuItems(kind);
	if(items.empty())
		return;

	// One plugin's items together, plugins in the order they are called.
	std::vector<std::pair<string, string>> owners;   // UUID, name
	for(const auto& uuid: PluginManager::getInstance()->getPluginList()) {
		for(const auto& item: items) {
			if(item.owner == uuid) {
				owners.emplace_back(uuid, item.ownerName);
				break;
			}
		}
	}
	if(owners.empty())
		return;

	menu->appendSeparator();
	for(const auto& owner: owners) {
		auto* target = menu;
		if(owners.size() > 1)
			target = menu->appendPopup(dwt::util::escapeMenu(Text::toT(owner.second)));
		addMenuItemsOf(target, owner.first, kind, hub, user);
	}
}

// ---- what the user does ----------------------------------------------------------------------------------

void PluginActions::addPlugin(dwt::Widget* parent) {
	tstring path;
	if(dwt::LoadDialog(parent)
		.addFilter(T_("Plugin packages"), _T("*.dcext2"))
		.open(path))
	{
		installPackage(parent, Text::fromT(path));
	}
}

void PluginActions::installPackage(dwt::Widget* parent, const string& path) {
	PluginPackageInfo info;
	try {
		info = PluginManager::getInstance()->inspect(path);
	} catch(const Exception& e) {
		dwt::MessageBox(parent).show(tstring(T_("Cannot install the plugin:")) + _T("\r\n\r\n") + Text::toT(e.getError()),
			Text::toT(Util::getFileName(path)), dwt::MessageBox::BOX_OK, dwt::MessageBox::BOX_ICONSTOP);
		return;
	}
	PluginInfoDlg(parent, info).run();
}

void PluginActions::configure(const string& uuid, dwt::Widget* parent) {
	const auto plugin = PluginManager::getInstance()->getPlugin(uuid);
	if(plugin.uuid.empty())
		return;
	if(plugin.settings.empty()) {
		dwt::MessageBox(parent).show(str(TF_("%1% has no settings of its own") % Text::toT(plugin.name)),
			Text::toT(appTitle), dwt::MessageBox::BOX_OK, dwt::MessageBox::BOX_ICONINFORMATION);
		return;
	}
	PluginSettingsDlg(parent, plugin).run();
}

void PluginActions::enable(const string& uuid, dwt::Widget* parent) {
	try {
		PluginManager::getInstance()->enablePlugin(uuid);
	} catch(const Exception& e) {
		dwt::MessageBox(parent).show(tstring(T_("Cannot enable the plugin:")) + _T("\r\n\r\n") + Text::toT(e.getError()),
			Text::toT(PluginManager::getInstance()->getPlugin(uuid).name), dwt::MessageBox::BOX_OK, dwt::MessageBox::BOX_ICONSTOP);
	}
}

void PluginActions::disable(const string& uuid, dwt::Widget*) {
	PluginManager::getInstance()->disablePlugin(uuid);
}

string PluginActions::stateText(const PluginInfo& plugin) {
	switch(plugin.state) {
	case PluginState::Running:
		return plugin.restartPending ? _("Running; an update starts after a restart") : _("Running");
	case PluginState::Starting:
		return _("Starting");
	case PluginState::Stopping:
		return _("Stopping");
	case PluginState::Failed:
		return plugin.error.empty() ? string(_("Could not start")) : string(_("Could not start")) + ": " + plugin.error;
	case PluginState::Quarantined:
		return _("Stopped after it crashed the program; enable it to try again");
	default:
		if(!plugin.enabled)
			return _("Disabled");
		return plugin.restartPending ? _("Updated; starts after a restart") : _("Stopped");
	}
}
