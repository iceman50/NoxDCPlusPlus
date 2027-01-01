/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The end of the session and the lock of the screen, as Windows tells them: by messages to the windows of the program.

#include "../SessionEnd.h"
#include "../SessionLock.h"

#include "NativeWindow.h"

#include <wtsapi32.h>

#include <QCoreApplication>

namespace nox {

SessionEnd::SessionEnd(QObject* parent) : QObject(parent) {
}

SessionEnd::~SessionEnd() {
	NativeWindow::instance().on(WM_ENDSESSION, nullptr);
}

void SessionEnd::start() {
	// Windows sends the message to one window after the other, and ends the program when the last one has returned from it. Qt ends
	// the program by itself when its first window gets it, so everything is saved at the first one, whichever that is.
	QCoreApplication::instance()->installNativeEventFilter(this);
	NativeWindow::instance().on(WM_ENDSESSION, [this](WPARAM ends, LPARAM) -> LRESULT {
		if(ends) {
			tell();
		}
		return 0;
	});
}

bool SessionEnd::nativeEventFilter(const QByteArray&, void* message, qintptr*) {
	const auto* const event = static_cast<const MSG*>(message);
	if(event->message == WM_ENDSESSION && event->wParam) {
		tell();
	}
	return false;
}

void SessionEnd::tell() {
	if(!told) {
		told = true;
		Q_EMIT ending();
	}
}

SessionLock::SessionLock(QObject* parent) : QObject(parent) {
}

SessionLock::~SessionLock() {
	if(registered) {
		NativeWindow::instance().on(WM_WTSSESSION_CHANGE, nullptr);
		::WTSUnRegisterSessionNotification(NativeWindow::instance().handle());
	}
}

void SessionLock::start() {
	auto& window = NativeWindow::instance();
	if(registered || !window.handle() || !::WTSRegisterSessionNotification(window.handle(), NOTIFY_FOR_THIS_SESSION)) {
		return;
	}
	registered = true;
	window.on(WM_WTSSESSION_CHANGE, [this](WPARAM what, LPARAM) -> LRESULT {
		if(what == WTS_SESSION_LOCK || what == WTS_SESSION_UNLOCK) {
			activeChanged(what == WTS_SESSION_LOCK);
		}
		return 0;
	});
}

void SessionLock::activeChanged(bool active) {
	if(active != locked) {
		locked = active;
		Q_EMIT lockedChanged(locked);
	}
}

} // namespace nox
