/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "ChatCommands.h"

#include "Convert.h"
#include "Core.h"

#include <cstdlib>

#include <QCoreApplication>
#include <QDesktopServices>
#include <QObject>
#include <QRandomGenerator>
#include <QUrl>

#include <dcpp/connection/ThrottleManager.h>
#include <dcpp/core/version.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace ChatCommands {

namespace {

const char* const advertisements[] = {
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I'm a happy NoxDC++ user. You could be happy too.\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- Neo-...what? Nope...never heard of it...\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- Evolution of species: Ape --> Man\n-- Evolution of science: \"The Earth is Flat\" --> \"The Earth is Round\"\n-- Evolution of DC: NMDC --> ADC\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I share, therefore I am.\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I came, I searched, I found...\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I came, I shared, I sent...\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I can fully configure the toolbar, can you?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I don't have to see any ads, do you?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- My client supports passive-passive downloads, does yours?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I can refresh my opened file lists, can you?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- I can get help for every part of GUI and settings in my client, can you?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- My client automatically detects the connection, does yours?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- My client keeps track of all the recent opened windows, does yours?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- These addies are pretty annoying, aren't they? Get revenge by sending them yourself!\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- My client supports secure communication and transfers, does yours?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- My client supports grouping favorite hubs, does yours?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- My client supports segmented downloading, does yours?\n"),
	QT_TRANSLATE_NOOP("ChatCommands", "\n-- My client supports browsing file lists, does yours?\n"),
};

struct Description {
	const char* commands;
	const char* text;
};

// The commands of the Windows program, in the order it lists them. The reports that read the Windows system
// (/stats and its relatives) are listed in the part of the help that says they are not in this version.
const Description descriptions[] = {
	{ "/me", QT_TRANSLATE_NOOP("ChatCommands", "Speak as a third person.") },
	{ "/refresh", QT_TRANSLATE_NOOP("ChatCommands", "Manually refreshes NoxDC++'s share list by going through the shared directories and adding new folders and files. NoxDC++ automatically refreshes once an hour by default, and also refreshes after the list of shared directories is changed.") },
	{ "/slots #", QT_TRANSLATE_NOOP("ChatCommands", "Sets the current number of upload slots to the number you specify. If this is less than the current number of slots, no uploads are canceled.") },
	{ "/dslots #", QT_TRANSLATE_NOOP("ChatCommands", "Sets the current number of download slots to the number you specify. If this is less than the current number of slots, no downloads are canceled.") },
	{ "/search <string>", QT_TRANSLATE_NOOP("ChatCommands", "Opens a new search window and searches for the specified string in this hub. In a private message, it searches the hub that the messages go through. You can select more hubs in the search window.") },
	{ "/clear [lines to keep]", QT_TRANSLATE_NOOP("ChatCommands", "Clears the current window of all text. Optionally, you can specify how many of the latest (most recent) lines should be kept.") },
	{ "/dc++", QT_TRANSLATE_NOOP("ChatCommands", "Sends a random NoxDC++ advertising message to the chat, including a link to the NoxDC++ homepage and the version number.") },
	{ "/away [message]", QT_TRANSLATE_NOOP("ChatCommands", "Sets Away status. New private message windows will be responded to, once, with the message you specified, or the default away message configured in the Personal information settings page.") },
	{ "/back", QT_TRANSLATE_NOOP("ChatCommands", "Un-sets Away status.") },
	{ "/d <search string>", QT_TRANSLATE_NOOP("ChatCommands", "Launches your default web browser to the DuckDuckGo search engine with the specified search.") },
	{ "/g <search string>", QT_TRANSLATE_NOOP("ChatCommands", "Launches your default web browser to the Google search engine with the specified search.") },
	{ "/imdb <imdb query>", QT_TRANSLATE_NOOP("ChatCommands", "Launches your default web browser to the Internet Movie Database (imdb) with the specified query.") },
	{ "/rebuild", QT_TRANSLATE_NOOP("ChatCommands", "Rebuilds the hash database (HashStore.sqlite3), removing entries for files that are no longer shared, or old hashes for files that have since changed.") },
	{ "/log <status, system, downloads, uploads>", QT_TRANSLATE_NOOP("ChatCommands", "If no parameter is specified, it opens the log for the hub or private chat with the associated application. If one of the parameters is specified it opens that log file. The status log is available only in the hub window.") },
	{ "/help", QT_TRANSLATE_NOOP("ChatCommands", "Displays available commands. (The ones listed on this page.) Optionally, you can specify \"brief\" to have a brief listing.") },
	{ "/u <url>", QT_TRANSLATE_NOOP("ChatCommands", "Launches your default web browser with the given URL.") },
	{ "/f <search string>", QT_TRANSLATE_NOOP("ChatCommands", "Highlights the last occourrence of the specified search string in the chat window.") },
	{ "/download #", QT_TRANSLATE_NOOP("ChatCommands", "Set the download speed limit in KiBs. Zero or omitted value disables the limit.") },
	{ "/upload #", QT_TRANSLATE_NOOP("ChatCommands", "Set the upload speed limit in KiBs. Zero or omitted value disables the limit.") },
	{ "/close", QT_TRANSLATE_NOOP("ChatCommands", "Closes the current window.") },
};

QString openUrl(const QString& base, const QString& query) {
	QDesktopServices::openUrl(QUrl(base + qs(dcpp::Util::encodeURI(ss(query)))));
	return QString();
}

QString speedStatus(int setting, const QString& parameter, bool upload) {
	// What strtoll reads: the number at the start, and 0 for a word.
	const qint64 number = std::strtoll(ss(parameter).c_str(), nullptr, 10);
	if(number < 0 || number > dcpp::ThrottleManager::MAX_LIMIT) {
		return QObject::tr("Invalid speed value");
	}
	dcpp::ThrottleManager::setSetting(dcpp::ThrottleManager::getCurSetting(static_cast<dcpp::SettingsManager::IntSetting>(setting)), static_cast<int>(number));
	if(upload) {
		return number ? QObject::tr("Upload limit set to %1 KiB/s").arg(number) : QObject::tr("Upload limit disabled");
	}
	return number ? QObject::tr("Download limit set to %1 KiB/s").arg(number) : QObject::tr("Download limit disabled");
}

bool isReport(const QString& command) {
	static const char* const names[] = { "stats", "sysinfo", "si", "netstat", "ns", "diskinfo", "di", "diskfree", "df", "uptime", "ut",
		"osinfo", "os", "cinfo", "ci", "libs" };
	for(const char* name : names) {
		if(command.compare(QLatin1String(name), Qt::CaseInsensitive) == 0) {
			return true;
		}
	}
	return false;
}

} // namespace

void split(const QString& line, QString& command, QString& parameter) {
	const auto space = line.indexOf(QLatin1Char(' '));
	if(space >= 0) {
		parameter = line.mid(space + 1);
		command = line.mid(1, space - 1);
	} else {
		parameter.clear();
		command = line.mid(1);
	}
}

CommandResult check(const QString& line, const QString& hubUrl) {
	Q_UNUSED(hubUrl);
	CommandResult result;
	QString command, parameter;
	split(line, command, parameter);
	auto is = [&command](const char* name) { return command.compare(QLatin1String(name), Qt::CaseInsensitive) == 0; };
	result.handled = true;

	if(isReport(command)) {
		result.status = QObject::tr("The system reports (/stats, /netstat, /diskinfo, /diskfree, /uptime, /osinfo, /cinfo, /libs) are not in the Linux version yet.");
	} else if(is("log")) {
		auto* logs = dcpp::LogManager::getInstance();
		const QString which = parameter.trimmed();
		dcpp::LogManager::Area area;
		if(which.compare(QLatin1String("system"), Qt::CaseInsensitive) == 0) {
			area = dcpp::LogManager::SYSTEM;
		} else if(which.compare(QLatin1String("downloads"), Qt::CaseInsensitive) == 0) {
			area = dcpp::LogManager::DOWNLOAD;
		} else if(which.compare(QLatin1String("uploads"), Qt::CaseInsensitive) == 0) {
			area = dcpp::LogManager::UPLOAD;
		} else {
			// "status" and the plain /log belong to the window of the hub or chat.
			result.handled = false;
			return result;
		}
		QDesktopServices::openUrl(QUrl::fromLocalFile(qs(dcpp::Util::validateFileName(logs->getPath(area)))));
	} else if(is("me")) {
		result.message = parameter;
		result.thirdPerson = true;
	} else if(is("refresh")) {
		try {
			dcpp::ShareManager::getInstance()->setDirty();
			dcpp::ShareManager::getInstance()->refresh(true);
		} catch(const dcpp::ShareException& e) {
			result.status = qs(e.getError());
		}
	} else if(is("slots")) {
		const int slots = dcpp::Util::toInt(ss(parameter));
		if(slots > 0) {
			dcpp::ThrottleManager::setSetting(dcpp::ThrottleManager::getCurSetting(dcpp::SettingsManager::SLOTS), slots);
			result.status = QObject::tr("Slots set");
		} else {
			result.status = QObject::tr("Invalid number of slots");
		}
	} else if(is("dslots")) {
		const int slots = dcpp::Util::toInt(ss(parameter));
		if(slots >= 0) {
			dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::DOWNLOAD_SLOTS, slots);
			result.status = QObject::tr("Download slots set");
		} else {
			result.status = QObject::tr("Invalid number of slots");
		}
	} else if(is("search")) {
		if(!parameter.trimmed().isEmpty()) {
			result.search = parameter;
		} else {
			result.status = QObject::tr("Specify a search string");
		}
	} else if(is("dc++")) {
		const int count = static_cast<int>(sizeof(advertisements) / sizeof(advertisements[0]));
		result.message = QCoreApplication::translate("ChatCommands", advertisements[QRandomGenerator::global()->bounded(count)])
			+ QStringLiteral("-- https://github.com/iceman50/NoxDCPlusPlus <") + QStringLiteral(APPNAME) + QLatin1Char(' ') + qs(dcpp::versionString) + QLatin1Char('>');
	} else if(is("away")) {
		if(dcpp::Util::getAway() && parameter.isEmpty()) {
			dcpp::Util::setAway(false);
			result.status = QObject::tr("Away mode off");
		} else {
			dcpp::Util::setAway(true);
			dcpp::Util::setAwayMessage(ss(parameter));
			const auto message = qs(dcpp::Util::getAwayMessage());
			result.status = QObject::tr("Away mode on: %1").arg(message.isEmpty() ? QObject::tr("No away message") : message);
		}
	} else if(is("back")) {
		dcpp::Util::setAway(false);
		result.status = QObject::tr("Away mode off");
	} else if(is("d")) {
		result.status = parameter.isEmpty() ? QObject::tr("Specify a search string") : openUrl(QStringLiteral("https://www.duckduckgo.com/?q="), parameter);
	} else if(is("g")) {
		result.status = parameter.isEmpty() ? QObject::tr("Specify a search string") : openUrl(QStringLiteral("https://www.google.com/search?q="), parameter);
	} else if(is("imdb")) {
		result.status = parameter.isEmpty() ? QObject::tr("Specify a search string") : openUrl(QStringLiteral("https://www.imdb.com/find?q="), parameter);
	} else if(is("u")) {
		if(parameter.isEmpty()) {
			result.status = QObject::tr("Specify a URL");
		} else {
			QDesktopServices::openUrl(QUrl(qs(dcpp::Util::encodeURI(ss(parameter)))));
		}
	} else if(is("rebuild")) {
		// A rebuild drops the hashes of files no scan has looked at since startup; while the share is still being
		// scanned, that would include files that are still shared.
		auto* shares = dcpp::ShareManager::getInstance();
		if(shares->isRefreshing() || !shares->isShareVerified()) {
			result.status = QObject::tr("The share is being refreshed; rebuild the hash database once the refresh has finished");
		} else {
			dcpp::HashManager::getInstance()->rebuild();
		}
	} else if(is("upload")) {
		result.status = speedStatus(dcpp::SettingsManager::MAX_UPLOAD_SPEED_MAIN, parameter, true);
	} else if(is("download")) {
		result.status = speedStatus(dcpp::SettingsManager::MAX_DOWNLOAD_SPEED_MAIN, parameter, false);
	} else if(is("lock") || is("about:config") || is("ac") || is("a:c")) {
		result.status = QObject::tr("This command is not in the Linux version yet.");
	} else {
		result.handled = false;
	}
	return result;
}

QString descriptiveCommands() {
	QString text;
	for(const auto& entry : descriptions) {
		text += QLatin1Char('\n') + QString::fromLatin1(entry.commands) + QStringLiteral("\n\t") + QCoreApplication::translate("ChatCommands", entry.text);
	}
	return text;
}

QString briefCommands() {
	return QStringLiteral("/refresh, /me <msg>, /slots #, /dslots #, /search <string>, /clear [lines to keep], /dc++, /away <msg>, /back, "
		"/d <searchstring>, /g <searchstring>, /imdb <imdbquery>, /rebuild, /log [type], /help [brief], /u <url>, /f <string>, "
		"/download [#], /upload [#], /close");
}

} // namespace ChatCommands

} // namespace nox
