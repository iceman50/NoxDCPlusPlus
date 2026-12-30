/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The button of the program in the taskbar of Windows, as the program of win32/ has it (dwt/src/Taskbar.cpp): a preview for each tab,
// which shows the tab when it is clicked and has a button to close it, and a mark that says whether the user is available or away.
// Windows shows such previews for windows only, so each tab has one that is never seen and stands for it.

#pragma once

#include <memory>
#include <vector>

#include <QObject>
#include <QTimer>

#include <dcpp/core/header/w.h>

class QImage;
class QTabWidget;
class QWidget;
struct ITaskbarList3;

namespace nox {

class Taskbar : public QObject {
	Q_OBJECT

public:
	/** `window` is the main window, `tabs` are its tabs. */
	Taskbar(QWidget* window, QTabWidget* tabs);
	~Taskbar() override;

	/** The message with which Windows tells a window that it has a button now: also after the taskbar was started again. */
	static UINT buttonMessage();
	/** The window has a (new) button. */
	void buttonCreated();

	/** The mark on the button: a red ball for away, a green one for available. */
	void setAway(bool away);
	/** The tabs have no previews while the program is locked: they show what is in the tabs. */
	void setLocked(bool locked);
	/** The tabs changed (their order, a name, an icon...). The taskbar follows in a moment, once for all that changes together. */
	void update();

	/** The windows that stand for the tabs, in the order of the taskbar (for the self-test). */
	std::vector<HWND> previews() const;
	/** For the self-test: the button of this window is taken for the one of the program. */
	void pretendWindow(HWND window) { pretended = window; }
	/** What a preview shows of a page: all of it, as large as it is on the screen. */
	static QImage picture(QWidget* page, const QTabWidget* tabs);

Q_SIGNALS:
	/** The preview of a page was clicked: it is to be shown. */
	void activated(QWidget* page);
	/** The preview of a page was closed. */
	void closeRequested(QWidget* page);

private:
	struct Preview;

	/** The main window; null when it has none of Windows. */
	HWND host() const;
	/** Gets the object that speaks to the taskbar; false when there is none. */
	bool reach();
	void follow();
	void mark();
	void remove(Preview& preview);
	void sendThumbnail(Preview& preview, int width, int height);
	void sendPeek(Preview& preview);
	static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

	QWidget* const window;
	QTabWidget* const tabs;
	ITaskbarList3* list = nullptr;
	/** COM was started for this. */
	bool started = false;
	/** There is a button. */
	bool ready = false;
	/** There is a new one, which knows nothing of the previews yet. */
	bool fresh = false;
	/** The previews are being changed: Windows may call the program meanwhile. */
	bool working = false;
	bool locked = false;
	bool away = false;
	HWND pretended = nullptr;
	std::vector<std::unique_ptr<Preview>> previewed;
	/** The preview that Windows was told is the one in front. */
	HWND front = nullptr;
	QTimer changes;
	/** Windows keeps the pictures it got: some seconds later it is told that they are old, and asks again when it shows one. */
	QTimer old;
};

} // namespace nox
