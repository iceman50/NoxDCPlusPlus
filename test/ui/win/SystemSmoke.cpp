/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "SystemSmoke.h"

#include "../TestFolder.h"
#include "Convert.h"
#include "DesktopIntegration.h"
#include "MainWindow.h"
#include "Paths.h"
#include "Platform.h"
#include "SingleInstance.h"
#include "settings/SettingsApply.h"
#include "win/DebugNames.h"
#include "win/HostUtil.h"
#include "win/NativeWindow.h"
#include "win/ShellMenu.h"
#include "win/Taskbar.h"
#include "theme/Appearance.h"

#include <algorithm>
#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include <openssl/ssl.h>

#include <dwmapi.h>
#include <shellapi.h>
#include <wtsapi32.h>

#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QLabel>
#include <QLibraryInfo>
#include <QMenu>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>

#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace {

const wchar_t* wide(const QString& text) {
	return reinterpret_cast<const wchar_t*>(text.utf16());
}

/** A registry of the user for the test: what this program reads and writes there goes to a key of its own, which is gone afterwards. */
class TestRegistry {
public:
	TestRegistry() : name(L"Software\\NoxDCPlusPlusSmoke-" + std::to_wstring(::GetCurrentProcessId())) {
		// (Not a volatile key: the ones the program makes are to stay, and Windows allows none of them in a volatile one.)
		if(::RegCreateKeyExW(HKEY_CURRENT_USER, name.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, nullptr, &key, nullptr) == ERROR_SUCCESS) {
			works = ::RegOverridePredefKey(HKEY_CURRENT_USER, key) == ERROR_SUCCESS;
		}
	}
	~TestRegistry() {
		::RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
		if(key) {
			::RegCloseKey(key);
			::RegDeleteTreeW(HKEY_CURRENT_USER, name.c_str());
		}
	}
	Q_DISABLE_COPY(TestRegistry)

	bool works = false;

private:
	const std::wstring name;
	HKEY key = nullptr;
};

QString readValue(const QString& key, const QString& name = QString()) {
	wchar_t text[4096] = {};
	DWORD size = sizeof(text);
	return ::RegGetValueW(HKEY_CURRENT_USER, wide(key), name.isEmpty() ? nullptr : wide(name), RRF_RT_REG_SZ, nullptr, text, &size) == ERROR_SUCCESS ?
		QString::fromWCharArray(text) : QStringLiteral("<none>");
}

void writeValue(const QString& key, const QString& name, const QString& text) {
	::RegSetKeyValueW(HKEY_CURRENT_USER, wide(key), name.isEmpty() ? nullptr : wide(name), REG_SZ, text.utf16(), static_cast<DWORD>((text.size() + 1) * 2));
}

/** The words of a command line, as Windows splits it for a program. */
QStringList wordsOf(const QString& line) {
	QStringList words;
	int count = 0;
	if(auto** const list = ::CommandLineToArgvW(wide(line), &count)) {
		for(int i = 0; i < count; ++i) {
			words << QString::fromWCharArray(list[i]);
		}
		::LocalFree(list);
	}
	return words;
}

typedef std::function<void (const QString&, bool, const QString&)> Check;
typedef std::function<bool (const std::function<bool ()>&, int)> Wait;

/** The title of a window. */
QString titleOf(HWND window) {
	wchar_t text[512] = {};
	::GetWindowTextW(window, text, 511);
	return QString::fromWCharArray(text);
}

/** The previews of the tabs in the taskbar. There is no taskbar here, or one that must not know of this program: another window stands
for the one of the program, and what the taskbar and the window manager say to the previews is said by the test. */
void taskbarSmoke(MainWindow* window, const Check& check, const Wait& wait) {
	auto* tabs = window->tabView();
	const auto standIn = ::CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);
	if(!::FindWindowW(L"Shell_TrayWnd", nullptr)) {
		// (There is no Explorer: the test has a desktop of its own.)
		{
			Taskbar bar(window, tabs);
			bar.pretendWindow(standIn);
			bar.buttonCreated();
			bar.setAway(true);
			bar.setLocked(true);
			bar.setLocked(false);
			wait([] { return false; }, 30);
			check(QStringLiteral("taskbar: where there is none there are no previews, and nothing goes wrong"), bar.previews().empty(), QString::number(bar.previews().size()));
		}
		::DestroyWindow(standIn);
		return;
	}
	auto* second = new QLabel(QStringLiteral("a page behind"));
	second->setAutoFillBackground(true);
	const int before = tabs->currentIndex();
	const int own = tabs->addTab(second, QStringLiteral("Smoke & page"));
	{
		Taskbar bar(window, tabs);
		QWidget* activated = nullptr;
		QWidget* closed = nullptr;
		QObject::connect(&bar, &Taskbar::activated, [&](QWidget* page) { activated = page; });
		QObject::connect(&bar, &Taskbar::closeRequested, [&](QWidget* page) { closed = page; });
		bar.pretendWindow(standIn);
		bar.update();
		wait([] { return false; }, 30);
		check(QStringLiteral("taskbar: there are no previews before there is a button"), bar.previews().empty(), QString::number(bar.previews().size()));

		const auto titles = [&bar] {
			QStringList names;
			for(const auto preview: bar.previews()) {
				names << titleOf(preview);
			}
			return names;
		};
		const auto captions = [tabs] {
			QStringList names;
			for(int i = 0; i < tabs->count(); ++i) {
				names << tabs->tabText(i);
			}
			return names;
		};
		bar.buttonCreated();
		wait([&] { return !bar.previews().empty(); }, 2000);
		check(QStringLiteral("taskbar: then each tab has one, in the order of the tabs and with their names"), titles() == captions() && tabs->count() >= 2,
			titles().join(QLatin1Char('|')) + QStringLiteral(" / ") + captions().join(QLatin1Char('|')));

		tabs->tabBar()->moveTab(own, 0);
		tabs->setTabText(0, QStringLiteral("Another name"));
		wait([] { return false; }, 30);
		check(QStringLiteral("taskbar: they follow when a tab is moved, and take its new name"), titles() == captions() && titles().value(0) == QStringLiteral("Another name"),
			titles().join(QLatin1Char('|')));

		const auto preview = bar.previews().front();
		::SendMessageW(preview, WM_ACTIVATE, WA_ACTIVE, 0);
		check(QStringLiteral("taskbar: a click on a preview asks for its tab"), activated == second, QString());
		::SendMessageW(preview, WM_ACTIVATE, WA_INACTIVE, 0);
		::SendMessageW(preview, WM_CLOSE, 0, 0);
		const bool notNow = closed == nullptr;
		wait([&] { return closed != nullptr; }, 1000);
		check(QStringLiteral("taskbar: and the one on its button to close it, once Windows is done with the click"), notNow && closed == second && ::IsWindow(preview), QString());

		// The pictures: of the page behind, too, in the size it has in front.
		const auto picture = Taskbar::picture(second, tabs);
		const auto front = tabs->currentWidget()->size() * tabs->devicePixelRatio();
		check(QStringLiteral("taskbar: the picture of a page behind is as large as the one in front"), picture.size() == front && picture.devicePixelRatio() == 1.0,
			QStringLiteral("%1x%2").arg(picture.width()).arg(picture.height()));
		// (The window manager did not ask for them, so it takes none; what counts is that nothing goes wrong, also with sizes that make no sense.)
		for(const auto size: { MAKELPARAM(120, 200), MAKELPARAM(0, 0), MAKELPARAM(1, 1), MAKELPARAM(0xFFFF, 0xFFFF) }) {
			::SendMessageW(preview, WM_DWMSENDICONICTHUMBNAIL, 0, size);
		}
		::SendMessageW(preview, WM_DWMSENDICONICLIVEPREVIEWBITMAP, 0, 0);

		// The taskbar was started again.
		const auto old = bar.previews();
		bar.buttonCreated();
		wait([&] { return bar.previews() != old; }, 2000);
		check(QStringLiteral("taskbar: when the taskbar is started again it gets all of them again"), titles() == captions() && !::IsWindow(old.front()), titles().join(QLatin1Char('|')));

		bar.setLocked(true);
		const bool none = bar.previews().empty();
		bar.setAway(true);
		bar.setAway(false);
		bar.setLocked(false);
		check(QStringLiteral("taskbar: while the program is locked there are none, and then they are back"), none && titles() == captions(), titles().join(QLatin1Char('|')));

		const auto count = bar.previews().size();
		// (Taken away without a word to the taskbar; what it has of it is gone, whatever comes in between.)
		const auto lost = bar.previews().front();
		delete second;
		::SendMessageW(lost, WM_ACTIVATE, WA_ACTIVE, 0);
		::SendMessageW(lost, WM_DWMSENDICONICTHUMBNAIL, 0, MAKELPARAM(120, 200));
		::SendMessageW(lost, WM_CLOSE, 0, 0);
		bar.update();
		wait([&] { return bar.previews().size() < count; }, 2000);
		check(QStringLiteral("taskbar: the preview of a tab that is gone goes too"), bar.previews().size() == count - 1 && titles() == captions() && !::IsWindow(lost), titles().join(QLatin1Char('|')));
	}
	tabs->setCurrentIndex(before);
	::DestroyWindow(standIn);
}

/** Explorer's menu for a file, without showing it. */
void shellMenuSmoke(const Check& check) {
	TestFolder folder;
	const auto path = systemPath(folder.filePath(QStringLiteral("a file \u00e4.txt")));
	QFile file(path);
	(void)file.open(QIODevice::WriteOnly);
	file.write("text");
	file.close();
	check(QStringLiteral("shell menu: a file has one, and so has a folder"), shellmenu::count(path) > 0 && shellmenu::count(folder.path()) > 0,
		QStringLiteral("%1 %2").arg(shellmenu::count(path)).arg(shellmenu::count(folder.path())));
	check(QStringLiteral("shell menu: a file that is not there has none"), shellmenu::count(path + QStringLiteral(".no")) == -1, QString());
	QMenu menu;
	shellmenu::add(&menu, {}, &menu);
	const bool nothing = menu.isEmpty();
	shellmenu::add(&menu, { path }, &menu);
	const bool one = menu.actions().size() == 2 && menu.actions().last()->text() == QStringLiteral("Shell menu") && !menu.actions().last()->menu();
	shellmenu::add(&menu, { path, QStringLiteral("C:\\this & that") }, &menu);
	auto* sub = menu.actions().last()->menu();
	check(QStringLiteral("shell menu: its item is there for a file of this computer, and a menu of them for several"),
		nothing && one && sub && sub->actions().size() == 2 && sub->actions().last()->text() == QStringLiteral("C:\\this && that"), QString());
}

/** The title bar of the window, which Windows draws: dark when the program is. And what the colors are when Windows has a high contrast. */
void frameSmoke(MainWindow* window, const Check& check, const Wait& wait) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const auto modeBefore = settings->get(SettingsManager::THEME_MODE);
	const auto handle = reinterpret_cast<HWND>(window->internalWinId());
	const bool real = QGuiApplication::platformName() == QLatin1String("windows") && ::IsWindow(handle);
	// (20 is DWMWA_USE_IMMERSIVE_DARK_MODE. An old Windows 10 does not tell it.)
	const auto frame = [handle] {
		BOOL dark = -1;
		return SUCCEEDED(::DwmGetWindowAttribute(handle, 20, &dark, sizeof(dark))) ? static_cast<int>(dark) : -1;
	};
	const auto shows = [&](int mode, bool dark) {
		settings->set(SettingsManager::THEME_MODE, mode);
		Appearance::instance().refresh();
		wait([] { return false; }, 30);
		const int is = real ? frame() : -1;
		return Appearance::instance().isDark() == dark && (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark) == dark && (is == -1 || is == (dark ? 1 : 0));
	};
	if(QGuiApplication::platformName() == QLatin1String("windows")) {
		// (Without a screen Qt has no color scheme.)
		const bool dark = shows(SettingsManager::THEME_DARK, true);
		const int darkFrame = real ? frame() : -1;
		const bool light = shows(SettingsManager::THEME_LIGHT, false);
		check(QStringLiteral("frame: the title bar is dark with the dark appearance and light with the light one, whatever Windows has"), dark && light && real,
			QStringLiteral("%1 %2 %3 %4 %5").arg(dark).arg(darkFrame).arg(light).arg(frame()).arg(real));
	}

	// The high contrast of Windows. (With the colors it has now: turning it on is not the test's to do.)
	const auto systemColor = [](int index) {
		const auto value = ::GetSysColor(index);
		return QColor(GetRValue(value), GetGValue(value), GetBValue(value));
	};
	const bool noBackground = settings->isDefault(SettingsManager::BACKGROUND_COLOR), noText = settings->isDefault(SettingsManager::TEXT_COLOR);
	const auto background = settings->get(SettingsManager::BACKGROUND_COLOR), text = settings->get(SettingsManager::TEXT_COLOR);
	settings->set(SettingsManager::THEME_MODE, SettingsManager::THEME_DARK);
	settings->set(SettingsManager::BACKGROUND_COLOR, 0x112233);
	settings->set(SettingsManager::TEXT_COLOR, 0x445566);
	Appearance::instance().refresh();
	const bool own = Appearance::instance().isCustom() && Appearance::instance().textColor() == QColor(0x66, 0x55, 0x44) && !Appearance::instance().isHighContrast();
	platform::pretendContrast(true);
	::SendMessageW(NativeWindow::instance().handle(), WM_SYSCOLORCHANGE, 0, 0);
	wait([] { return Appearance::instance().isHighContrast(); }, 2000);
	const auto palette = QApplication::palette();
	const bool all = palette.color(QPalette::Window) == systemColor(COLOR_WINDOW) && palette.color(QPalette::Text) == systemColor(COLOR_WINDOWTEXT)
		&& palette.color(QPalette::Highlight) == systemColor(COLOR_HIGHLIGHT) && palette.color(QPalette::Disabled, QPalette::Text) == systemColor(COLOR_GRAYTEXT)
		&& Appearance::instance().textColor() == systemColor(COLOR_WINDOWTEXT) && Appearance::instance().backgroundColor() == systemColor(COLOR_WINDOW);
	const bool on = Appearance::instance().isHighContrast() && !Appearance::instance().isCustom();
	platform::pretendContrast(false);
	::SendMessageW(NativeWindow::instance().handle(), WM_THEMECHANGED, 0, 0);
	wait([] { return !Appearance::instance().isHighContrast(); }, 2000);
	const bool back = Appearance::instance().isCustom() && Appearance::instance().textColor() == QColor(0x66, 0x55, 0x44);
	check(QStringLiteral("contrast: when Windows is set to a high contrast everything has the colors of Windows, and those of the settings come back after it"),
		own && on && all && back, QStringLiteral("%1 %2 %3 %4").arg(own).arg(on).arg(all).arg(back));
	settings->set(SettingsManager::BACKGROUND_COLOR, background);
	settings->set(SettingsManager::TEXT_COLOR, text);
	if(noBackground) {
		settings->unset(SettingsManager::BACKGROUND_COLOR);
	}
	if(noText) {
		settings->unset(SettingsManager::TEXT_COLOR);
	}

	settings->set(SettingsManager::THEME_MODE, modeBefore);
	Appearance::instance().refresh();
	wait([] { return false; }, 30);
}

} // unnamed namespace

void runSystemSmoke(MainWindow* window, const std::function<void (const QString&, bool, const QString&)>& check,
	const std::function<bool (const std::function<bool ()>&, int)>& wait)
{
	using dcpp::SettingsManager;
	using desktop::Kind;
	auto* settings = SettingsManager::getInstance();
	const auto native = NativeWindow::instance().handle();
	const auto settle = [&wait] { wait([] { return false; }, 50); };

	// The lock of the screen.
	const auto wasAway = settings->get(SettingsManager::AWAY_COMP_LOCK);
	settings->set(SettingsManager::AWAY_COMP_LOCK, true);
	dcpp::Util::setAway(false);
	::SendMessageW(native, WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK, 0);
	settle();
	const bool away = dcpp::Util::getAway();
	::SendMessageW(native, WM_WTSSESSION_CHANGE, WTS_SESSION_UNLOCK, 0);
	settle();
	check(QStringLiteral("session lock: the user is away while the screen is locked, and back when it is not"), away && !dcpp::Util::getAway(),
		QStringLiteral("%1 %2").arg(away).arg(dcpp::Util::getAway()));
	settings->set(SettingsManager::AWAY_COMP_LOCK, wasAway);

	// The end of the session. (The window does not close here: Qt does that when one of its own windows gets the message.)
	{
		window->watchSessionEnd();
		QFile profile(qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG)) + QStringLiteral("NoxDCPlusPlus.xml"));
		QFile::remove(profile.fileName());
		const bool allowed = ::SendMessageW(native, WM_QUERYENDSESSION, 0, 0);
		check(QStringLiteral("session end: asked whether the session may end the program says yes, and does nothing yet"), allowed && !profile.exists(), QString());
		::SendMessageW(native, WM_ENDSESSION, FALSE, 0);
		check(QStringLiteral("session end: nor does it when the session goes on after all"), !profile.exists(), QString());
		::SendMessageW(native, WM_ENDSESSION, TRUE, 0);
		check(QStringLiteral("session end: at the end all is saved before the message returns"), profile.exists() && profile.size() > 0, QString());
	}

	// What other programs send to the window that takes the links.
	{
		TestFolder folder;
		SingleInstance first;
		int times = 0;
		QStringList links, hubs;
		QObject::connect(&first, &SingleInstance::received, [&](const QStringList& theLinks, const QStringList& theHubs, const QString&) {
			++times;
			links = theLinks;
			hubs = theHubs;
		});
		check(QStringLiteral("one copy: a window for the messages of others is there"), native && first.listen(folder.path()), QString());
		const auto send = [native](ULONG_PTR kind, const void* data, DWORD size) {
			COPYDATASTRUCT message = {};
			message.dwData = kind;
			message.lpData = const_cast<void*>(data);
			message.cbData = size;
			return ::SendMessageW(native, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&message));
		};
		const std::string junk(2000, 'x');
		const char half[] = "{\"links\":[\"adc://a\"";
		const char odd[] = "{\"links\":{\"a\":[1,2]},\"hubs\":7}";
		const bool refused = !send(1, junk.data(), 100) && !send(0x4E585131, junk.data(), static_cast<DWORD>(junk.size())) && !send(0x4E585131, nullptr, 0)
			&& !send(0x4E585131, half, sizeof(half) - 1) && !send(0x4E585131, "[1,2]", 5) && !send(static_cast<ULONG_PTR>(-1), junk.data(), 10)
			&& !::SendMessageW(native, WM_COPYDATA, 0, 0);
		settle();
		check(QStringLiteral("one copy: what makes no sense is refused"), refused && times == 0, QString::number(times));
		const bool empty = send(0x4E585131, odd, sizeof(odd) - 1) && send(0, nullptr, 0);
		wait([&] { return times == 2; }, 2000);
		check(QStringLiteral("one copy: a message without links only brings the window to the front"), empty && times == 2 && links.isEmpty() && hubs.isEmpty(), QString::number(times));
		times = 0;
		// Text that does not end where the message does, and an odd number of bytes.
		const std::wstring line = L"\"dchub://one\" magnet:?xt=two";
		const bool taken = send(0, line.data(), static_cast<DWORD>(line.size() * sizeof(wchar_t))) && send(0, line.data(), static_cast<DWORD>(line.size() * sizeof(wchar_t) - 1));
		wait([&] { return times == 2; }, 2000);
		check(QStringLiteral("one copy: the command line that the older program sends is read as far as it goes"),
			taken && times == 2 && links == QStringList({ QStringLiteral("dchub://one"), QStringLiteral("magnet:?xt=tw") }), links.join(QLatin1Char('|')));

		// A folder can be written in several ways: another copy finds this one by any of them.
		const auto shortened = QDir::toNativeSeparators(folder.path()).toUpper();
		std::atomic<int> took { -1 };
		times = 0;
		std::vector<HANDLE> mutexes;
		for(const auto& id: profileIds(ss(folder.path()))) {
			mutexes.push_back(::CreateMutexW(nullptr, FALSE, id.mutex.c_str()));
		}
		std::thread second([&] { took = SingleInstance::handOver(shortened, { QStringLiteral("adc://\u00e4\u4e2d") }, {}) ? 1 : 0; });
		wait([&] { return took >= 0; }, 15000);
		second.join();
		for(const auto mutex: mutexes) {
			::CloseHandle(mutex);
		}
		settle();
		check(QStringLiteral("one copy: it is found when the folder is written with other letters, and gets the link as it is"),
			took == 1 && times == 1 && links == QStringList(QStringLiteral("adc://\u00e4\u4e2d")), QStringLiteral("%1 %2 %3").arg(took.load()).arg(times).arg(links.join(QLatin1Char('|'))));
		TestFolder other;
		check(QStringLiteral("one copy: and not when it uses another one"), !SingleInstance::handOver(other.path(), { QStringLiteral("adc://x") }, {}, 300), QString());
	}

	// The command line of what the registry starts.
	{
		const QStringList paths = { QStringLiteral("C:\\a b\\NoxDCPlusPlus.exe"), QStringLiteral("D:\\"), QStringLiteral("\\\\server\\share name\\"), QStringLiteral("a\"b\\\"c\\\\"),
			QStringLiteral("100%"), QStringLiteral("") };
		QString line = desktop::quoted(QStringLiteral("NoxDCPlusPlus.exe"));
		for(const auto& path: paths) {
			line += QLatin1Char(' ') + desktop::quoted(path);
		}
		check(QStringLiteral("desktop: a command line is quoted as Windows reads it"), wordsOf(line).mid(1) == paths, wordsOf(line).join(QLatin1Char('|')));
		check(QStringLiteral("desktop: and its program is known"), desktop::programOf(desktop::quoted(paths[0]) + QStringLiteral(" --config x")) == paths[0]
			&& desktop::programOf(QStringLiteral("C:\\nox.exe \"%1\"")) == QStringLiteral("C:\\nox.exe"), QString());
	}

	// What a link can say.
	{
		const auto of = [](const char* line) { return platform::argumentsOf(wordsOf(QStringLiteral("NoxDCPlusPlus.exe ") + QString::fromLatin1(line)).mid(1)).join(QLatin1Char('|')); };
		check(QStringLiteral("command line: a link brings no options with it"),
			of("\"magnet:?x\" --config \"\\\\evil\\share\"") == QStringLiteral("--|magnet:?x|--config|\\\\evil\\share")
				&& of("ADCS://hub:1 -c x") == QStringLiteral("--|ADCS://hub:1|-c|x") && of("\"dcext2:C:\\a.dcext2\" --replace") == QStringLiteral("--|C:\\a.dcext2|--replace"),
			of("\"magnet:?x\" --config \"\\\\evil\\share\""));
		check(QStringLiteral("command line: and options still work, with an address behind them as well"),
			of("--connect adc://hub:1 --passive") == QStringLiteral("--connect|adc://hub:1|--passive") && of("--config \"C:\\a\\\"") == QStringLiteral("--config|C:\\a\\")
				&& of("/import x /replace") == QStringLiteral("--import|x|--replace") && of("-- magnet:?x /import") == QStringLiteral("--|magnet:?x|/import"),
			of("--config \"C:\\a\\\""));
	}

	// The registry of the user, or what stands for it here.
	{
		TestRegistry registry;
		check(QStringLiteral("desktop: the test has a registry of its own"), registry.works, QString());
		if(registry.works) {
			const auto program = systemPath(QCoreApplication::applicationFilePath());
			const auto profile = systemPath(QDir::cleanPath(qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG))));
			const bool usual = profile.compare(systemPath(QDir::cleanPath(platform::defaultProfile())), Qt::CaseInsensitive) == 0;
			const auto start = QStringLiteral("\"%1\"").arg(program) + (usual ? QString() : QStringLiteral(" --config \"%1\"").arg(profile));
			const auto open = start + QStringLiteral(" -- \"%1\"");
			const auto key = [](const char* type) { return QStringLiteral("Software\\Classes\\") + QString::fromLatin1(type); };
			const auto command = [&key](const char* type) { return key(type) + QStringLiteral("\\Shell\\Open\\Command"); };
			const auto run = QStringLiteral("Software\\Microsoft\\Windows\\CurrentVersion\\Run");
			const auto name = QStringLiteral("NoxDC++");
			const auto none = QStringLiteral("<none>");

			check(QStringLiteral("desktop: with nothing arranged, Windows neither opens anything with the program nor starts it"),
				!desktop::opens(Kind::Hubs) && !desktop::opens(Kind::Magnets) && !desktop::opens(Kind::Plugins) && !desktop::startsWithSession(), QString());

			auto error = desktop::setOpens(Kind::Hubs, true);
			check(QStringLiteral("desktop: the addresses of hubs are opened with the program once it is asked to, with its profile"),
				error.isEmpty() && desktop::opens(Kind::Hubs) && !desktop::opens(Kind::Magnets) && readValue(command("adc")) == open && readValue(command("adcs")) == open
					&& readValue(command("dchub")) == open && readValue(command("nmdcs")) == open && readValue(key("adc"), QStringLiteral("URL Protocol")).isEmpty(),
				error + readValue(command("adc")));
			error = desktop::setOpens(Kind::Hubs, false);
			check(QStringLiteral("desktop: and nothing is left when it is taken back"), error.isEmpty() && !desktop::opens(Kind::Hubs) && readValue(key("adc")) == none
				&& readValue(key("nmdcs")) == none, error + readValue(key("adc")));

			// Another program has magnet links.
			writeValue(command("magnet"), QString(), QStringLiteral("\"C:\\other.exe\" \"%1\""));
			error = desktop::setOpens(Kind::Magnets, false);
			check(QStringLiteral("desktop: what is another program's is not taken away"), error.isEmpty() && readValue(command("magnet")) == QStringLiteral("\"C:\\other.exe\" \"%1\""), error);
			error = desktop::setOpens(Kind::Magnets, true);
			check(QStringLiteral("desktop: magnet links are taken over when that is asked for"), error.isEmpty() && desktop::opens(Kind::Magnets), error);
			writeValue(QStringLiteral("Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\magnet\\UserChoice"), QStringLiteral("ProgId"), QStringLiteral("Other.Magnet"));
			error = desktop::setOpens(Kind::Magnets, true);
			check(QStringLiteral("desktop: when the user chose another program in Windows, that counts, and the user is told where to change it"),
				!desktop::opens(Kind::Magnets) && error.contains(QStringLiteral("Default apps")), error);
			desktop::setOpens(Kind::Magnets, false);

			error = desktop::setOpens(Kind::Plugins, true);
			check(QStringLiteral("desktop: the packages of plugins are opened with the program"), error.isEmpty() && desktop::opens(Kind::Plugins) && readValue(command(".dcext2")) == open, error);
			desktop::setOpens(Kind::Plugins, false);

			// What the older program registered at the place where this one is now.
			writeValue(command("magnet"), QString(), QStringLiteral("\"%1\" \"%2\"").arg(program, QStringLiteral("%1")));
			writeValue(command(".dcext2"), QString(), QStringLiteral("\"%1\" \"dcext2:%2\"").arg(program, QStringLiteral("%1")));
			writeValue(command("adc"), QString(), QStringLiteral("\"C:\\other.exe\" \"%1\""));
			desktop::updateEntries();
			check(QStringLiteral("desktop: the entries of the older program that lead here get a line that no link can add options to"), usual ?
				desktop::opens(Kind::Magnets) && desktop::opens(Kind::Plugins) && readValue(command("magnet")) == open && readValue(command(".dcext2")) == open :
				readValue(command("magnet")) == QStringLiteral("\"%1\" \"%2\"").arg(program, QStringLiteral("%1")), readValue(command("magnet")));
			check(QStringLiteral("desktop: those of other programs stay as they are, and none is added"),
				readValue(command("adc")) == QStringLiteral("\"C:\\other.exe\" \"%1\"") && readValue(command("adcs")) == none, readValue(command("adc")));
			::RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\adc");
			::RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\magnet");
			::RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\.dcext2");

			error = desktop::setStartsWithSession(true);
			check(QStringLiteral("desktop: the program is put among the ones that start with the session, with its profile and no links to open"),
				error.isEmpty() && desktop::startsWithSession() && readValue(run, name) == start, error + readValue(run, name));
			desktop::setStartsWithSession(false);
			check(QStringLiteral("desktop: and taken out"), !desktop::startsWithSession() && readValue(run, name) == none, readValue(run, name));
			writeValue(run, name, QStringLiteral("\"C:\\another copy\\NoxDCPlusPlus.exe\""));
			desktop::setStartsWithSession(false);
			check(QStringLiteral("desktop: the start of another copy is left alone"), !desktop::startsWithSession()
				&& readValue(run, name) == QStringLiteral("\"C:\\another copy\\NoxDCPlusPlus.exe\""), readValue(run, name));

			// The settings: they say what is so, whatever was written into them, and do what is chosen.
			settings->set(SettingsManager::URL_HANDLER, true);
			settings->set(SettingsManager::REGISTER_SYSTEM_STARTUP, true);
			{
				SettingsApply apply;
				check(QStringLiteral("desktop: the settings say what Windows does, not what was written into them before"),
					!settings->get(SettingsManager::URL_HANDLER) && !settings->get(SettingsManager::REGISTER_SYSTEM_STARTUP) && !desktop::opens(Kind::Hubs), QString());
				settings->set(SettingsManager::URL_HANDLER, true);
				settings->set(SettingsManager::REGISTER_SYSTEM_STARTUP, true);
				apply.apply();
				check(QStringLiteral("desktop: and what is chosen in them is done"),
					desktop::opens(Kind::Hubs) && desktop::startsWithSession() && !desktop::opens(Kind::Magnets) && apply.desktopError().isEmpty(), apply.desktopError());
			}
			{
				SettingsApply apply;
				const bool told = settings->get(SettingsManager::URL_HANDLER) && settings->get(SettingsManager::REGISTER_SYSTEM_STARTUP);
				settings->set(SettingsManager::URL_HANDLER, false);
				settings->set(SettingsManager::REGISTER_SYSTEM_STARTUP, false);
				apply.apply();
				check(QStringLiteral("desktop: and taken back"), told && !desktop::opens(Kind::Hubs) && !desktop::startsWithSession(), apply.desktopError());
			}
		}
	}

	taskbarSmoke(window, check, wait);
	shellMenuSmoke(check);
	frameSmoke(window, check, wait);

	// What Qt looks for on the disk (its log rules, for one) is next to the program or in the settings of the user, never where it was built.
	// (On Windows there is no folder for the settings of all users.)
	{
		const auto home = QCoreApplication::applicationDirPath();
		QStringList places;
		for(const auto kind: { QLibraryInfo::PrefixPath, QLibraryInfo::DataPath, QLibraryInfo::PluginsPath, QLibraryInfo::SettingsPath, QLibraryInfo::TranslationsPath, QLibraryInfo::QmlImportsPath }) {
			places << QLibraryInfo::path(kind);
		}
		check(QStringLiteral("libraries: Qt looks for its files only where the program is"),
			std::all_of(places.begin(), places.end(), [&home](const QString& place) { return place.isEmpty() || place.startsWith(home, Qt::CaseInsensitive); }), places.join(QLatin1Char('|')));
	}

	// Before the program has said where its translations are, they are not looked for in the current folder.
	check(QStringLiteral("libraries: the translations of the core have a place of their own from the start"),
		QString::fromUtf8(bindtextdomain("a domain that nobody has bound", nullptr)).startsWith(QStringLiteral("C:/Windows/System32/")), QString::fromUtf8(bindtextdomain("a domain that nobody has bound", nullptr)));

	// The names in the log of a crash come from the file with the debug information next to the program.
	{
		wchar_t path[1024] = {};
		::GetModuleFileNameW(nullptr, path, 1023);
		const auto file = QFileInfo(QString::fromWCharArray(path));
		const auto names = systemPath(file.path() + QLatin1Char('/') + file.completeBaseName() + QStringLiteral(".pdb"));
		if(QFileInfo::exists(names)) {
			const DebugNames debug(names.toStdWString());
			const auto place = debug.find(reinterpret_cast<uintptr_t>(&runSystemSmoke) - reinterpret_cast<uintptr_t>(::GetModuleHandleW(nullptr)) + 8);
			check(QStringLiteral("crash log: the names of the functions and the lines of the source are found"),
				qs(place.function).contains(QStringLiteral("runSystemSmoke")) && place.file == "test/ui/win/SystemSmoke.cpp" && place.line > 0,
				QStringLiteral("%1 %2 %3").arg(qs(place.function), qs(place.file)).arg(place.line));
			// What runs on a click is mostly a function without a name in another one.
			int (*const nameless)(int) = [](int value) { return value * 3 + static_cast<int>(::GetCurrentProcessId() & 1); };
			const auto inside = debug.find(reinterpret_cast<uintptr_t>(nameless) - reinterpret_cast<uintptr_t>(::GetModuleHandleW(nullptr)));
			check(QStringLiteral("crash log: a function without a name is told with the one it is in"),
				qs(inside.symbol).contains(QStringLiteral("runSystemSmoke")) && qs(inside.symbol).contains(QStringLiteral("lambda")) && inside.line > place.line,
				QStringLiteral("%1 %2 %3").arg(qs(inside.function), qs(inside.symbol)).arg(inside.line));
			const auto library = debug.find(reinterpret_cast<uintptr_t>(&::OPENSSL_init_ssl) - reinterpret_cast<uintptr_t>(::GetModuleHandleW(nullptr)) + 4);
			check(QStringLiteral("crash log: and one of a library that has no debug information is known by its name"),
				library.symbol == "OPENSSL_init_ssl", qs(library.symbol) + QLatin1Char(' ') + qs(library.file));
			const auto nowhere = debug.find(0x7FFFFFFFFFFF);
			check(QStringLiteral("crash log: and a place outside of the program has none"), nowhere.function.empty() && nowhere.symbol.empty() && nowhere.line < 0, qs(nowhere.function));
		} else {
#ifndef NOX_CHECKS
			check(QStringLiteral("crash log: the file with the names is next to the program"), false, names);
#endif
		}
		const DebugNames missing(L"Z:\\not there\\NoxDCPlusPlus.pdb");
		check(QStringLiteral("crash log: without that file there are no names, and nothing goes wrong"), missing.find(0x1000).function.empty(), QString());
	}
}

} // namespace nox
