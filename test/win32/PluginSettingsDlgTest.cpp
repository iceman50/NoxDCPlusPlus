// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
// The settings dialog of a plugin: with more settings than fit on the screen, it is no taller than nine tenths of
// the screen, the settings scroll (never sideways), the buttons stay in sight, and a setting the focus comes to is
// scrolled into sight; with a few settings, nothing scrolls. Every setting has a tooltip with its own help, and a long
// help takes several lines.
#include "stdafx.h"
#include <win32/SingleInstance.h>
#include <win32/plugins/PluginSettingsDlg.h>
#include <win32/util/UiServices.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/localization/ResourceManager.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>
#include <dwt/widgets/CheckBox.h>
#include <dwt/widgets/ScrolledContainer.h>
#include <dwt/widgets/TextBox.h>
#include <dwt/widgets/ToolTip.h>
#include <dwt/widgets/Window.h>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

const UINT SingleInstance::WMU_WHERE_ARE_YOU = WM_APP + 181;

namespace {

void check(bool condition, const char* message) {
	if(!condition) throw std::runtime_error(message);
}

BOOL CALLBACK collect(HWND window, LPARAM data) {
	reinterpret_cast<std::vector<HWND>*>(data)->push_back(window);
	return TRUE;
}

/** Where a window is, in the client coordinates of another. */
RECT placeIn(HWND window, HWND other) {
	RECT rect {};
	GetWindowRect(window, &rect);
	MapWindowPoints(HWND_DESKTOP, other, reinterpret_cast<POINT*>(&rect), 2);
	return rect;
}

bool inSight(HWND window, HWND scroller) {
	RECT client {};
	GetClientRect(scroller, &client);
	const auto rect = placeIn(window, scroller);
	return rect.top >= 0 && rect.bottom <= client.bottom;
}

/** The help of a setting of the probe: a text of its own, and a long one for the last setting. */
std::string helpOf(int setting, int count) {
	auto help = "Help of setting " + std::to_string(setting);
	if(setting == count - 1) {
		for(int i = 0; i < 60; ++i)
			help += " and more";
	}
	return help;
}

dcpp::PluginInfo probe(int count) {
	dcpp::PluginInfo info;
	info.uuid = "{11111111-2222-4333-8444-555555555555}";
	info.name = "Probe";
	for(int i = 0; i < count; ++i) {
		info.settings.emplace_back();
		auto& decl = info.settings.back();
		decl.key = "s" + std::to_string(i);
		decl.type = i % 3 == 0 ? "bool" : "string";
		decl.label = "Setting " + std::to_string(i);
		decl.help = helpOf(i, count);
	}
	return info;
}

/** Give a control the focus, or tell it that it has it when a hidden dialog cannot take the focus. */
void focus(HWND control) {
	SetFocus(control);
	if(GetFocus() != control)
		SendMessage(control, WM_SETFOCUS, 0, 0);
}

BOOL CALLBACK findTip(HWND window, LPARAM data) {
	auto& found = *reinterpret_cast<std::pair<HWND, dwt::ToolTip*>*>(data);
	auto tip = dwt::hwnd_cast<dwt::ToolTip*>(window);
	if(tip && GetWindow(window, GW_OWNER) == found.first && tip->getToolCount() > 0)
		found.second = tip;
	return TRUE;
}

/** What the tooltip shows for a control: asked the way the tooltip itself asks for it. */
std::wstring tipText(dwt::ToolTip* tip, HWND dialog, HWND control) {
	std::vector<wchar_t> text(4096);
	TOOLINFO info { sizeof(TOOLINFO), TTF_IDISHWND, dialog, reinterpret_cast<UINT_PTR>(control) };
	info.lpszText = text.data();
	tip->sendMessage(TTM_GETTEXT, text.size(), reinterpret_cast<LPARAM>(&info));
	return text.data();
}

/** How large the tooltip is with a text: it is shown with it for a moment, off the screen. */
SIZE shownSize(dwt::ToolTip* tip, HWND dialog, std::wstring text) {
	TOOLINFO info { sizeof(TOOLINFO), TTF_TRACK | TTF_ABSOLUTE, dialog, 1 };
	info.lpszText = &text[0];
	tip->sendMessage(TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&info));
	tip->sendMessage(TTM_TRACKPOSITION, 0, MAKELPARAM(-20000, -20000));
	tip->sendMessage(TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&info));
	RECT rect {};
	GetWindowRect(tip->handle(), &rect);
	tip->sendMessage(TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&info));
	tip->sendMessage(TTM_DELTOOL, 0, reinterpret_cast<LPARAM>(&info));
	return { rect.right - rect.left, rect.bottom - rect.top };
}

/** Every setting has its own help in its tooltip, whichever was asked for before; a long one is wrapped. */
void tooltips(HWND dialog, const std::vector<HWND>& settings, int count) {
	std::pair<HWND, dwt::ToolTip*> found { dialog, nullptr };
	EnumThreadWindows(GetCurrentThreadId(), findTip, reinterpret_cast<LPARAM>(&found));
	auto tip = found.second;
	check(tip, "The settings dialog has no tooltip");
	check(static_cast<int>(settings.size()) == count, "The settings dialog lacks a control of a setting");
	for(int round = 0; round < 2; ++round) {
		for(int i = 0; i < count; ++i) {
			const auto text = tipText(tip, dialog, settings[static_cast<size_t>(i)]);
			if(text != Text::toT(helpOf(i, count)))
				throw std::runtime_error("The tooltip of setting " + std::to_string(i) + " shows: " + Text::fromT(text).substr(0, 60));
		}
	}

	RECT bounds {};
	GetWindowRect(dialog, &bounds);
	const auto one = shownSize(tip, dialog, tipText(tip, dialog, settings.front()));
	const auto many = shownSize(tip, dialog, tipText(tip, dialog, settings.back()));
	if(one.cy <= 0 || many.cy <= one.cy * 2 || many.cx > bounds.right - bounds.left)
		throw std::runtime_error("A long help is not wrapped to the width of the dialog: " + std::to_string(many.cx) + "x" +
			std::to_string(many.cy) + ", a short one is " + std::to_string(one.cx) + "x" + std::to_string(one.cy));
}

void settingsDialog(dwt::Window* window, int count) {
	PluginSettingsDlg dialog(window, probe(count));
	dialog.create(dwt::ModalDialog::Seed(dwt::Point(460, 0)));

	std::vector<HWND> children;
	EnumChildWindows(dialog.handle(), collect, reinterpret_cast<LPARAM>(&children));
	std::vector<HWND> settings;
	HWND scroller = nullptr, ok = nullptr, cancel = nullptr, first = nullptr, last = nullptr;
	for(auto child : children) {
		if(dwt::hwnd_cast<dwt::ScrolledContainer*>(child)) scroller = child;
		if(GetDlgCtrlID(child) == IDOK) ok = child;
		if(GetDlgCtrlID(child) == IDCANCEL) cancel = child;
		if(!first && dwt::hwnd_cast<dwt::CheckBox*>(child)) first = child;
		if(dwt::hwnd_cast<dwt::TextBox*>(child)) last = child;
		if(dwt::hwnd_cast<dwt::CheckBox*>(child) || dwt::hwnd_cast<dwt::TextBox*>(child)) settings.push_back(child);
	}
	check(scroller && ok && cancel && first && last, "The settings dialog lacks its scroller, its buttons or its fields");

	tooltips(dialog.handle(), settings, count);

	RECT bounds {};
	GetWindowRect(dialog.handle(), &bounds);
	const auto screen = window->getDesktopSize();
	check(bounds.bottom - bounds.top <= screen.height() * 9 / 10, "The settings dialog is taller than nine tenths of the screen");

	RECT client {};
	GetClientRect(dialog.handle(), &client);
	for(auto button : { ok, cancel }) {
		const auto rect = placeIn(button, dialog.handle());
		check(rect.left >= 0 && rect.top >= 0 && rect.right <= client.right && rect.bottom <= client.bottom && rect.bottom > rect.top,
			"A button of the settings dialog is out of sight");
	}

	const auto style = GetWindowLongPtr(scroller, GWL_STYLE);
	check(!(style & WS_HSCROLL), "The settings scroll sideways");
	SCROLLINFO info { sizeof(SCROLLINFO), SIF_ALL };
	GetScrollInfo(scroller, SB_VERT, &info);
	const bool scrolls = (style & WS_VSCROLL) && info.nMax + 1 > static_cast<int>(info.nPage);
	if(count < 10) {
		check(!scrolls, "A few settings scroll");
		check(inSight(last, scroller), "A setting of a short dialog is out of sight");
	} else {
		check(scrolls, "More settings than fit on the screen do not scroll");
		check(info.nPos == 0, "The settings do not start at the top");
		check(!inSight(last, scroller), "The last of many settings is in sight from the start");
		// The focus moving to the last setting brings it into sight, with its name (the group around it).
		focus(last);
		check(inSight(last, scroller) && inSight(GetParent(last), scroller), "The setting the focus came to is out of sight");
		check(GetScrollPos(scroller, SB_VERT) > 0, "The settings did not scroll to the focus");
		// And back to the first.
		focus(first);
		check(inSight(first, scroller) && GetScrollPos(scroller, SB_VERT) == 0, "The first setting is out of sight again");
	}
	DestroyWindow(dialog.handle());
}

}

int dwtMain(dwt::Application&) {
	try {
		// The settings and plugin files go to a folder of the build, not the working folder.
		wchar_t cwd[32768];
		check(GetCurrentDirectoryW(static_cast<DWORD>(std::size(cwd)), cwd) != 0, "Cannot find test workspace");
		const auto directory = Text::fromT(cwd) + "\\build\\plugin-settings-dlg-test\\";
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = directory;
		Util::initialize(paths);
		File::ensureDirectory(directory);
		ResourceManager::newInstance();
		SettingsManager::newInstance();
		PluginManager::newInstance();
		auto window = new dwt::Window();
		auto seed = dwt::Window::Seed();
		seed.style &= ~WS_VISIBLE;
		window->create(seed);
		for(const auto font : { "Segoe UI,-12,400,0,1", "Segoe UI,-24,400,0,1" }) {
			SettingsManager::getInstance()->set(SettingsManager::MAIN_FONT, font);
			UiServices::initFont();
			for(int count : { 2, 60 })
				settingsDialog(window, count);
		}
		DestroyWindow(window->handle());
		PluginManager::deleteInstance();
		SettingsManager::deleteInstance();
		ResourceManager::deleteInstance();
		std::puts("PASS: plugin settings dialog: fits on the screen, scrolls, keeps its buttons in sight, follows the focus, has a tooltip for every setting");
		return 0;
	} catch(const std::exception& e) {
		std::fprintf(stderr, "FAIL: %s\n", e.what());
		return 1;
	}
}
