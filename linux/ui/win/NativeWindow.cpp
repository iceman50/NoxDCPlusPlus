/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "NativeWindow.h"

namespace nox {

NativeWindow& NativeWindow::instance() {
	// It is there until the program ends: Windows takes it away then.
	static auto* const only = new NativeWindow;
	return *only;
}

const wchar_t* NativeWindow::className() {
	return L"NoxDCPlusPlusQt";
}

NativeWindow::NativeWindow() {
	WNDCLASSEXW type = {};
	type.cbSize = sizeof(type);
	type.lpfnWndProc = &NativeWindow::procedure;
	type.hInstance = ::GetModuleHandleW(nullptr);
	type.lpszClassName = className();
	::RegisterClassExW(&type);
	// Not a window for messages only: those are not told of the end of the session, and other programs do not find them.
	window = ::CreateWindowExW(WS_EX_TOOLWINDOW, className(), L"NoxDC++", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, type.hInstance, nullptr);
	if(window) {
		::SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
	}
}

void NativeWindow::on(UINT message, Handler handler) {
	if(handler) {
		handlers[message] = std::move(handler);
	} else {
		handlers.erase(message);
	}
}

LRESULT CALLBACK NativeWindow::procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
	auto* const self = reinterpret_cast<NativeWindow*>(::GetWindowLongPtrW(window, GWLP_USERDATA));
	if(self) {
		const auto found = self->handlers.find(message);
		if(found != self->handlers.end()) {
			// (A copy: the handler may take itself away.)
			const auto handler = found->second;
			return handler(wParam, lParam);
		}
	}
	if(message == WM_CLOSE) {
		// (Windows would take the window away. What it means for the program is up to the program: Platform.cpp.)
		return 0;
	}
	return ::DefWindowProcW(window, message, wParam, lParam);
}

} // namespace nox
