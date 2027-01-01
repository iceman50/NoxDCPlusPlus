/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "CrashSmoke.h"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <stdexcept>
#include <utility>

#include <dcpp/core/thread/Thread.h>

namespace nox {

namespace {

// (What the compiler cannot know, so that it does not see what is coming.)
volatile int zero = 0;
void (*volatile nowhere)() = nullptr;

[[gnu::noinline]] int fillStack(int depth) {
	volatile char space[256];
	space[depth % 256] = 1;
	return depth < zero ? 0 : fillStack(depth + 1) + space[0];
}

[[gnu::noinline]] void damageHeap() {
	void* volatile block = std::malloc(4000);
	std::free(block);
	std::free(block);
}

[[gnu::noinline]] void throwError() {
	throw std::runtime_error("a crash on purpose");
}

[[gnu::noinline]] void throwWhereNoneMayLeave() noexcept {
	throwError();
}

[[gnu::noinline]] void divide() {
	std::fprintf(stderr, "%d\n", 1000 / zero);
}

#ifdef _WIN32

LRESULT CALLBACK crashingProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
	if(message == WM_WINDOWPOSCHANGING) {
		*reinterpret_cast<volatile int*>(static_cast<intptr_t>(zero)) = 1;
	}
	return ::DefWindowProcW(window, message, wParam, lParam);
}

/** Windows itself calls the function of a window that is moved. */
[[gnu::noinline]] void crashInCallback() {
	WNDCLASSW type = {};
	type.lpfnWndProc = crashingProcedure;
	type.hInstance = ::GetModuleHandleW(nullptr);
	type.lpszClassName = L"NoxDCPlusPlusQtSmokeCrash";
	::RegisterClassW(&type);
	const auto window = ::CreateWindowExW(0, type.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, type.hInstance, nullptr);
	::SetWindowPos(window, nullptr, 5, 5, 20, 20, SWP_NOZORDER | SWP_NOACTIVATE);
}

#endif

/** A thread as the core has them. */
class CrashingThread : public dcpp::Thread {
public:
	explicit CrashingThread(std::function<void ()> what) : what(std::move(what)) { }

private:
	int run() override {
		what();
		return 0;
	}

	const std::function<void ()> what;
};

} // unnamed namespace

void crashSmoke(const QString& kind) {
	const auto name = kind.section(QLatin1Char('-'), 0, 0);
	std::function<void ()> what;
	if(name == QLatin1String("stack")) {
		what = [] { std::fprintf(stderr, "%d\n", fillStack(0)); };
	} else if(name == QLatin1String("heap")) {
		what = damageHeap;
	} else if(name == QLatin1String("throw")) {
		what = throwError;
	} else if(name == QLatin1String("terminate")) {
		what = throwWhereNoneMayLeave;
	} else if(name == QLatin1String("fatal")) {
		what = [] { qFatal("%s", "a crash on purpose"); };
	} else if(name == QLatin1String("abort")) {
		what = [] { std::abort(); };
	} else if(name == QLatin1String("nowhere")) {
		what = [] { nowhere(); };
	} else if(name == QLatin1String("divide")) {
		what = divide;
#ifdef _WIN32
	} else if(name == QLatin1String("callback")) {
		what = crashInCallback;
#endif
	} else {
		std::fprintf(stderr, "noxdcpp: there is no crash \"%s\"\n", qPrintable(kind));
		std::exit(3);
	}
	if(kind.endsWith(QLatin1String("-thread"))) {
		CrashingThread thread(what);
		thread.start();
		thread.join();
	} else {
		what();
	}
	// Nothing happened: the test hears of it.
	std::fprintf(stderr, "noxdcpp: \"%s\" was no crash\n", qPrintable(kind));
	std::fflush(stderr);
	std::_Exit(4);
}

} // namespace nox
