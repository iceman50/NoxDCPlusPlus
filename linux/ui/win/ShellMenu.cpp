/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../Core.h"

#include "ShellMenu.h"

#include "../Paths.h"

#include <shellapi.h>
#include <shlobj.h>

#include <QCoreApplication>
#include <QMenu>
#include <QPointer>
#include <QTimer>
#include <QWidget>

namespace nox {

namespace shellmenu {

namespace {

/** The numbers of the items. */
constexpr UINT first = 1, last = 0x7FFF;

/** The menu of a file or a folder; `valid` when there is one. */
class ShellItem {
public:
	explicit ShellItem(const QString& path) {
		const auto native = systemPath(path);
		PIDLIST_ABSOLUTE item = nullptr;
		if(FAILED(::SHParseDisplayName(reinterpret_cast<const wchar_t*>(native.utf16()), nullptr, &item, 0, nullptr))) {
			return;
		}
		IShellFolder* folder = nullptr;
		PCUITEMID_CHILD child = nullptr;
		if(SUCCEEDED(::SHBindToParent(item, IID_PPV_ARGS(&folder), &child))) {
			void* found = nullptr;
			if(SUCCEEDED(folder->GetUIObjectOf(nullptr, 1, &child, IID_IContextMenu, nullptr, &found))) {
				menu = static_cast<IContextMenu*>(found);
			}
			folder->Release();
		}
		::CoTaskMemFree(item);
		if(!menu) {
			return;
		}
		popup = ::CreatePopupMenu();
		if(popup) {
			const UINT more = ::GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0;
			valid = SUCCEEDED(menu->QueryContextMenu(popup, 0, first, last, CMF_NORMAL | CMF_EXPLORE | more));
		}
	}
	~ShellItem() {
		if(popup) {
			::DestroyMenu(popup);
		}
		if(menu) {
			menu->Release();
		}
	}
	Q_DISABLE_COPY(ShellItem)

	bool valid = false;
	IContextMenu* menu = nullptr;
	HMENU popup = nullptr;
};

/** The items of other programs are drawn, and their submenus filled, by those programs, when they are told of the messages. */
LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
	auto* const menu = reinterpret_cast<IContextMenu*>(::GetWindowLongPtrW(window, GWLP_USERDATA));
	if(menu && (message == WM_INITMENUPOPUP || message == WM_DRAWITEM || message == WM_MEASUREITEM || message == WM_MENUCHAR)) {
		LRESULT result = 0;
		bool handled = false;
		IContextMenu3* three = nullptr;
		IContextMenu2* two = nullptr;
		if(SUCCEEDED(menu->QueryInterface(IID_PPV_ARGS(&three)))) {
			handled = three->HandleMenuMsg2(message, wParam, lParam, &result) == S_OK;
			three->Release();
		} else if(message != WM_MENUCHAR && SUCCEEDED(menu->QueryInterface(IID_PPV_ARGS(&two)))) {
			handled = two->HandleMenuMsg(message, wParam, lParam) == S_OK;
			two->Release();
		}
		if(handled) {
			return message == WM_DRAWITEM || message == WM_MEASUREITEM ? TRUE : result;
		}
	}
	return ::DefWindowProcW(window, message, wParam, lParam);
}

/** The window that gets the messages of the menu while it is open. */
HWND createOwner(IContextMenu* menu) {
	const auto name = L"NoxDCPlusPlusQtMenu";
	WNDCLASSEXW type = {};
	type.cbSize = sizeof(type);
	type.lpfnWndProc = &procedure;
	type.hInstance = ::GetModuleHandleW(nullptr);
	type.lpszClassName = name;
	::RegisterClassExW(&type);
	const auto window = ::CreateWindowExW(WS_EX_TOOLWINDOW, name, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, type.hInstance, nullptr);
	if(window) {
		::SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(menu));
	}
	return window;
}

/** The window for the questions that may come (whether to delete, for one). */
HWND windowOf(QWidget* parent) {
	const auto handle = parent ? reinterpret_cast<HWND>(parent->window()->internalWinId()) : nullptr;
	return ::IsWindow(handle) ? handle : nullptr;
}

} // unnamed namespace

bool show(const QString& path, QWidget* parent) {
	const QPointer<QWidget> asked(parent);
	const ShellItem item(path);
	if(!item.valid) {
		return false;
	}
	const auto owner = createOwner(item.menu);
	if(!owner) {
		return false;
	}
	POINT at = {};
	::GetCursorPos(&at);
	// (A menu goes when something else is clicked only while its window has the front.)
	::SetForegroundWindow(owner);
	const auto chosen = static_cast<UINT>(::TrackPopupMenuEx(item.popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, owner, nullptr));
	if(asked && windowOf(asked)) {
		::SetForegroundWindow(windowOf(asked));
	}
	if(chosen >= first && chosen <= last) {
		CMINVOKECOMMANDINFOEX what = {};
		what.cbSize = sizeof(what);
		what.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
		what.hwnd = asked ? windowOf(asked) : nullptr;
		what.lpVerb = MAKEINTRESOURCEA(chosen - first);
		what.lpVerbW = MAKEINTRESOURCEW(chosen - first);
		what.nShow = SW_SHOWNORMAL;
		what.ptInvoke = at;
		item.menu->InvokeCommand(reinterpret_cast<CMINVOKECOMMANDINFO*>(&what));
	}
	::SetWindowLongPtrW(owner, GWLP_USERDATA, 0);
	::DestroyWindow(owner);
	return true;
}

int count(const QString& path) {
	const ShellItem item(path);
	return item.valid ? ::GetMenuItemCount(item.popup) : -1;
}

void add(QMenu* menu, const QStringList& paths, QWidget* parent) {
	if(paths.isEmpty()) {
		return;
	}
	const auto addItem = [parent](QMenu* to, const QString& text, const QString& path) {
		const QPointer<QWidget> asked(parent);
		to->addAction(text, to, [asked, path] {
			// Once the menu this was chosen in is gone.
			QTimer::singleShot(0, qApp, [asked, path] {
				if(asked) {
					shellmenu::show(path, asked);
				}
			});
		});
	};
	menu->addSeparator();
	if(paths.size() == 1) {
		addItem(menu, QMenu::tr("Shell menu"), paths.front());
		return;
	}
	auto* sub = menu->addMenu(QMenu::tr("Shell menus"));
	for(const auto& path: paths) {
		addItem(sub, QString(path).replace(QLatin1Char('&'), QStringLiteral("&&")), path);
	}
}

} // namespace shellmenu

} // namespace nox
