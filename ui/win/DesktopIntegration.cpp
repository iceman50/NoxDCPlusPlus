/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Where Windows has what a program opens and starts with: the registry of the user. The keys are those of the older program
// (util/ShellIntegration.cpp), so that one of the two takes over from the other instead of standing beside it.

#include "../Core.h"

#include "../DesktopIntegration.h"

#include "../Convert.h"
#include "../Paths.h"
#include "../Platform.h"

#include <string>

#include <shlobj.h>

#include <QCoreApplication>
#include <QDir>
#include <QStringList>

#include <dcpp/util/Util.h>

namespace nox::desktop {

namespace {

QString tr(const char* text) {
	return QCoreApplication::translate("DesktopIntegration", text);
}

const wchar_t* wide(const QString& text) {
	return reinterpret_cast<const wchar_t*>(text.utf16());
}

const QString classes = QStringLiteral("Software\\Classes\\");
const QString command = QStringLiteral("\\Shell\\Open\\Command");
const QString run = QStringLiteral("Software\\Microsoft\\Windows\\CurrentVersion\\Run");
/** The entry of this program there, which the older program has made as well. */
const QString runName = QStringLiteral("NoxDC++");

/** A text of the registry of the user; empty when it is not there. */
QString value(const QString& key, const QString& name = QString()) {
	DWORD size = 0;
	if(::RegGetValueW(HKEY_CURRENT_USER, wide(key), name.isEmpty() ? nullptr : wide(name), RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS) {
		return QString();
	}
	std::wstring text(size / sizeof(wchar_t) + 1, L'\0');
	size = static_cast<DWORD>(text.size() * sizeof(wchar_t));
	if(::RegGetValueW(HKEY_CURRENT_USER, wide(key), name.isEmpty() ? nullptr : wide(name), RRF_RT_REG_SZ, nullptr, &text[0], &size) != ERROR_SUCCESS) {
		return QString();
	}
	return QString::fromWCharArray(text.c_str());
}

/** Writes one, with the key it is in. Returns what went wrong, or nothing. */
QString setValue(const QString& key, const QString& name, const QString& text) {
	const auto error = ::RegSetKeyValueW(HKEY_CURRENT_USER, wide(key), name.isEmpty() ? nullptr : wide(name), REG_SZ, text.utf16(),
		static_cast<DWORD>((static_cast<size_t>(text.size()) + 1) * sizeof(wchar_t)));
	return error == ERROR_SUCCESS ? QString() : tr("Cannot write %1: %2").arg(QStringLiteral("HKEY_CURRENT_USER\\") + key, qt_error_string(error));
}

/** The profile folder when it is not the usual one: a link that is opened later is for this copy, so its folder is named. */
QString otherProfile() {
	const auto folder = systemPath(QDir::cleanPath(qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG))));
	return folder.compare(systemPath(QDir::cleanPath(platform::defaultProfile())), Qt::CaseInsensitive) == 0 ? QString() : folder;
}

/** How Windows starts this program, with the profile in use. */
QString startLine() {
	const auto profile = otherProfile();
	return quoted(systemPath(QCoreApplication::applicationFilePath())) + (profile.isEmpty() ? QString() : QStringLiteral(" --config ") + quoted(profile));
}

/** The same for something that is opened. What stands behind the "--" is never taken for an option, whatever a link looks like. */
QString openLine() {
	return startLine() + QStringLiteral(" -- \"%1\"");
}

struct Type {
	QString name;
	QString description;
	bool isLink;
};

QList<Type> typesOf(Kind kind) {
	const auto link = [](const char* name, const char* description) { return Type { QString::fromLatin1(name), QString::fromLatin1(description), true }; };
	switch(kind) {
	case Kind::Hubs:
		return { link("adc", "URL:Direct Connect Protocol"), link("adcs", "URL:Direct Connect Protocol"), link("dchub", "URL:Direct Connect Protocol"),
			link("nmdcs", "URL:Direct Connect Protocol") };
	case Kind::Magnets: return { link("magnet", "URL:Magnet") };
	case Kind::Plugins: return { Type { QStringLiteral(".dcext2"), QStringLiteral("NoxDC++ plugin"), false } };
	}
	return {};
}

bool isOurs(const Type& type) {
	return value(classes + type.name + command).compare(openLine(), Qt::CaseInsensitive) == 0;
}

/** The user chose another program for it (in the settings of Windows), which counts more than what a program asks for. */
bool isGivenAway(const Type& type) {
	const auto folder = type.isLink ? QStringLiteral("Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\") :
		QStringLiteral("Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\");
	const auto choice = value(folder + type.name + QStringLiteral("\\UserChoice"), QStringLiteral("ProgId"));
	return !choice.isEmpty() && choice.compare(type.name, Qt::CaseInsensitive) != 0;
}

} // unnamed namespace

QString quoted(const QString& argument) {
	// The rules of CommandLineToArgvW: a backslash means itself, but for the ones right before a quote.
	QString text;
	int backslashes = 0;
	for(const auto letter: argument) {
		if(letter == QLatin1Char('\\')) {
			++backslashes;
			continue;
		}
		text += QString(letter == QLatin1Char('"') ? 2 * backslashes + 1 : backslashes, QLatin1Char('\\')) + letter;
		backslashes = 0;
	}
	return QLatin1Char('"') + text + QString(2 * backslashes, QLatin1Char('\\')) + QLatin1Char('"');
}

QString programOf(const QString& line) {
	// (The name of a program can hold no quotes.)
	const auto text = line.trimmed();
	return text.startsWith(QLatin1Char('"')) ? text.section(QLatin1Char('"'), 1, 1) : text.section(QLatin1Char(' '), 0, 0);
}

bool startsWithSession() {
	return value(run, runName).compare(startLine(), Qt::CaseInsensitive) == 0;
}

QString setStartsWithSession(bool on) {
	if(on) {
		return setValue(run, runName, startLine());
	}
	// The entry of another copy, or of another profile, is not this program's to take away.
	if(startsWithSession()) {
		const auto error = ::RegDeleteKeyValueW(HKEY_CURRENT_USER, wide(run), wide(runName));
		if(error != ERROR_SUCCESS) {
			return tr("Cannot write %1: %2").arg(QStringLiteral("HKEY_CURRENT_USER\\") + run, qt_error_string(error));
		}
	}
	return QString();
}

bool opens(Kind kind) {
	for(const auto& type: typesOf(kind)) {
		if(!isOurs(type) || isGivenAway(type)) {
			return false;
		}
	}
	return true;
}

QString updateEntries() {
	const auto program = quoted(systemPath(QCoreApplication::applicationFilePath()));
	// (An entry without a profile is for the usual one.)
	if(!otherProfile().isEmpty()) {
		return QString();
	}
	for(const auto kind: { Kind::Hubs, Kind::Magnets, Kind::Plugins }) {
		for(const auto& type: typesOf(kind)) {
			const auto line = value(classes + type.name + command);
			if(line.compare(program + QStringLiteral(" \"%1\""), Qt::CaseInsensitive) == 0 ||
				line.compare(program + QStringLiteral(" \"dcext2:%1\""), Qt::CaseInsensitive) == 0)
			{
				setValue(classes + type.name + command, QString(), openLine());
			}
		}
	}
	return QString();
}

QString setOpens(Kind kind, bool on) {
	QString problem;
	for(const auto& type: typesOf(kind)) {
		const auto key = classes + type.name;
		if(on) {
			const auto program = systemPath(QCoreApplication::applicationFilePath());
			for(const auto& error: { setValue(key, QString(), type.description), type.isLink ? setValue(key, QStringLiteral("URL Protocol"), QString()) : QString(),
				setValue(key + QStringLiteral("\\DefaultIcon"), QString(), program), setValue(key + command, QString(), openLine()) })
			{
				if(problem.isEmpty()) {
					problem = error;
				}
			}
			if(problem.isEmpty() && isGivenAway(type)) {
				problem = tr("Windows is set to open %1 with another program. You can change that in the Windows settings, under Apps > Default apps.")
					.arg(type.isLink ? type.name + QLatin1Char(':') : type.name);
			}
		} else if(isOurs(type)) {
			const auto error = ::RegDeleteTreeW(HKEY_CURRENT_USER, wide(key));
			if(error != ERROR_SUCCESS && error != ERROR_FILE_NOT_FOUND && problem.isEmpty()) {
				problem = tr("Cannot write %1: %2").arg(QStringLiteral("HKEY_CURRENT_USER\\") + key, qt_error_string(error));
			}
		}
	}
	::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
	return problem;
}

// Only Wayland has these.

bool onWayland() { return false; }
void pretendWayland(int) { }
void setActivationToken(const QString&) { }
bool hasActivationToken() { return false; }
void forgetActivationToken() { }
QString minimizeNote() { return QString(); }

} // namespace nox::desktop
