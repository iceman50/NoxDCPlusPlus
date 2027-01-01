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

#include <algorithm>
#include <memory>
#include <vector>

#include <shellapi.h>
#include <shlobj.h>

#include <QAction>
#include <QCoreApplication>
#include <QIcon>
#include <QImage>
#include <QMenu>
#include <QPixmap>
#include <QPointer>
#include <QTimer>
#include <QWidget>

namespace nox {

namespace shellmenu {

namespace {

/** The numbers of the items. */
constexpr UINT first = 1, last = 0x7FFF;

/** The largest picture that is taken for the icon of an item. */
constexpr int largest = 256;

/** The items of a file or a folder as Windows has them, in a menu that is never shown. The items of our menu hold it. */
class Source {
public:
	explicit Source(IContextMenu* from) : menu(from) {
		menu->AddRef();
		popup = ::CreatePopupMenu();
		if(popup) {
			const UINT more = ::GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0;
			valid = SUCCEEDED(menu->QueryContextMenu(popup, 0, first, last, CMF_NORMAL | CMF_EXPLORE | more));
		}
	}
	~Source() {
		if(popup) {
			::DestroyMenu(popup);
		}
		menu->Release();
	}
	Q_DISABLE_COPY(Source)

	/** What the window of a menu would be told. The programs the items are from fill their submenus and draw their icons then. */
	void tell(UINT message, WPARAM wParam, LPARAM lParam) const {
		IContextMenu3* three = nullptr;
		IContextMenu2* two = nullptr;
		if(SUCCEEDED(menu->QueryInterface(IID_PPV_ARGS(&three)))) {
			LRESULT result = 0;
			three->HandleMenuMsg2(message, wParam, lParam, &result);
			three->Release();
		} else if(SUCCEEDED(menu->QueryInterface(IID_PPV_ARGS(&two)))) {
			two->HandleMenuMsg(message, wParam, lParam);
			two->Release();
		}
	}

	/** What an item says of itself, for one that has no text because it is drawn by its program. */
	QString help(UINT id) const {
		wchar_t text[256] = {};
		if(id < first || id > last || FAILED(menu->GetCommandString(id - first, GCS_HELPTEXTW, nullptr, reinterpret_cast<char*>(text), 255))) {
			return QString();
		}
		return QString::fromWCharArray(text).replace(QLatin1Char('&'), QStringLiteral("&&"));
	}

	void invoke(UINT id, QWidget* parent) const {
		// The window for the questions that may come.
		const auto window = parent ? reinterpret_cast<HWND>(parent->window()->internalWinId()) : nullptr;
		CMINVOKECOMMANDINFOEX what = {};
		what.cbSize = sizeof(what);
		what.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
		what.hwnd = ::IsWindow(window) ? window : nullptr;
		what.lpVerb = MAKEINTRESOURCEA(id - first);
		what.lpVerbW = MAKEINTRESOURCEW(id - first);
		what.nShow = SW_SHOWNORMAL;
		::GetCursorPos(&what.ptInvoke);
		menu->InvokeCommand(reinterpret_cast<CMINVOKECOMMANDINFO*>(&what));
	}

	bool valid = false;
	HMENU popup = nullptr;

private:
	IContextMenu* const menu;
};

using SourcePtr = std::shared_ptr<const Source>;

/** Takes the background away from a picture that has one: what has the color of the corners, as far as it reaches from them. */
void clearBackground(QImage& image) {
	const int width = image.width(), height = image.height();
	const auto color = image.pixel(0, 0);
	std::vector<QPoint> todo = { { 0, 0 }, { width - 1, 0 }, { 0, height - 1 }, { width - 1, height - 1 } };
	if(std::any_of(todo.begin(), todo.end(), [&](const QPoint& corner) { return image.pixel(corner) != color; })) {
		return;
	}
	while(!todo.empty()) {
		const auto at = todo.back();
		todo.pop_back();
		if(!image.valid(at) || image.pixel(at) != color) {
			continue;
		}
		image.setPixel(at, 0);
		for(const auto& step: { QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1) }) {
			todo.push_back(at + step);
		}
	}
}

/** The picture in a bitmap. Some have transparency, older ones have a background, and those with two colors are drawn in the one of the text. */
QImage pictureOf(HBITMAP bitmap, const QColor& ink) {
	BITMAP about = {};
	if(!::GetObjectW(bitmap, sizeof(about), &about) || about.bmWidth < 1 || about.bmWidth > largest || about.bmHeight < 1 || about.bmHeight > largest) {
		return QImage();
	}
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(info.bmiHeader);
	info.bmiHeader.biWidth = about.bmWidth;
	info.bmiHeader.biHeight = -about.bmHeight;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;
	QImage image(about.bmWidth, about.bmHeight, QImage::Format_ARGB32_Premultiplied);
	const auto screen = ::GetDC(nullptr);
	const auto lines = ::GetDIBits(screen, bitmap, 0, static_cast<UINT>(about.bmHeight), image.bits(), &info, DIB_RGB_COLORS);
	::ReleaseDC(nullptr, screen);
	if(lines != about.bmHeight) {
		return QImage();
	}
	const auto begin = reinterpret_cast<QRgb*>(image.bits());
	const auto end = begin + image.width() * image.height();
	if(about.bmBitsPixel == 1) {
		std::for_each(begin, end, [&ink](QRgb& pixel) { pixel = qRed(pixel) ? 0 : ink.rgb(); });
	} else if(std::none_of(begin, end, [](QRgb pixel) { return qAlpha(pixel) != 0; })) {
		std::for_each(begin, end, [](QRgb& pixel) { pixel |= 0xFF000000; });
		clearBackground(image);
	} else if(std::any_of(begin, end, [](QRgb pixel) { return std::max({ qRed(pixel), qGreen(pixel), qBlue(pixel) }) > qAlpha(pixel); })) {
		// The colors are not multiplied by the transparency, as Windows wants them to be.
		std::for_each(begin, end, [](QRgb& pixel) { pixel = qPremultiply(pixel); });
	}
	return image;
}

/** The icon of an item that its program draws: on black and on white, which tells what is transparent. */
QImage drawnPicture(const Source& source, HMENU menu, const MENUITEMINFOW& item) {
	const auto side = static_cast<UINT>(::GetSystemMetrics(SM_CXSMICON));
	MEASUREITEMSTRUCT size = {};
	size.CtlType = ODT_MENU;
	size.itemID = item.wID;
	size.itemWidth = side;
	size.itemHeight = side;
	size.itemData = item.dwItemData;
	source.tell(WM_MEASUREITEM, 0, reinterpret_cast<LPARAM>(&size));
	const int width = std::clamp<int>(static_cast<int>(size.itemWidth), 1, largest), height = std::clamp<int>(static_cast<int>(size.itemHeight), 1, largest);

	// (Some draw the icon to the left of the place they are given, so there is room around it.)
	const int room = 2 * static_cast<int>(side);
	const QRect all(0, 0, width + 2 * room, height + 2 * room);
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(info.bmiHeader);
	info.bmiHeader.biWidth = all.width();
	info.bmiHeader.biHeight = -all.height();
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;
	const auto draw = [&](int background) {
		QImage result;
		void* bits = nullptr;
		const auto context = ::CreateCompatibleDC(nullptr);
		const auto bitmap = ::CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
		if(context && bitmap) {
			const auto before = ::SelectObject(context, bitmap);
			RECT place = { 0, 0, all.width(), all.height() };
			::FillRect(context, &place, static_cast<HBRUSH>(::GetStockObject(background)));
			DRAWITEMSTRUCT what = {};
			what.CtlType = ODT_MENU;
			what.itemID = item.wID;
			what.itemAction = ODA_DRAWENTIRE;
			what.hwndItem = reinterpret_cast<HWND>(menu);
			what.hDC = context;
			what.rcItem = { room, room, room + width, room + height };
			what.itemData = item.dwItemData;
			source.tell(WM_DRAWITEM, 0, reinterpret_cast<LPARAM>(&what));
			::GdiFlush();
			::SelectObject(context, before);
			result = QImage(static_cast<const uchar*>(bits), all.width(), all.height(), QImage::Format_RGB32).copy();
		}
		if(bitmap) {
			::DeleteObject(bitmap);
		}
		if(context) {
			::DeleteDC(context);
		}
		return result;
	};
	const auto black = draw(BLACK_BRUSH), white = draw(WHITE_BRUSH);
	if(black.isNull() || white.isNull()) {
		return QImage();
	}
	QImage image(all.size(), QImage::Format_ARGB32_Premultiplied);
	QRect used;
	for(int y = 0; y < all.height(); ++y) {
		for(int x = 0; x < all.width(); ++x) {
			const auto dark = black.pixel(x, y), light = white.pixel(x, y);
			const int alpha = 255 - std::clamp(qGreen(light) - qGreen(dark), 0, 255);
			image.setPixel(x, y, qRgba(std::min(qRed(dark), alpha), std::min(qGreen(dark), alpha), std::min(qBlue(dark), alpha), alpha));
			if(alpha) {
				used |= QRect(x, y, 1, 1);
			}
		}
	}
	return used.isEmpty() ? QImage() : image.copy(used);
}

/** A symbol in one color, black or white, gets the color of the text when it could not be seen otherwise. */
void tintSymbol(QImage& image, const QColor& ink) {
	const bool light = ink.lightness() > 127;
	const auto begin = reinterpret_cast<QRgb*>(image.bits());
	const auto end = begin + image.width() * image.height();
	const bool symbol = std::all_of(begin, end, [light](QRgb pixel) {
		const auto color = qUnpremultiply(pixel);
		const auto range = std::minmax({ qRed(color), qGreen(color), qBlue(color) });
		// (What is almost transparent has no color to speak of.)
		return qAlpha(pixel) < 16 || (light ? range.second < 64 : range.first > 223);
	});
	if(symbol) {
		std::for_each(begin, end, [&ink](QRgb& pixel) { pixel = qPremultiply(qRgba(ink.red(), ink.green(), ink.blue(), qAlpha(pixel))); });
	}
}

QIcon iconOf(const Source& source, HMENU menu, const MENUITEMINFOW& item, const QColor& ink) {
	QImage image;
	if(item.hbmpItem == HBMMENU_CALLBACK) {
		image = drawnPicture(source, menu, item);
	} else if(reinterpret_cast<ULONG_PTR>(item.hbmpItem) > reinterpret_cast<ULONG_PTR>(HBMMENU_POPUP_MINIMIZE)) {
		// (The numbers below are the buttons of a title bar.)
		image = pictureOf(item.hbmpItem, ink);
	} else if(item.hbmpUnchecked && !(item.fState & MFS_CHECKED)) {
		image = pictureOf(item.hbmpUnchecked, ink);
	}
	if(image.isNull()) {
		return QIcon();
	}
	tintSymbol(image, ink);
	return QIcon(QPixmap::fromImage(image));
}

QString textOf(HMENU menu, UINT position) {
	MENUITEMINFOW item = {};
	item.cbSize = sizeof(item);
	item.fMask = MIIM_STRING;
	if(!::GetMenuItemInfoW(menu, position, TRUE, &item) || !item.cch) {
		return QString();
	}
	std::vector<wchar_t> text(item.cch + 1);
	item.dwTypeData = text.data();
	item.cch = static_cast<UINT>(text.size());
	return ::GetMenuItemInfoW(menu, position, TRUE, &item) ? QString::fromWCharArray(text.data()) : QString();
}

/** Takes the items of `from`, which has the place `position` in the menu above it. (Each time it opens: some programs are still looking for
what goes into it when they are asked first.) */
void take(QMenu* to, const SourcePtr& source, HMENU from, int position, const QPointer<QWidget>& parent) {
	to->clear();
	qDeleteAll(to->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly));
	source->tell(WM_INITMENUPOPUP, reinterpret_cast<WPARAM>(from), MAKELPARAM(position, FALSE));
	const auto ink = to->palette().color(QPalette::Text);
	const int count = ::GetMenuItemCount(from);
	for(int i = 0; i < count; ++i) {
		MENUITEMINFOW item = {};
		item.cbSize = sizeof(item);
		item.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_BITMAP | MIIM_CHECKMARKS | MIIM_DATA;
		if(!::GetMenuItemInfoW(from, static_cast<UINT>(i), TRUE, &item)) {
			continue;
		}
		if(item.fType & MFT_SEPARATOR) {
			to->addSeparator();
			continue;
		}
		auto text = textOf(from, static_cast<UINT>(i));
		if(text.isEmpty() && !item.hSubMenu) {
			text = source->help(item.wID);
		}
		if(text.isEmpty()) {
			continue;
		}
		QAction* action = nullptr;
		if(item.hSubMenu) {
			auto* sub = to->addMenu(text);
			QObject::connect(sub, &QMenu::aboutToShow, sub, [sub, source, menu = item.hSubMenu, i, parent] { take(sub, source, menu, i, parent); });
			action = sub->menuAction();
		} else {
			action = to->addAction(text);
			QObject::connect(action, &QAction::triggered, action, [source, id = item.wID, parent] {
				// Once the menu this was chosen in is gone.
				QTimer::singleShot(0, qApp, [source, id, parent] { source->invoke(id, parent); });
			});
		}
		action->setIcon(iconOf(*source, from, item, ink));
		action->setEnabled(!(item.fState & (MFS_DISABLED | MFS_GRAYED)));
		if(item.fState & MFS_CHECKED) {
			action->setCheckable(true);
			action->setChecked(true);
		}
		if(item.fState & MFS_DEFAULT) {
			to->setDefaultAction(action);
		}
	}
}

/** The menu of a file or a folder (to be released); nothing when there is no such file. */
IContextMenu* menuOf(const QString& path) {
	const auto native = systemPath(path);
	PIDLIST_ABSOLUTE item = nullptr;
	if(FAILED(::SHParseDisplayName(reinterpret_cast<const wchar_t*>(native.utf16()), nullptr, &item, 0, nullptr))) {
		return nullptr;
	}
	void* found = nullptr;
	IShellFolder* folder = nullptr;
	PCUITEMID_CHILD child = nullptr;
	if(SUCCEEDED(::SHBindToParent(item, IID_PPV_ARGS(&folder), &child))) {
		if(FAILED(folder->GetUIObjectOf(nullptr, 1, &child, IID_IContextMenu, nullptr, &found))) {
			found = nullptr;
		}
		folder->Release();
	}
	::CoTaskMemFree(item);
	return static_cast<IContextMenu*>(found);
}

} // unnamed namespace

void fill(QMenu* menu, IContextMenu* source, QWidget* parent) {
	const auto items = std::make_shared<const Source>(source);
	if(items->valid) {
		take(menu, items, items->popup, 0, parent);
	}
}

void add(QMenu* menu, const QStringList& paths, QWidget* parent) {
	if(paths.isEmpty()) {
		return;
	}
	const auto addItem = [parent](QMenu* to, const QString& text, const QString& path) {
		auto* sub = to->addMenu(text);
		QObject::connect(sub, &QMenu::aboutToShow, sub, [sub, path, asked = QPointer<QWidget>(parent)] {
			if(auto* const source = menuOf(path)) {
				fill(sub, source, asked);
				source->Release();
			}
			if(sub->isEmpty()) {
				sub->addAction(QMenu::tr("File not available"))->setEnabled(false);
			}
		}, Qt::SingleShotConnection);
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
