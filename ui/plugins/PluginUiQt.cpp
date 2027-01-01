/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "PluginUiQt.h"

#include "Convert.h"
#include "FileDialogs.h"
#include "MainWindow.h"
#include "Notifications.h"
#include "PluginDialogs.h"
#include "PluginLogFrame.h"
#include "settings/Icons.h"

#include <atomic>
#include <map>
#include <mutex>
#include <vector>

#include <QCoreApplication>
#include <QFileInfo>
#include <QIcon>
#include <QMenu>
#include <QMessageBox>
#include <QMetaObject>
#include <QObject>

#include <dcpp/core/version.h>
#include <dcpp/plugins/PluginLogs.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/dcapi2.h>
#include <dcpp/util/Util.h>

namespace nox {

using namespace dcpp;

namespace {

std::atomic<bool> active { false };            // the interface can be used
std::atomic<MainWindow*> window { nullptr };   // set once the window exists, cleared when it goes
std::atomic<void*> nativeWindow { nullptr };   // on Windows its HWND, which a plugin may ask for in any thread
std::atomic<QObject*> relay { nullptr };       // lives on the interface thread; what plugins ask for arrives through it
// The interface thread only: the logs plugins have open, and the tabs of those that the user did not close.
PluginLogs logs { static_cast<size_t>(PluginLogFrame::maxLines), 0 };
std::map<quint64, PluginLogFrame*> logFrames;

// What plugins ask for while the program starts, before the main window exists (a plugin may open a log in its start
// function): it is kept and done once the window is there.
std::mutex pendingMutex;
std::vector<std::function<void ()>> pending;
bool windowUp = false;
const size_t maxPending = 1000;

QString tr(const char* text) {
	return QCoreApplication::translate("PluginUiQt", text);
}

bool interfaceUp() {
	return active.load() && window.load() != nullptr;
}

void postToInterface(std::function<void ()> work) {
	auto* target = relay.load();
	if(!target) {
		return;
	}
	QMetaObject::invokeMethod(target, [work = std::move(work)] {
		if(interfaceUp()) {
			work();
		}
	}, Qt::QueuedConnection);
}

/** Runs something on the interface thread later, if the interface is still there then. */
void toInterface(std::function<void ()> work) {
	if(!active.load()) {
		return;
	}
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		if(!windowUp) {
			if(pending.size() < maxPending) {
				pending.push_back(std::move(work));
			}
			return;
		}
	}
	postToInterface(std::move(work));
}

/** A label in a menu: what a plugin calls its item, taken as it is (an ampersand is not a shortcut). */
QString menuText(const std::string& label) {
	return qs(label).replace(QLatin1Char('&'), QStringLiteral("&&"));
}

QIcon itemIcon(const std::string& path) {
	if(path.empty()) {
		return QIcon();
	}
	const auto file = qs(path);
	return QFileInfo(file).isFile() ? QIcon(file) : QIcon();
}

void appendItem(QMenu* menu, const PluginMenuItem& item, quint64 hub, quint64 user) {
	const auto id = item.id;
	menu->addAction(itemIcon(item.icon), menuText(item.label), menu, [id, hub, user] {
		PluginManager::getInstance()->activateMenuItem(id, hub, user);
	});
}

} // namespace

// ---- the host the manager talks to -----------------------------------------------------------------------

void PluginUiQt::init() {
	static PluginUiQt instance;
	if(!relay.load()) {
		// A child of the application object: it goes with it.
		relay = new QObject(QCoreApplication::instance());
	}
	active = true;
	PluginManager::getInstance()->setUiHost(&instance);
}

void PluginUiQt::nativeWindowChanged() {
#ifdef Q_OS_WIN
	auto* const mainWindow = window.load();
	const auto handle = mainWindow ? reinterpret_cast<HWND>(mainWindow->internalWinId()) : nullptr;
	// (The numbers of the windows that the self-test has are none of Windows.)
	nativeWindow = ::IsWindow(handle) ? handle : nullptr;
#endif
}

void PluginUiQt::attach(MainWindow* mainWindow) {
	window = mainWindow;
#ifdef Q_OS_WIN
	// The plugins that are told now that there is a window can ask for the one of Windows.
	mainWindow->winId();
	nativeWindowChanged();
#endif
	std::vector<std::function<void ()>> early;
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		windowUp = true;
		early.swap(pending);
	}
	// The window is still being made: these run when the event loop is next entered, when it is there.
	for(auto& work: early) {
		postToInterface(std::move(work));
	}
	PluginManager::getInstance()->uiReady();
}

void PluginUiQt::detach() {
	active = false;
	window = nullptr;
	nativeWindow = nullptr;
	{
		std::lock_guard<std::mutex> lock(pendingMutex);
		windowUp = false;
		pending.clear();
	}
	logFrames.clear();
	logs.clear();
}

void PluginUiQt::logFrameGone(quint64 viewId) {
	logFrames.erase(viewId);
}

Frame* PluginUiQt::logFrame(quint64 viewId) {
	const auto found = logFrames.find(viewId);
	return found == logFrames.end() ? nullptr : found->second;
}

std::vector<std::pair<uint64_t, std::string>> PluginUiQt::logsOf(const std::string& uuid) {
	return logs.of(uuid);
}

void PluginUiQt::showLog(quint64 viewId) {
	const auto* log = logs.find(viewId);
	if(!log || !window.load()) {
		return;
	}
	if(auto* frame = logFrame(viewId)) {
		window.load()->openFrame(frame->frameId());
		return;
	}
	logFrames[viewId] = window.load()->openPluginLog(viewId, *log, true);
}

void PluginUiQt::pluginsChanged() {
	// (The Plugins menu is made when it is opened.)
	if(interfaceUp()) {
		postToInterface([] { window.load()->pluginsChanged(); });
	}
}

void PluginUiQt::notify(const std::string& title, const std::string& text) {
	toInterface([title, text] { window.load()->pluginNotice(qs(title), qs(text)); });
}

void PluginUiQt::playSound(const std::string& file) {
	toInterface([file] { notifications::playSound(qs(file)); });
}

void PluginUiQt::openLog(uint64_t id, const std::string& owner, const std::string& ownerName, const std::string& title) {
	toInterface([id, owner, ownerName, title] {
		if(logs.open(id, owner, ownerName, title)) {
			logFrames[id] = window.load()->openPluginLog(id, *logs.find(id), false);
		}
	});
}

void PluginUiQt::appendLog(uint64_t id, int severity, const std::string& line) {
	toInterface([id, severity, line] {
		const auto* shown = logs.append(id, severity, line);
		const auto frame = logFrames.find(id);
		if(shown && frame != logFrames.end()) {
			frame->second->append(qs(*shown));
		}
	});
}

void PluginUiQt::closeLog(uint64_t id) {
	toInterface([id] {
		logs.close(id);
		const auto frame = logFrames.find(id);
		if(frame != logFrames.end()) {
			auto* page = frame->second;
			logFrames.erase(frame);
			window.load()->closeFrame(page);
		}
	});
}

bool PluginUiQt::connectHub(const std::string& url, const std::string&) {
	// The window opens without taking the focus; its tab is marked, as for a hub the web API opens.
	if(!active.load()) {
		return false;
	}
	toInterface([url] { window.load()->openHubInBackground(qs(url)); });
	return true;
}

bool PluginUiQt::post(std::function<void ()> work) {
	if(!active.load()) {
		return false;
	}
	toInterface(std::move(work));
	return true;
}

void* PluginUiQt::nativeMainWindow() {
	return nativeWindow.load();
}

uint32_t PluginUiQt::nativeFlags() const {
	// (DCAPI2_UIF_QT6 is reserved for an extension that there is not yet.)
#ifdef Q_OS_WIN
	return DCAPI2_UIF_WIN32;
#else
	return 0;
#endif
}

// ---- menus -----------------------------------------------------------------------------------------------

size_t PluginUiQt::addMenuItemsOf(QMenu* menu, const std::string& uuid, int kind, quint64 hub, quint64 user) {
	size_t count = 0;
	for(const auto& item: PluginManager::getInstance()->menuItems(kind)) {
		if(item.owner != uuid) {
			continue;
		}
		appendItem(menu, item, hub, user);
		++count;
	}
	return count;
}

bool PluginUiQt::hasMenuItems(int kind) {
	return !PluginManager::getInstance()->menuItems(kind).empty();
}

void PluginUiQt::addMenuItems(QMenu* menu, int kind, quint64 hub, quint64 user) {
	const auto items = PluginManager::getInstance()->menuItems(kind);
	if(items.empty()) {
		return;
	}

	// One plugin's items together, plugins in the order they are called.
	std::vector<std::pair<std::string, std::string>> owners;   // UUID, name
	for(const auto& uuid: PluginManager::getInstance()->getPluginList()) {
		for(const auto& item: items) {
			if(item.owner == uuid) {
				owners.emplace_back(uuid, item.ownerName);
				break;
			}
		}
	}
	if(owners.empty()) {
		return;
	}

	menu->addSeparator();
	for(const auto& owner: owners) {
		auto* target = menu;
		if(owners.size() > 1) {
			target = menu->addMenu(menuText(owner.second));
		}
		addMenuItemsOf(target, owner.first, kind, hub, user);
	}
}

// ---- what the user does ----------------------------------------------------------------------------------

bool PluginActions::addPlugin(QWidget* parent) {
	const auto path = filedialogs::openFile(parent, QString(), QString(),
		tr("Plugin packages") + QStringLiteral(" (*.dcext2)"));
	if(path.isEmpty()) {
		return false;
	}
	installPackage(parent, path);
	return true;
}

void PluginActions::installPackage(QWidget* parent, const QString& path) {
	PluginPackageInfo info;
	try {
		info = PluginManager::getInstance()->inspect(ss(path));
	} catch(const Exception& e) {
		QMessageBox::critical(parent, qs(Util::getFileName(ss(path))), tr("Cannot install the plugin:") + QStringLiteral("\n\n") + qs(e.getError()));
		return;
	}
	PluginInfoDialog(parent, info).exec();
}

void PluginActions::configure(const QString& uuid, QWidget* parent) {
	const auto plugin = PluginManager::getInstance()->getPlugin(ss(uuid));
	if(plugin.uuid.empty()) {
		return;
	}
	if(plugin.settings.empty()) {
		QMessageBox::information(parent, QStringLiteral(APPNAME), tr("%1 has no settings of its own").arg(qs(plugin.name)));
		return;
	}
	PluginSettingsDialog(parent, plugin).exec();
}

void PluginActions::enable(const QString& uuid, QWidget* parent) {
	try {
		PluginManager::getInstance()->enablePlugin(ss(uuid));
	} catch(const Exception& e) {
		QMessageBox::critical(parent, qs(PluginManager::getInstance()->getPlugin(ss(uuid)).name),
			tr("Cannot enable the plugin:") + QStringLiteral("\n\n") + qs(e.getError()));
	}
}

void PluginActions::disable(const QString& uuid) {
	PluginManager::getInstance()->disablePlugin(ss(uuid));
}

QString PluginActions::stateText(const PluginInfo& plugin) {
	switch(plugin.state) {
	case PluginState::Running:
		return plugin.restartPending ? tr("Running; an update starts after a restart") : tr("Running");
	case PluginState::Starting:
		return tr("Starting");
	case PluginState::Stopping:
		return tr("Stopping");
	case PluginState::Failed:
		return plugin.error.empty() ? tr("Could not start") : tr("Could not start") + QStringLiteral(": ") + qs(plugin.error);
	case PluginState::Quarantined:
		return tr("Stopped after it crashed the program; enable it to try again");
	default:
		if(!plugin.enabled) {
			return tr("Disabled");
		}
		return plugin.restartPending ? tr("Updated; starts after a restart") : tr("Stopped");
	}
}

QString PluginActions::menuLabel(const PluginInfo& plugin) {
	QString label = qs(plugin.name);
	if(plugin.state == PluginState::Failed) {
		label += QStringLiteral(" (") + tr("failed") + QLatin1Char(')');
	} else if(plugin.state == PluginState::Quarantined) {
		label += QStringLiteral(" (") + tr("stopped after a crash") + QLatin1Char(')');
	} else if(!plugin.enabled) {
		label += QStringLiteral(" (") + tr("disabled") + QLatin1Char(')');
	} else if(plugin.restartPending) {
		label += QStringLiteral(" (") + tr("starts after a restart") + QLatin1Char(')');
	}
	return label;
}

} // namespace nox
