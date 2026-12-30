/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// A window that is never shown, for what Windows and other programs tell a program by way of its windows: the end of the session,
// the lock of the screen, the links of a copy that is started later. It belongs to the thread of the interface, whose event loop
// handles its messages.

#pragma once

#include <functional>
#include <map>

#include <dcpp/core/header/w.h>

namespace nox {

class NativeWindow {
public:
	/** Gets a message; what it returns goes to who sent it. */
	typedef std::function<LRESULT (WPARAM, LPARAM)> Handler;

	/** The one of the program, made when it is asked for first. */
	static NativeWindow& instance();
	/** The name of its class, by which a copy of the program finds the window of another one. */
	static const wchar_t* className();

	/** Null when Windows did not make one (it is out of them). */
	HWND handle() const { return window; }

	/** Has a message handled, instead of what was set for it before; null: as Windows does it. */
	void on(UINT message, Handler handler);

private:
	NativeWindow();
	static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

	HWND window = nullptr;
	std::map<UINT, Handler> handlers;
};

} // namespace nox
