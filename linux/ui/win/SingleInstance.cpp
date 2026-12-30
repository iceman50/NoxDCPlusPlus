/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../Core.h"

#include "../SingleInstance.h"

#include "../Convert.h"
#include "HostUtil.h"
#include "NativeWindow.h"

#include <algorithm>
#include <climits>
#include <cwchar>
#include <string>

#include <shellapi.h>

#include <QDeadlineTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>

namespace nox {

namespace {

/** More than a command line can be: the sender is not what it says it is. */
const DWORD maxMessage = 1 << 20;

/** What WM_COPYDATA carries: the command line, as the program of win32/ sends it, or what a copy of this program has to say. */
enum Kind : int { CommandLine = 0, Own = 0x4E585131 };

/** The question of both programs for the window of the copy that uses a profile folder (win32/main.cpp). */
UINT question() {
	static const UINT message = ::RegisterWindowMessageW(L"WMU_WHERE_ARE_YOU-{97AC0BBA-379E-403B-BDC8-7798CE766CAD}");
	return message;
}

/** The answer of the one that does. */
LRESULT yes() {
	return static_cast<LRESULT>(question()) + 0x10000;
}

struct Search {
	const std::vector<ProfileId>& ids;
	HWND found = nullptr;
};

bool usesProfile(HWND window, const std::vector<ProfileId>& ids) {
	for(const auto& id: ids) {
		DWORD_PTR result = 0;
		if(!::SendMessageTimeoutW(window, question(), id.number, 0, SMTO_BLOCK | SMTO_ABORTIFHUNG, 1000, &result)) {
			return false;
		}
		if(static_cast<LRESULT>(result) == yes()) {
			return true;
		}
	}
	return false;
}

HWND findWindow(const std::vector<ProfileId>& ids) {
	// The copies of this program are known by the class of their window; the one of win32/ is found by asking everybody.
	for(HWND window = nullptr; (window = ::FindWindowExW(nullptr, window, NativeWindow::className(), nullptr)) != nullptr;) {
		if(usesProfile(window, ids)) {
			return window;
		}
	}
	Search search { ids };
	::EnumWindows([](HWND window, LPARAM parameter) -> BOOL {
		auto& search = *reinterpret_cast<Search*>(parameter);
		if(!usesProfile(window, search.ids)) {
			return TRUE;
		}
		search.found = window;
		return FALSE;
	}, reinterpret_cast<LPARAM>(&search));
	return search.found;
}

bool isOwn(HWND window) {
	wchar_t name[64] = {};
	::GetClassNameW(window, name, static_cast<int>(std::size(name)));
	return std::wcscmp(name, NativeWindow::className()) == 0;
}

bool send(HWND window, Kind kind, const void* data, size_t size, int timeoutMilliseconds) {
	COPYDATASTRUCT message = {};
	message.dwData = static_cast<ULONG_PTR>(kind);
	message.cbData = static_cast<DWORD>(size);
	message.lpData = const_cast<void*>(data);
	DWORD_PTR result = 0;
	return ::SendMessageTimeoutW(window, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&message), SMTO_BLOCK | SMTO_ABORTIFHUNG,
		static_cast<UINT>(timeoutMilliseconds), &result) && result;
}

/** The words of a command line, as Windows splits it. */
QStringList wordsOf(const std::wstring& line) {
	QStringList words;
	// (The first word follows other rules, those for the name of a program.)
	int count = 0;
	if(auto** const list = ::CommandLineToArgvW((L"nox-qt " + line).c_str(), &count)) {
		for(int i = 1; i < count; ++i) {
			words << QString::fromWCharArray(list[i]);
		}
		::LocalFree(list);
	}
	return words;
}

}

SingleInstance::SingleInstance(QObject* parent) : QObject(parent) { }

SingleInstance::~SingleInstance() {
	if(!numbers.empty()) {
		NativeWindow::instance().on(question(), nullptr);
		NativeWindow::instance().on(WM_COPYDATA, nullptr);
	}
}

bool SingleInstance::handOver(const QString& profileFolder, const QStringList& links, const QStringList& hubs, int timeoutMilliseconds) {
	const auto ids = profileIds(ss(profileFolder));
	const auto running = [&ids] {
		return std::any_of(ids.begin(), ids.end(), [](const ProfileId& id) {
			const HANDLE mutex = ::OpenMutexW(SYNCHRONIZE, FALSE, id.mutex.c_str());
			if(mutex) {
				::CloseHandle(mutex);
			}
			return mutex != nullptr;
		});
	};
	// A copy that is just starting has no window yet, and one that is ending has none anymore.
	const QDeadlineTimer deadline(timeoutMilliseconds);
	HWND window = nullptr;
	while(running() && !(window = findWindow(ids)) && !deadline.hasExpired()) {
		::Sleep(50);
	}
	if(!window) {
		return false;
	}

	// This copy was started by the user, so it may take the front; it passes that on.
	DWORD process = 0;
	::GetWindowThreadProcessId(window, &process);
	::AllowSetForegroundWindow(process);
	if(isOwn(window)) {
		QJsonObject message;
		message.insert(QStringLiteral("links"), QJsonArray::fromStringList(links));
		message.insert(QStringLiteral("hubs"), QJsonArray::fromStringList(hubs));
		const auto text = QJsonDocument(message).toJson(QJsonDocument::Compact);
		return send(window, Own, text.constData(), static_cast<size_t>(text.size()), timeoutMilliseconds);
	}

	// The program of win32/ comes to the front as one of its own copies has it do, and takes one link at a time.
	::SetForegroundWindow(window);
	if(::IsIconic(window)) {
		::ShowWindow(window, SW_RESTORE);
	}
	QStringList lines;
	for(const auto& link: links + hubs) {
		lines << (link.endsWith(QLatin1String(".dcext2"), Qt::CaseInsensitive) ? QStringLiteral("dcext2:") + link : link);
	}
	if(lines.isEmpty()) {
		lines << QString();
	}
	bool taken = false;
	for(const auto& line: lines) {
		const auto text = line.toStdWString();
		taken = send(window, CommandLine, text.c_str(), (text.size() + 1) * sizeof(wchar_t), timeoutMilliseconds) || taken;
	}
	return taken;
}

bool SingleInstance::listen(const QString& profileFolder) {
	auto& window = NativeWindow::instance();
	if(!window.handle()) {
		return false;
	}
	numbers.clear();
	for(const auto& id: profileIds(ss(profileFolder))) {
		numbers.push_back(id.number);
	}
	window.on(question(), [this](WPARAM number, LPARAM) -> LRESULT {
		return std::find(numbers.begin(), numbers.end(), static_cast<unsigned long>(number)) != numbers.end() ? yes() : 0;
	});
	window.on(WM_COPYDATA, [this](WPARAM, LPARAM parameter) -> LRESULT {
		// (It is there only until this returns, and any program of the user can send one.)
		const auto* const message = reinterpret_cast<const COPYDATASTRUCT*>(parameter);
		if(!message || message->dwData > INT_MAX || message->cbData > maxMessage || (message->cbData && !message->lpData)) {
			return FALSE;
		}
		return take(static_cast<int>(message->dwData), QByteArray(static_cast<const char*>(message->lpData), static_cast<qsizetype>(message->cbData)));
	});
	return true;
}

bool SingleInstance::take(int kind, const QByteArray& data) {
	QStringList links, hubs;
	if(kind == Own) {
		const auto document = QJsonDocument::fromJson(data);
		if(!document.isObject()) {
			return false;
		}
		const auto strings = [&document](const char* name) {
			QStringList list;
			for(const auto& value: document.object().value(QString::fromLatin1(name)).toArray()) {
				list << value.toString();
			}
			return list;
		};
		links = strings("links");
		hubs = strings("hubs");
	} else if(kind == CommandLine) {
		// The text ends with the message, or where it says so.
		std::wstring line(static_cast<size_t>(data.size()) / sizeof(wchar_t), L'\0');
		std::copy_n(data.constData(), line.size() * sizeof(wchar_t), reinterpret_cast<char*>(&line[0]));
		line.resize(std::min(line.find(L'\0'), line.size()));
		for(auto& word: wordsOf(line)) {
			links << (word.startsWith(QLatin1String("dcext2:"), Qt::CaseInsensitive) ? word.mid(7) : word);
		}
	} else {
		return false;
	}
	// Later: the other program waits for this to return, and opening a link can ask the user something.
	QMetaObject::invokeMethod(this, [this, links, hubs] { Q_EMIT received(links, hubs, QString()); }, Qt::QueuedConnection);
	return true;
}

} // namespace nox
