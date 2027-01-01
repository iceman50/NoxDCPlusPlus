/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../Core.h"

#include "../Platform.h"

#include "../Convert.h"
#include "../MainWindow.h"
#include "NativeWindow.h"

#include <cwchar>
#include <initializer_list>
#include <string>
#include <utility>

#include <dwmapi.h>
#include <shellapi.h>

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QMetaObject>
#include <QWidget>

#include <dcpp/connectivity/WindowsFirewall.h>
#include <dcpp/util/Util.h>

/** What Windows reads in a program before anything of it runs: that its libraries are looked for in the folder of Windows only. Without
 * this they are looked for beside the program first, where a download can have put one. The manifest says it for those that these need,
 * and start() for those that are loaded later. (The build for the checks has the libraries of Qt beside it.) */
#ifndef NOX_CHECKS
extern "C" __attribute__((used)) const IMAGE_LOAD_CONFIG_DIRECTORY64 _load_config_used = {
	.Size = sizeof(IMAGE_LOAD_CONFIG_DIRECTORY64),
	.DependentLoadFlags = LOAD_LIBRARY_SEARCH_SYSTEM32
};
#endif

namespace nox::platform {

namespace {

/** The folder the program takes when none is asked for: the one of the program itself, or what noxboot.xml beside it says. */
std::string profile;

/** pretendContrast(). */
bool contrastPretended = false;

/** The command line as Windows splits it. (What main() gets has lost the letters that the code page of Windows does not have.) */
QStringList commandLine() {
	QStringList words;
	int count = 0;
	if(auto** const list = ::CommandLineToArgvW(::GetCommandLineW(), &count)) {
		for(int i = 1; i < count; ++i) {
			words << QString::fromWCharArray(list[i]);
		}
		::LocalFree(list);
	}
	return words;
}

} // unnamed namespace

std::optional<int> start(int& argc, char**& argv) {
	// Libraries come from the folder of Windows: not from the one the program was started in, nor from the one it is in, where a
	// download can have put something. (Plugins are loaded by their whole path.)
	::SetDllDirectoryW(L"");
#ifndef NOX_CHECKS
	::SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS);
#endif

	// Started as the administrator by the Connectivity page, to change the firewall of Windows for this program.
	const auto words = commandLine();
	if(words.size() == 1 && (words[0] == QLatin1String("/firewall-allow") || words[0] == QLatin1String("/firewall-remove"))) {
		dcpp::WindowsFirewall::ComScope com;
		const auto program = dcpp::WindowsFirewall::currentProgram();
		return dcpp::WindowsFirewall::helperResult(words[0] == QLatin1String("/firewall-allow") ?
			dcpp::WindowsFirewall::allowProgram(program) : dcpp::WindowsFirewall::removeProgram(program));
	}

	dcpp::Util::initialize();
	profile = dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG);

	// Qt has options of its own (a style sheet, a folder of plugins), which nobody should be able to slip in with a link.
	argc = 1;
	argv[1] = nullptr;
	return std::nullopt;
}

QStringList arguments() {
	return argumentsOf(commandLine());
}

QStringList argumentsOf(QStringList words) {
	if(!words.isEmpty() && (MainWindow::isLink(words[0]) || words[0].startsWith(QLatin1String("dcext2:"), Qt::CaseInsensitive))) {
		words.prepend(QStringLiteral("--"));
	}
	for(qsizetype i = 0; i < words.size() && words[i] != QLatin1String("--"); ++i) {
		auto& word = words[i];
		// The older program has these; it is how it is started again to import settings.
		if(word.compare(QLatin1String("/import"), Qt::CaseInsensitive) == 0) {
			word = QStringLiteral("--import");
		} else if(word.compare(QLatin1String("/replace"), Qt::CaseInsensitive) == 0) {
			word = QStringLiteral("--replace");
		}
		// "C:\folder\" ends with a quote that Windows takes as a part of the name, which can hold none.
		if(word.size() > 2 && word.at(1) == QLatin1Char(':') && word.endsWith(QLatin1Char('"'))) {
			word.back() = QLatin1Char('\\');
		}
	}
	for(auto& word: words) {
		// So did the older program register the packages of plugins.
		if(word.startsWith(QLatin1String("dcext2:"), Qt::CaseInsensitive)) {
			word.remove(0, 7);
		}
	}
	return words;
}

QString description() {
	return QCoreApplication::translate("main", "NoxDC++, the desktop interface for Windows in Qt.");
}

QString profileHelp() {
	return QCoreApplication::translate("main", "Use this profile folder (default: %1).").arg(qs(profile));
}

QString defaultProfile() {
	return qs(profile);
}

void waitForDesktop() {
	// Windows has one before a program can start.
}

void watch(QApplication& app, MainWindow*& window) {
	// (Windows tells the end of the session to the windows: Session.cpp.) What SIGTERM is elsewhere is here a message to the windows
	// of a program: "taskkill" without /F sends it. To the main window it is a click on the button that closes it; to the window that
	// is never shown it can only mean the program, which ends without a question.
	NativeWindow::instance().on(WM_CLOSE, [&app, &window](WPARAM, LPARAM) -> LRESULT {
		QMetaObject::invokeMethod(&app, [&window] {
			if(window) {
				window->closeNow();
			} else {
				QCoreApplication::quit();
			}
		}, Qt::QueuedConnection);
		return 0;
	});
}

void hideContents(const QWidget* window, bool hide) {
	const auto handle = reinterpret_cast<HWND>(window->internalWinId());
	if(!::IsWindow(handle)) {
		return;
	}
	const BOOL value = hide;
	::DwmSetWindowAttribute(handle, DWMWA_FORCE_ICONIC_REPRESENTATION, &value, sizeof(value));
	::DwmSetWindowAttribute(handle, DWMWA_DISALLOW_PEEK, &value, sizeof(value));
}

std::optional<QPalette> contrastColors() {
	HIGHCONTRASTW state = {};
	state.cbSize = sizeof(state);
	if(!contrastPretended && (!::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(state), &state, 0) || !(state.dwFlags & HCF_HIGHCONTRASTON))) {
		return std::nullopt;
	}
	const auto color = [](int index) {
		const auto value = ::GetSysColor(index);
		return QColor(GetRValue(value), GetGValue(value), GetBValue(value));
	};
	QPalette palette;
	for(const auto& [role, index]: std::initializer_list<std::pair<QPalette::ColorRole, int>> {
		{ QPalette::Window, COLOR_WINDOW }, { QPalette::WindowText, COLOR_WINDOWTEXT }, { QPalette::Base, COLOR_WINDOW }, { QPalette::AlternateBase, COLOR_WINDOW },
		{ QPalette::Text, COLOR_WINDOWTEXT }, { QPalette::PlaceholderText, COLOR_GRAYTEXT }, { QPalette::ToolTipBase, COLOR_WINDOW },
		{ QPalette::ToolTipText, COLOR_WINDOWTEXT }, { QPalette::BrightText, COLOR_WINDOWTEXT }, { QPalette::Button, COLOR_BTNFACE },
		{ QPalette::ButtonText, COLOR_BTNTEXT }, { QPalette::Highlight, COLOR_HIGHLIGHT }, { QPalette::HighlightedText, COLOR_HIGHLIGHTTEXT },
		{ QPalette::Accent, COLOR_HIGHLIGHT }, { QPalette::Link, COLOR_HOTLIGHT }, { QPalette::LinkVisited, COLOR_HOTLIGHT }, { QPalette::Light, COLOR_BTNHIGHLIGHT },
		{ QPalette::Midlight, COLOR_3DLIGHT }, { QPalette::Mid, COLOR_BTNSHADOW }, { QPalette::Dark, COLOR_BTNSHADOW }, { QPalette::Shadow, COLOR_3DDKSHADOW } })
	{
		palette.setColor(role, color(index));
	}
	for(const auto role: { QPalette::WindowText, QPalette::Text, QPalette::ButtonText }) {
		palette.setColor(QPalette::Disabled, role, color(COLOR_GRAYTEXT));
	}
	return palette;
}

void watchContrast(QObject* context, const std::function<void ()>& changed) {
	for(const auto message: { WM_SYSCOLORCHANGE, WM_THEMECHANGED }) {
		NativeWindow::instance().on(message, [context, changed](WPARAM, LPARAM) -> LRESULT {
			// (Later: Windows tells one window of the program after the other.)
			QMetaObject::invokeMethod(context, changed, Qt::QueuedConnection);
			return 0;
		});
	}
}

void pretendContrast(bool on) {
	contrastPretended = on;
}

qint64 unusedFor() {
	LASTINPUTINFO last = {};
	last.cbSize = sizeof(last);
	return ::GetLastInputInfo(&last) ? static_cast<qint64>(::GetTickCount() - last.dwTime) : -1;
}

} // namespace nox::platform
