/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Taskbar.h"

#include "../settings/Icons.h"

#include <algorithm>

#include <dwmapi.h>
#include <shobjidl.h>

#include <QApplication>
#include <QImage>
#include <QPixmap>
#include <QPointer>
#include <QTabBar>
#include <QTabWidget>
#include <QWidget>

namespace nox {

namespace {

const wchar_t* previewClass() {
	return L"NoxDCPlusPlusQtTab";
}

const wchar_t* wide(const QString& text) {
	return reinterpret_cast<const wchar_t*>(text.utf16());
}

/** An icon of the program in the size of the small icons, for Windows; the caller destroys it. */
HICON smallIcon(const QIcon& icon) {
	const int size = ::GetSystemMetrics(SM_CXSMICON);
	auto image = icon.pixmap(QSize(size, size), 1.0).toImage();
	return image.isNull() ? nullptr : image.toHICON();
}

/** The picture as the window manager takes it; the caller deletes it. Null when there is no memory. */
HBITMAP bitmapOf(const QImage& picture) {
	const auto image = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	if(image.isNull()) {
		return nullptr;
	}
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(info.bmiHeader);
	info.bmiHeader.biWidth = image.width();
	info.bmiHeader.biHeight = -image.height(); // from the top
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;
	void* bits = nullptr;
	const auto bitmap = ::CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
	if(bitmap && bits) {
		const auto line = static_cast<qsizetype>(image.width()) * 4;
		for(int y = 0; y < image.height(); ++y) {
			std::copy_n(image.constScanLine(y), line, static_cast<uchar*>(bits) + y * line);
		}
	}
	return bitmap;
}

} // unnamed namespace

struct Taskbar::Preview {
	Taskbar* owner = nullptr;
	QPointer<QWidget> page;
	HWND window = nullptr;
	HICON icon = nullptr;
	QString text;
	qint64 iconKey = 0;
	/** Windows has a picture of it. */
	bool shown = false;
};

Taskbar::Taskbar(QWidget* window, QTabWidget* tabs) : QObject(window), window(window), tabs(tabs) {
	// (Qt has started COM in this thread for its own windows, but not where it shows none, as in the self-test.)
	started = SUCCEEDED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));

	WNDCLASSEXW type = {};
	type.cbSize = sizeof(type);
	type.lpfnWndProc = &Taskbar::procedure;
	type.hInstance = ::GetModuleHandleW(nullptr);
	type.lpszClassName = previewClass();
	::RegisterClassExW(&type);

	changes.setSingleShot(true);
	changes.setInterval(0);
	connect(&changes, &QTimer::timeout, this, &Taskbar::follow);
	old.setSingleShot(true);
	old.setInterval(3000);
	connect(&old, &QTimer::timeout, this, [this] {
		for(const auto& preview: previewed) {
			if(preview->shown) {
				preview->shown = false;
				::DwmInvalidateIconicBitmaps(preview->window);
			}
		}
	});
	connect(tabs, &QTabWidget::currentChanged, this, &Taskbar::update);
	connect(tabs->tabBar(), &QTabBar::tabMoved, this, &Taskbar::update);
}

Taskbar::~Taskbar() {
	for(auto& preview: previewed) {
		remove(*preview);
	}
	previewed.clear();
	if(list) {
		list->Release();
	}
	if(started) {
		::CoUninitialize();
	}
}

UINT Taskbar::buttonMessage() {
	static const UINT message = ::RegisterWindowMessageW(L"TaskbarButtonCreated");
	return message;
}

HWND Taskbar::host() const {
	if(pretended) {
		return pretended;
	}
	const auto handle = reinterpret_cast<HWND>(window->internalWinId());
	return ::IsWindow(handle) ? handle : nullptr;
}

bool Taskbar::reach() {
	// A new one for each new button: when the program started there may have been no taskbar, and the one of before may be gone.
	if(list) {
		list->Release();
		list = nullptr;
	}
	if(FAILED(::CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&list)))) {
		list = nullptr;
	}
	if(list && FAILED(list->HrInit())) {
		list->Release();
		list = nullptr;
	}
	return list;
}

void Taskbar::buttonCreated() {
	// (Not now: this may come while a call of the taskbar is waited for.)
	fresh = true;
	update();
}

void Taskbar::setAway(bool now) {
	away = now;
	mark();
}

void Taskbar::mark() {
	if(!list || !ready) {
		return;
	}
	const auto icon = smallIcon(resIcon(away ? "BallRed" : "BallGreen"));
	list->SetOverlayIcon(host(), icon, wide(away ? tr("Away") : tr("Available")));
	if(icon) {
		::DestroyIcon(icon);
	}
}

void Taskbar::setLocked(bool now) {
	locked = now;
	// (At once: a program that is locked may be minimized in the next moment, and its previews be looked at.)
	follow();
}

void Taskbar::update() {
	if(!changes.isActive()) {
		changes.start();
	}
}

std::vector<HWND> Taskbar::previews() const {
	std::vector<HWND> windows;
	for(const auto& preview: previewed) {
		windows.push_back(preview->window);
	}
	return windows;
}

void Taskbar::follow() {
	const auto main = host();
	if((!ready && !fresh) || !main) {
		return;
	}
	if(working) {
		update();
		return;
	}
	working = true;

	if(fresh) {
		// The taskbar has forgotten what it knew of the window before.
		fresh = false;
		for(auto& preview: previewed) {
			remove(*preview);
		}
		previewed.clear();
		ready = reach();
		mark();
	}
	if(!ready) {
		working = false;
		return;
	}

	// The pages that are gone.
	std::vector<QWidget*> pages;
	for(int i = 0; !locked && i < tabs->count(); ++i) {
		pages.push_back(tabs->widget(i));
	}
	previewed.erase(std::remove_if(previewed.begin(), previewed.end(), [&](std::unique_ptr<Preview>& preview) {
		if(preview->page && std::find(pages.begin(), pages.end(), preview->page) != pages.end()) {
			return false;
		}
		remove(*preview);
		return true;
	}), previewed.end());

	// The new ones, at the end; then all of them in the order of the tabs.
	bool moved = false;
	for(auto* page: pages) {
		if(std::any_of(previewed.begin(), previewed.end(), [&](const auto& preview) { return preview->page == page; })) {
			continue;
		}
		auto preview = std::make_unique<Preview>();
		preview->owner = this;
		preview->page = page;
		preview->window = ::CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, previewClass(), L"", WS_POPUP | WS_CAPTION | WS_SYSMENU,
			-32000, -32000, 10, 10, nullptr, nullptr, ::GetModuleHandleW(nullptr), nullptr);
		if(!preview->window) {
			// (There are no more windows: the others go on without this one.)
			continue;
		}
		::SetWindowLongPtrW(preview->window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(preview.get()));
		// The desktop asks for the pictures, also when this program has more rights than it.
		::ChangeWindowMessageFilterEx(preview->window, WM_DWMSENDICONICTHUMBNAIL, MSGFLT_ALLOW, nullptr);
		::ChangeWindowMessageFilterEx(preview->window, WM_DWMSENDICONICLIVEPREVIEWBITMAP, MSGFLT_ALLOW, nullptr);
		const BOOL on = TRUE;
		::DwmSetWindowAttribute(preview->window, DWMWA_FORCE_ICONIC_REPRESENTATION, &on, sizeof(on));
		::DwmSetWindowAttribute(preview->window, DWMWA_HAS_ICONIC_BITMAP, &on, sizeof(on));
		list->RegisterTab(preview->window, main);
		list->SetTabOrder(preview->window, nullptr);
		previewed.push_back(std::move(preview));
	}
	for(size_t i = 0; i < pages.size(); ++i) {
		const auto found = std::find_if(previewed.begin(), previewed.end(), [&](const auto& preview) { return preview->page == pages[i]; });
		if(found != previewed.end() && static_cast<size_t>(found - previewed.begin()) > i) {
			std::rotate(previewed.begin() + static_cast<std::ptrdiff_t>(i), found, found + 1);
			moved = true;
		}
	}
	if(moved) {
		for(size_t i = previewed.size(); i-- > 0; ) {
			list->SetTabOrder(previewed[i]->window, i + 1 < previewed.size() ? previewed[i + 1]->window : nullptr);
		}
	}

	// Their names and icons, and the one in front.
	for(const auto& preview: previewed) {
		const int tab = tabs->indexOf(preview->page);
		const auto text = tabs->tabText(tab);
		if(text != preview->text) {
			preview->text = text;
			::SetWindowTextW(preview->window, wide(text));
		}
		const auto icon = tabs->tabIcon(tab);
		if(icon.cacheKey() != preview->iconKey) {
			preview->iconKey = icon.cacheKey();
			const auto next = smallIcon(icon);
			::SendMessageW(preview->window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(next));
			if(preview->icon) {
				::DestroyIcon(preview->icon);
			}
			preview->icon = next;
		}
		if(preview->page == tabs->currentWidget() && preview->window != front) {
			front = preview->window;
			list->SetTabActive(front, main, 0);
		}
	}
	working = false;
}

void Taskbar::remove(Preview& preview) {
	if(preview.window == front) {
		front = nullptr;
	}
	if(list && ready) {
		list->UnregisterTab(preview.window);
		// (Its button too, if Windows had made one: it would stay there without a window.)
		list->DeleteTab(preview.window);
	}
	::SetWindowLongPtrW(preview.window, GWLP_USERDATA, 0);
	::DestroyWindow(preview.window);
	preview.window = nullptr;
	if(preview.icon) {
		::DestroyIcon(preview.icon);
		preview.icon = nullptr;
	}
}

QImage Taskbar::picture(QWidget* page, const QTabWidget* tabs) {
	auto* const front = tabs->currentWidget();
	if(page != front && front && page->size() != front->size()) {
		// The pages behind the one in front get their size when they are shown.
		page->resize(front->size());
	}
	auto image = page->grab().toImage();
	image.setDevicePixelRatio(1);
	return image;
}

void Taskbar::sendThumbnail(Preview& preview, int width, int height) {
	if(!preview.page || locked || width <= 0 || height <= 0) {
		return;
	}
	auto image = picture(preview.page, tabs);
	if(image.width() > width || image.height() > height) {
		// (Windows takes none that is larger than what it asked for.)
		image = image.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	}
	if(const auto bitmap = bitmapOf(image)) {
		::DwmSetIconicThumbnail(preview.window, bitmap, 0);
		::DeleteObject(bitmap);
		preview.shown = true;
		old.start();
	}
}

void Taskbar::sendPeek(Preview& preview) {
	auto* const front = tabs->currentWidget();
	if(!preview.page || !front || locked) {
		return;
	}
	if(const auto bitmap = bitmapOf(picture(preview.page, tabs))) {
		// Where the tabs are in the window, in pixels of the screen.
		const auto place = front->mapTo(window, QPoint(0, 0)) * window->devicePixelRatio();
		POINT offset = { place.x(), place.y() };
		::DwmSetIconicLivePreviewBitmap(preview.window, bitmap, &offset, 0);
		::DeleteObject(bitmap);
		preview.shown = true;
		old.start();
	}
}

LRESULT CALLBACK Taskbar::procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
	auto* const preview = reinterpret_cast<Preview*>(::GetWindowLongPtrW(window, GWLP_USERDATA));
	if(!preview) {
		return ::DefWindowProcW(window, message, wParam, lParam);
	}
	auto* const self = preview->owner;
	const QPointer<QWidget> page = preview->page;

	switch(message) {
	case WM_ACTIVATE:
		if(LOWORD(wParam) == WA_ACTIVE && page) {
			// (Now, while this program has the front and may give it to its window.)
			Q_EMIT self->activated(page);
		}
		return 0;
	case WM_CLOSE:
		// Later: a question may come of it, and the preview goes with the tab.
		QMetaObject::invokeMethod(self, [self, page] {
			if(page) {
				Q_EMIT self->closeRequested(page);
			}
		}, Qt::QueuedConnection);
		return 0;
	case WM_SYSCOMMAND:
		if((wParam & 0xFFF0) != SC_CLOSE) {
			// What the menu of the preview has (minimize, maximize...) is meant for the window.
			return ::SendMessageW(self->host(), WM_SYSCOMMAND, wParam, lParam);
		}
		break;
	case WM_DWMSENDICONICTHUMBNAIL:
		self->sendThumbnail(*preview, HIWORD(lParam), LOWORD(lParam));
		return 0;
	case WM_DWMSENDICONICLIVEPREVIEWBITMAP:
		self->sendPeek(*preview);
		return 0;
	default:
		break;
	}
	return ::DefWindowProcW(window, message, wParam, lParam);
}

} // namespace nox
