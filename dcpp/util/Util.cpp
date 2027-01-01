/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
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

#include "stdinc.h"
#include <dcpp/util/Util.h>

#ifdef _WIN32

#include <dcpp/core/header/w.h>
#include <iphlpapi.h>
#include <shlobj.h>

#endif

#include <algorithm>
#include <cmath>

#include <dcpp/user/CID.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/util/text/StringTokenizer.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/version.h>

#ifndef _WIN32
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/utsname.h>
#include <cctype>
#include <cstring>
#include <ifaddrs.h>
#include <net/if.h>
#endif
#include <clocale>

namespace dcpp {

using std::abs;
using std::make_pair;

string Util::emptyString;
wstring Util::emptyStringW;
tstring Util::emptyStringT;

uint8_t Util::away = 0;
bool Util::idleAway = false;
string Util::awayMsg;
time_t Util::awayTime;

string Util::paths[Util::PATH_LAST];

bool Util::localMode = true;
StringList Util::unreadable;

extern "C" void bz_internal_error(int errcode) {
	dcdebug("bzip2 internal error: %d\n", errcode);
}

#ifdef _WIN32
// def taken from <gettextP.h>
extern "C" const char *_nl_locale_name_default(void);
#endif

#ifdef _WIN32

namespace {

tstring getModuleFileName() {
	tstring value(MAX_PATH, _T('\0'));
	while(true) {
		const auto length = ::GetModuleFileName(nullptr, &value[0], static_cast<DWORD>(value.size()));
		if(!length) {
			return tstring();
		}
		if(length < value.size()) {
			value.resize(length);
			return value;
		}
		if(value.size() >= 32768) {
			return tstring();
		}
		value.resize(std::min<size_t>(value.size() * 2, 32768), _T('\0'));
	}
}

string getKnownFolderPath(const GUID& folder, const string& fallback = string()) {
	PWSTR path = nullptr;
	if(::SHGetKnownFolderPath(folder, 0, nullptr, &path) != S_OK) {
		return fallback;
	}
	const auto result = Text::fromT(path);
	::CoTaskMemFree(path);
	return result;
}

tstring getShortPath(const tstring& path) {
	const auto nativePath = File::toNativePath(Text::fromT(path));
	const auto required = ::GetShortPathName(nativePath.c_str(), nullptr, 0);
	if(!required) {
		return tstring();
	}
	tstring result(required, _T('\0'));
	const auto length = ::GetShortPathName(nativePath.c_str(), &result[0], required);
	if(!length || length >= required) {
		return tstring();
	}
	result.resize(length);
	if(result.compare(0, 8, _T("\\\\?\\UNC\\")) == 0) {
		result.replace(0, 8, _T("\\\\"));
	} else if(result.compare(0, 4, _T("\\\\?\\")) == 0) {
		result.erase(0, 4);
	}
	return result;
}

// Folder identifiers are declared locally so builds using older MinGW SDK
// headers still get the dynamically allocated known-folder API.
const GUID roamingAppData = {0x3eb685db, 0x65f9, 0x4cf6, {0xa0, 0x3a, 0xe3, 0xef, 0x65, 0x72, 0x9f, 0x3d}};
const GUID localAppData = {0xf1b32785, 0x6fba, 0x4fcf, {0x9d, 0x55, 0x7b, 0x8e, 0x7f, 0x15, 0x70, 0x91}};
const GUID documents = {0xfdd39ad0, 0x238f, 0x46af, {0xad, 0xb4, 0x6c, 0x85, 0x48, 0x03, 0x69, 0xc7}};
const GUID downloads = {0x374de290, 0x123f, 0x4565, {0x91, 0x64, 0x39, 0xc4, 0x92, 0x5e, 0x46, 0x7b}};

string getDownloadsPath(const string& def) {
	const auto path = getKnownFolderPath(downloads);
	return path.empty() ? def + "Downloads\\" : path + "\\";
}

}

#endif

void Util::initialize(PathsMap pathOverrides) {
	Text::initialize();

	std::random_device dev;
	mt.seed(dev());

#ifdef _WIN32
	string exePath = Util::getFilePath(Text::fromT(getModuleFileName()));

	// Global config path is DC++ executable path...
	paths[PATH_GLOBAL_CONFIG] = exePath;

	paths[PATH_USER_CONFIG] = paths[PATH_GLOBAL_CONFIG];

	loadBootConfig();

	if(!File::isAbsolute(paths[PATH_USER_CONFIG])) {
		paths[PATH_USER_CONFIG] = paths[PATH_GLOBAL_CONFIG] + paths[PATH_USER_CONFIG];
	}

	paths[PATH_USER_CONFIG] = validateFileName(paths[PATH_USER_CONFIG]);

	if(localMode) {
		paths[PATH_USER_LOCAL] = paths[PATH_USER_CONFIG];

		paths[PATH_DOWNLOADS] = paths[PATH_USER_CONFIG] + "Downloads\\";

	} else {
		const auto roamingPath = getKnownFolderPath(roamingAppData);
		if(!roamingPath.empty()) {
			paths[PATH_USER_CONFIG] = roamingPath + "\\NoxDC++\\";
		}

		paths[PATH_DOWNLOADS] = getDownloadsPath(paths[PATH_USER_CONFIG]);

		const auto localPath = getKnownFolderPath(localAppData);
		paths[PATH_USER_LOCAL] = localPath.empty() ? paths[PATH_USER_CONFIG] : localPath + "\\NoxDC++\\";
	}

	paths[PATH_RESOURCES] = exePath;

	// libintl doesn't support wide path names so we use the short (8.3) format.
	// https://sourceforge.net/p/gnuwin32/discussion/74807/thread/724990a4/
	tstring localePath_ = Text::toT(exePath) + _T("locale\\");
	paths[PATH_LOCALE] = Text::fromT(getShortPath(localePath_));

#else
	paths[PATH_GLOBAL_CONFIG] = "/etc/";
	const char* home_ = getenv("HOME");
	string home = home_ ? Text::toUtf8(home_) : "/tmp/";

	paths[PATH_USER_CONFIG] = home + "/.noxdc++/";

	loadBootConfig();

	if(!File::isAbsolute(paths[PATH_USER_CONFIG])) {
		paths[PATH_USER_CONFIG] = paths[PATH_GLOBAL_CONFIG] + paths[PATH_USER_CONFIG];
	}

	paths[PATH_USER_CONFIG] = validateFileName(paths[PATH_USER_CONFIG]);

	if(localMode) {
		// @todo implement...
	}

	paths[PATH_USER_LOCAL] = paths[PATH_USER_CONFIG];
	paths[PATH_RESOURCES] = "/usr/share/";
	paths[PATH_LOCALE] = paths[PATH_RESOURCES] + "locale/";
	paths[PATH_DOWNLOADS] = home + "/Downloads/";
#endif

	paths[PATH_FILE_LISTS] = paths[PATH_USER_LOCAL] + "FileLists" PATH_SEPARATOR_STR;
	paths[PATH_HUB_LISTS] = paths[PATH_USER_LOCAL] + "HubLists" PATH_SEPARATOR_STR;
	paths[PATH_NOTEPAD] = paths[PATH_USER_CONFIG] + "Notepad.txt";

	// Override core generated paths
	for(auto& it: pathOverrides) {
		if(!it.second.empty())
			paths[it.first] = it.second;
	}

	File::ensureDirectory(paths[PATH_USER_CONFIG]);
	File::ensureDirectory(paths[PATH_USER_LOCAL]);

}

void Util::migrate(const string& file) {
	if(localMode) {
		return;
	}

	if(File::getSize(file) != -1) {
		return;
	}

	string fname = getFileName(file);
	string old = paths[PATH_GLOBAL_CONFIG] + fname;
	if(File::getSize(old) == -1) {
		return;
	}

	File::renameFile(old, file);
}

bool Util::keepUnreadable(const string& file, const string& error) noexcept {
	bool copied = false;
	try {
		if(File::getSize(file) <= 0) {
			return false;
		}
		string text;
		try {
			const auto stamped = file + formatTime(".bad-%Y%m%d-%H%M%S", time(nullptr));
			auto kept = stamped;
			for(int n = 2; File::getSize(kept) != -1 && n < 100; ++n) {
				kept = stamped + "-" + std::to_string(n);
			}
			File::copyFile(file, kept);
			copied = true;
			text = str(F_("%1% is damaged or cannot be read (%2%): some or all of what it had is missing. A copy of the file is kept as %3%") %
				file % error % kept);
		} catch(const Exception& e) {
			text = str(F_("%1% is damaged or cannot be read (%2%): some or all of what it had is missing. No copy of it could be made: %3%") %
				file % error % e.getError());
		}
		unreadable.push_back(text);
		if(auto log = LogManager::getInstance()) {
			log->message(text, LogMessage::SEV_ERROR, _("Settings"));
		}
	} catch(...) { }
	return copied;
}

void Util::reportUnsaved(const string& file, const string& error) noexcept {
	try {
		static std::mutex mutex;
		static std::map<string, std::pair<string, uint64_t>> reported;
		{
			std::lock_guard<std::mutex> l(mutex);
			const auto now = GET_TICK();
			auto& [reason, tick] = reported[file];
			if(tick && reason == error && now - tick < 60 * 60 * 1000) {
				return;
			}
			reason = error;
			tick = std::max<uint64_t>(now, 1);
		}
		if(auto log = LogManager::getInstance()) {
			log->message(str(F_("%1% could not be saved: %2%") % file % error), LogMessage::SEV_ERROR, _("Settings"));
		}
	} catch(...) { }
}

string Util::getLegacyProfilePath(bool local) {
#ifdef _WIN32
	const auto path = getKnownFolderPath(local ? localAppData : roamingAppData);
	return path.empty() ? path : path + "\\DC++\\";
#else
	// DC++ keeps both its settings and its data in one folder here.
	(void)local;
	const char* home = getenv("HOME");
	return home && *home ? string(home) + "/.dc++/" : string();
#endif
}

void Util::loadBootConfig() {
	// Load boot settings
	try {
		SimpleXML boot;
		boot.fromXML(File(getPath(PATH_GLOBAL_CONFIG) + "noxboot.xml", File::READ, File::OPEN).read());
		boot.stepIn();

		if(boot.findChild("LocalMode")) {
			localMode = boot.getChildData() != "0";
		}

		if(boot.findChild("ConfigPath")) {
			ParamMap params;
#ifdef _WIN32
			/// @todo load environment variables instead? would make it more useful on *nix
			params["APPDATA"] = []() -> string {
				return getKnownFolderPath(roamingAppData);
			};
			params["PERSONAL"] = []() -> string {
				return getKnownFolderPath(documents);
			};
#endif
			paths[PATH_USER_CONFIG] = Util::formatParams(boot.getChildData(), params);
		}
	} catch(const Exception& ) {
		// Unable to load boot settings...
	}
}

namespace {

// The locale the system asks for, e.g. "en_US" (the bundled libintl's answer on Windows).
string systemLocaleName() {
#ifdef _WIN32
	return _nl_locale_name_default();
#else
	// glibc has no such call; its own order is LC_ALL, LC_MESSAGES, LANG. Drop ".UTF-8" and "@euro".
	for(const char* variable: { "LC_ALL", "LC_MESSAGES", "LANG" }) {
		const char* value = getenv(variable);
		if(value && *value) {
			string name(value);
			name.resize(name.find_first_of(".@") == string::npos ? name.size() : name.find_first_of(".@"));
			return name;
		}
	}
	return string();
#endif
}

} // namespace

string Util::getIETFLang() {
	auto lang = SETTING(LANGUAGE);
	if(lang.empty()) {
		lang = systemLocaleName();
	}
	if(lang.empty() || lang == "C") {
		lang = "en-US";
	}

	// replace separation signs by hyphens.
	size_t i = 0;
	while((i = lang.find_first_of("_@.", i)) != string::npos) {
		lang[i] = '-';
		++i;
	}

	return lang;
}

#ifdef _WIN32
static const char badChars[] = {
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
	17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
	31, '<', '>', '/', '"', '|', '?', '*', 0
};
#else

static const char badChars[] = {
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
	17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
	31, '<', '>', '\\', '"', '|', '?', '*', 0
};
#endif

/**
 * Replaces all strange characters in a file with '_'
 * @todo Check for invalid names such as nul and aux...
 */
string Util::validateFileName(string tmp) {
	string::size_type i = 0;

	// Directional formatting and Unicode line breaks are valid in Windows file names but make a
	// name such as "photo<U+202E>gpj.exe" show as "photoexe.jpg", in DC++ and in Explorer.
	// Show where they were instead.
	for(i = 0; i < tmp.size(); ++i) {
		auto length = Text::directionalFormattingLength(tmp, i);
		if(!length && Text::lineBreakLength(tmp, i) == 3) length = 3;
		if(length) {
			tmp.replace(i, length, Text::replacementChar);
			i += Text::replacementChar.size() - 1;
		}
	}
	i = 0;

	// Then, eliminate forbidden chars
	while( (i = tmp.find_first_of(badChars, i)) != string::npos) {
		tmp[i] = '_';
		i++;
	}

	// Then, eliminate all ':' that are not the second letter ("c:\...")
	i = 0;
	while( (i = tmp.find(':', i)) != string::npos) {
		if(i == 1) {
			i++;
			continue;
		}
		tmp[i] = '_';
		i++;
	}

	for(const char separator: { '\\', '/' }) {
		// Remove the .\ that doesn't serve any purpose
		string kept;
		kept.reserve(tmp.size());
		for(i = 0; i < tmp.size(); ++i) {
			if(tmp[i] == '.' && i + 1 < tmp.size() && tmp[i + 1] == separator && !kept.empty() && kept.back() == separator) {
				++i;
			} else {
				kept += tmp[i];
			}
		}
		tmp = std::move(kept);
	}

	for(const char separator: { '\\', '/' }) {
		// Remove any double \\ that are not at the beginning of the path...
		string kept;
		kept.reserve(tmp.size());
		for(const auto c: tmp) {
			if(c != separator || kept.size() < 2 || kept.back() != separator) {
				kept += c;
			}
		}
		tmp = std::move(kept);
	}

	// And last, but not least, the infamous ..\! ...
	i = 0;
	while( ((i = tmp.find("\\..\\", i)) != string::npos) ) {
		tmp[i + 1] = '_';
		tmp[i + 2] = '_';
		tmp[i + 3] = '_';
		i += 2;
	}
	i = 0;
	while( ((i = tmp.find("/../", i)) != string::npos) ) {
		tmp[i + 1] = '_';
		tmp[i + 2] = '_';
		tmp[i + 3] = '_';
		i += 2;
	}

	// Dots at the end of path names aren't popular
	i = 0;
	while( ((i = tmp.find(".\\", i)) != string::npos) ) {
		tmp[i] = '_';
		i += 1;
	}
	i = 0;
	while( ((i = tmp.find("./", i)) != string::npos) ) {
		tmp[i] = '_';
		i += 1;
	}


	return tmp;
}

bool Util::checkExtension(const string& tmp) {
	for(size_t i = 0, n = tmp.size(); i < n; ++i) {
		if (tmp[i] < 0 || tmp[i] == 32 || tmp[i] == ':') {
			return false;
		}
	}
	if(tmp.find_first_of(badChars, 0) != string::npos) {
		return false;
	}
	return true;
}

string Util::cleanPathChars(const string& str) {
	string ret(str);
	string::size_type i = 0;
	while((i = ret.find_first_of("/.\\", i)) != string::npos) {
		ret[i] = '_';
	}
	return ret;
}

string Util::addBrackets(const string& s) {
	return '<' + s + '>';
}

void Util::sanitizeUrl(string& url) {
	// (isspace() asks the locale, which may take the last byte of a letter such as U+00E0 for a space; the rest is no text any more.)
	static const char around[] = " \t\r\n\f\v<>\"";
	const auto first = url.find_first_not_of(around);
	if(first == string::npos) {
		url.clear();
	} else {
		url = url.substr(first, url.find_last_not_of(around) - first + 1);
	}
}

string Util::hubUrlKey(const string& url) {
	string address = url;
	sanitizeUrl(address);
	string protocol, host, port, path, query, fragment;
	decodeUrl(address, protocol, host, port, path, query, fragment);
	if(host.empty()) {
		return Text::toLower(address);
	}

	protocol = Text::toLower(protocol);
	if(protocol.empty() || protocol == "dchub" || protocol == "nmdc") {
		protocol = "nmdc";
	}
	if(port.empty() && (protocol == "nmdc" || protocol == "nmdcs")) {
		port = "411";
	}
	host = Text::toLower(host);
	if(host.find(':') != string::npos) {
		host = "[" + host + "]";
	}
	return protocol + "://" + host + ":" + port;
}

/**
 * Decodes a URL the best it can...
 * Default ports:
 * http:// -> port 80
 * dchub:// -> port 411
 */
void Util::decodeUrl(const string& url, string& protocol, string& host, string& port, string& path, string& query, string& fragment) {
	auto fragmentEnd = url.size();
	auto fragmentStart = url.rfind('#');

	size_t queryEnd;
	if(fragmentStart == string::npos) {
		queryEnd = fragmentStart = fragmentEnd;
	} else {
		dcdebug("f");
		queryEnd = fragmentStart;
		fragmentStart++;
	}

	auto queryStart = url.rfind('?', queryEnd);
	size_t fileEnd;

	if(queryStart == string::npos) {
		fileEnd = queryStart = queryEnd;
	} else {
		dcdebug("q");
		fileEnd = queryStart;
		queryStart++;
	}

	auto protoStart = 0;
	auto protoEnd = url.find("://", protoStart);

	auto authorityStart = protoEnd == string::npos ? protoStart : protoEnd + 3;
	auto authorityEnd = url.find_first_of("/#?", authorityStart);

	size_t fileStart;
	if(authorityEnd == string::npos) {
		authorityEnd = fileStart = fileEnd;
	} else {
		dcdebug("a");
		fileStart = authorityEnd;
	}

	protocol = (protoEnd == string::npos ? Util::emptyString : url.substr(protoStart, protoEnd - protoStart));

	if(authorityEnd > authorityStart) {
		dcdebug("x");
		size_t portStart = string::npos;
		if(url[authorityStart] == '[') {
			// IPv6?
			auto hostEnd = url.find(']');
			if(hostEnd == string::npos) {
				return;
			}

			host = url.substr(authorityStart + 1, hostEnd - authorityStart - 1);
			if(hostEnd + 1 < url.size() && url[hostEnd + 1] == ':') {
				portStart = hostEnd + 2;
			}
		} else {
			size_t hostEnd;
			portStart = url.find(':', authorityStart);
			if(portStart != string::npos && portStart > authorityEnd) {
				portStart = string::npos;
			}

			if(portStart == string::npos) {
				hostEnd = authorityEnd;
			} else {
				hostEnd = portStart;
				portStart++;
			}

			dcdebug("h");
			host = url.substr(authorityStart, hostEnd - authorityStart);
		}

		if(portStart == string::npos) {
			if(protocol == "http") {
				port = "80";
			} else if(protocol == "https") {
				port = "443";
			} else if(protocol == "dchub"  || protocol == "nmdcs" || protocol.empty()) {
				port = "411";
			}
		} else {
			dcdebug("p");
			port = url.substr(portStart, authorityEnd - portStart);
		}
	}

	dcdebug("\n");
	path = url.substr(fileStart, fileEnd - fileStart);
	query = url.substr(queryStart, queryEnd - queryStart);
	fragment = url.substr(fragmentStart, fragmentEnd - fragmentStart);
}

map<string, string> Util::decodeQuery(const string& query) {
	map<string, string> ret;
	size_t start = 0;
	while(start < query.size()) {
		auto eq = query.find('=', start);
		if(eq == string::npos) {
			break;
		}

		auto param = eq + 1;
		auto end = query.find('&', param);

		if(end == string::npos) {
			end = query.size();
		}

		if(eq > start && end > param) {
			ret[query.substr(start, eq-start)] = query.substr(param, end - param);
		}

		start = end + 1;
	}

	return ret;
}

string Util::getAwayMessage() {
	const auto& msg = awayMsg.empty() ? SETTING(DEFAULT_AWAY_MESSAGE) : awayMsg;
	if (SETTING(AWAY_TIMESTAMP)) {
		return msg.empty() ? msg : formatTime(msg + "[%x %X]", awayTime) + " <" APPNAME " v" + versionString + ">";
	} else {
		return msg.empty() ? msg : formatTime(msg, awayTime) + " <" APPNAME " v" + versionString + ">";
	}
}

string Util::formatBytes(int64_t aBytes) {
	char buf[128] = { 0 };
	if(aBytes < 1024) {
		snprintf(buf, sizeof(buf), _("%d B"), (int)(aBytes&0xffffffff));
	} else if(aBytes < 1024*1024) {
		snprintf(buf, sizeof(buf), _("%.02f KiB"), (double)aBytes/(1024.0));
	} else if(aBytes < 1024*1024*1024) {
		snprintf(buf, sizeof(buf), _("%.02f MiB"), (double)aBytes/(1024.0*1024.0));
	} else if(aBytes < (int64_t)1024*1024*1024*1024) {
		snprintf(buf, sizeof(buf), _("%.02f GiB"), (double)aBytes/(1024.0*1024.0*1024.0));
	} else if(aBytes < (int64_t)1024*1024*1024*1024*1024) {
		snprintf(buf, sizeof(buf), _("%.02f TiB"), (double)aBytes/(1024.0*1024.0*1024.0*1024.0));
	} else {
		snprintf(buf, sizeof(buf), _("%.02f PiB"), (double)aBytes/(1024.0*1024.0*1024.0*1024.0*1024.0));
	}

	return buf;
}

string Util::formatExactSize(int64_t aBytes) {
#ifdef _WIN32
		TCHAR tbuf[128];
		TCHAR number[64];
		NUMBERFMT nf;
		_sntprintf(number, 64, _T("%I64d"), aBytes);
		TCHAR Dummy[16];
		TCHAR sep[2] = _T(",");

		/*No need to read these values from the system because they are not
		used to format the exact size*/
		nf.NumDigits = 0;
		nf.LeadingZero = 0;
		nf.NegativeOrder = 0;
		nf.lpDecimalSep = sep;

		GetLocaleInfo( LOCALE_SYSTEM_DEFAULT, LOCALE_SGROUPING, Dummy, 16 );
		nf.Grouping = Util::toInt(Text::fromT(Dummy));
		GetLocaleInfo( LOCALE_SYSTEM_DEFAULT, LOCALE_STHOUSAND, Dummy, 16 );
		nf.lpThousandSep = Dummy;

		GetNumberFormat(LOCALE_USER_DEFAULT, 0, number, &nf, tbuf, sizeof(tbuf)/sizeof(tbuf[0]));

		char buf[128];
		_snprintf(buf, sizeof(buf), _("%s B"), Text::fromT(tbuf).c_str());
		return buf;
#else
		char buf[128];
		snprintf(buf, sizeof(buf), _("%'lld B"), (long long int)aBytes);
		return string(buf);
#endif
}

string Util::getLocalIp(bool v6) {
	// First off, find out whether a specific IP is defined in settings.
	const auto& bindAddr = v6 ? CONNSETTING(BIND_ADDRESS6) : CONNSETTING(BIND_ADDRESS);
	if(!bindAddr.empty() && bindAddr != SettingsManager::getInstance()->getDefault(v6 ? SettingsManager::BIND_ADDRESS6 : SettingsManager::BIND_ADDRESS)) {
		return bindAddr;
	}

	// No bind address configured; get the adapter list to see what we can find.
	auto adapterDataList = getIpAddresses(v6);
	if(adapterDataList.empty()) {
		return string();
	}

	// Prefer public IP addresses.
	for(const auto& adapterData: adapterDataList)
		if(isPublicIp(adapterData.ip, v6))
			return adapterData.ip;

	// No public IP; prefer private (non-local) ones.
	for(const auto& adapterData: adapterDataList)
		if(isPrivateIp(adapterData.ip, v6) && !isLocalIp(adapterData.ip, v6))
			return adapterData.ip;

	// Dang - Return the first local IP of the list.
	return adapterDataList.front().ip;
}

namespace {
	bool parseIp4(const string& ip, in_addr& address) noexcept {
		return !ip.empty() && ::inet_pton(AF_INET, ip.c_str(), &address) == 1;
	}

	bool parseIp6(const string& ip, in6_addr& address) noexcept {
		if(ip.empty()) {
			return false;
		}

		// getnameinfo includes the zone identifier for scoped link-local addresses.
		const auto zone = ip.find('%');
		const auto addressPart = zone == string::npos ? ip : ip.substr(0, zone);
		return !addressPart.empty() && ::inet_pton(AF_INET6, addressPart.c_str(), &address) == 1;
	}
}

bool Util::isLocalIp(const string& ip, bool v6) noexcept {
	if(v6) {
		in6_addr address = {};
		if(!parseIp6(ip, address)) {
			return false;
		}

		const auto bytes = reinterpret_cast<const uint8_t*>(&address);
		return IN6_IS_ADDR_LOOPBACK(&address) ||
			(bytes[0] == 0xfe && (bytes[1] & 0xc0) == 0x80); // fe80::/10
	}

	in_addr address = {};
	if(!parseIp4(ip, address)) {
		return false;
	}

	const auto hostAddress = ntohl(address.s_addr);
	return (hostAddress & 0xff000000) == 0x7f000000 || // 127.0.0.0/8
		(hostAddress & 0xffff0000) == 0xa9fe0000;        // 169.254.0.0/16
}

bool Util::isPrivateIp(const string& ip, bool v6) noexcept {
	if(v6) {
		in6_addr address = {};
		if(!parseIp6(ip, address)) {
			return false;
		}

		const auto bytes = reinterpret_cast<const uint8_t*>(&address);
		return (bytes[0] & 0xfe) == 0xfc; // fc00::/7
	}

	in_addr address = {};
	if(!parseIp4(ip, address)) {
		return false;
	}

	const auto hostAddress = ntohl(address.s_addr);
	return (hostAddress & 0xff000000) == 0x0a000000 || // 10.0.0.0/8
		(hostAddress & 0xfff00000) == 0xac100000 ||     // 172.16.0.0/12
		(hostAddress & 0xffff0000) == 0xc0a80000;       // 192.168.0.0/16
}

bool Util::isPublicIp(const string& ip, bool v6) noexcept {
	if(v6) {
		in6_addr address = {};
		if(!parseIp6(ip, address) || IN6_IS_ADDR_UNSPECIFIED(&address) ||
			IN6_IS_ADDR_MULTICAST(&address) || IN6_IS_ADDR_V4MAPPED(&address) ||
			IN6_IS_ADDR_V4COMPAT(&address))
		{
			return false;
		}
	} else {
		in_addr address = {};
		if(!parseIp4(ip, address)) {
			return false;
		}

		const auto hostAddress = ntohl(address.s_addr);
		if(hostAddress == INADDR_ANY || hostAddress == INADDR_BROADCAST ||
			IN_MULTICAST(hostAddress) || (hostAddress & 0xf0000000) == 0xf0000000)
		{
			return false;
		}
	}

	return !isLocalIp(ip, v6) && !isPrivateIp(ip, v6);
}

bool Util::isPublicHost(const string& host) noexcept {
	if(host.find(':') != string::npos) {
		// (A zone says which network of this computer is meant.)
		return host.find('%') == string::npos && isPublicIp(host, true);
	}
	if(isPublicIp(host, false)) {
		return true;
	}

	// A name: letters, digits and hyphens (or the letters of an international name), in at least two parts.
	string name = Text::toLower(host);
	if(!name.empty() && name.back() == '.') {
		name.pop_back();
	}
	if(name.empty() || name.size() > 253 || name.front() == '.' || name.back() == '.' || name.find("..") != string::npos ||
		std::any_of(name.begin(), name.end(), [](char c) {
			return !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || (c & 0x80)); }))
	{
		return false;
	}
	const auto dot = name.rfind('.');
	if(dot == string::npos) {
		return false;
	}
	// No top-level domain starts with a digit; a last part that does belongs to an address (inet_aton: decimal, octal, "0x").
	if(name[dot + 1] >= '0' && name[dot + 1] <= '9') {
		return false;
	}
	// The domains that are kept for local use (RFC 6761, 6762, 8375, ICANN's "internal") and those that routers use.
	for(const char* local: { "localhost", "local", "localdomain", "internal", "intranet", "private", "corp", "home", "lan", "arpa" }) {
		if(name.compare(dot + 1, string::npos, local) == 0) {
			return false;
		}
	}
	return true;
}

bool Util::isSafePeerEndpoint(const string& ip, const string& port, const string& hubIp, bool allowPrivatePeers) noexcept {
	if(ip.empty() || port.empty() || port.size() > 5) {
		return false;
	}

	unsigned portValue = 0;
	for(const auto c: port) {
		if(c < '0' || c > '9') {
			return false;
		}
		portValue = portValue * 10 + static_cast<unsigned>(c - '0');
	}
	if(portValue == 0 || portValue > 65535) {
		return false;
	}

	in_addr address4 = {};
	in6_addr address6 = {};
	const bool v6 = ::inet_pton(AF_INET6, ip.c_str(), &address6) == 1;
	if(!v6 && ::inet_pton(AF_INET, ip.c_str(), &address4) != 1) {
		return false;
	}
	if(isPublicIp(ip, v6)) {
		return true;
	}
	const bool peerIsPrivate = isPrivateIp(ip, v6);
	const bool peerIsLocal = isLocalIp(ip, v6);
	if(!peerIsPrivate && !peerIsLocal) {
		return false;
	}
	// A LAN whose hub is reached at a public address (a dynamic DNS name, for example).
	if(peerIsPrivate && allowPrivatePeers) {
		return true;
	}

	in_addr hub4 = {};
	in6_addr hub6 = {};
	const bool hubV6 = ::inet_pton(AF_INET6, hubIp.c_str(), &hub6) == 1;
	if(!hubV6 && ::inet_pton(AF_INET, hubIp.c_str(), &hub4) != 1) {
		return false;
	}
	if(hubV6 != v6) {
		return false;
	}
	return peerIsLocal ? isLocalIp(hubIp, hubV6) : (isPrivateIp(hubIp, hubV6) || isLocalIp(hubIp, hubV6));
}

bool Util::isIpV4(const string& ip) noexcept {
	return inet_addr(ip.c_str()) != INADDR_NONE;
}

#ifndef _WIN32
namespace {

/** The number of leading bits that are set in a network mask. */
uint8_t prefixLength(const sockaddr* mask, bool v6) noexcept {
	if(!mask) {
		return 0;
	}
	const auto bytes = v6 ? reinterpret_cast<const uint8_t*>(&reinterpret_cast<const sockaddr_in6*>(mask)->sin6_addr) :
		reinterpret_cast<const uint8_t*>(&reinterpret_cast<const sockaddr_in*>(mask)->sin_addr);
	uint8_t bits = 0;
	for(size_t i = 0; i < (v6 ? sizeof(in6_addr) : sizeof(in_addr)); ++i) {
		for(auto byte = bytes[i]; byte & 0x80; byte = static_cast<uint8_t>(byte << 1)) {
			++bits;
		}
		if(bytes[i] != 0xff) {
			break;
		}
	}
	return bits;
}

} // namespace
#endif

vector<Util::AddressInfo> Util::getIpAddresses(bool v6) {
	vector<Util::AddressInfo> adapterData;

#ifdef _WIN32
	ULONG len = 15000; // MSDN states the recommended size should be 15 KB to prevent buffer overflows
	// Prepare 3 runs in case that buffer size is not enough.
	for (int i = 0; i < 3; ++i) {
		auto adapterInfo = (PIP_ADAPTER_ADDRESSES) HeapAlloc(GetProcessHeap(), HEAP_GENERATE_EXCEPTIONS | HEAP_ZERO_MEMORY, len);

		ULONG ret = GetAdaptersAddresses(v6 ? AF_INET6 : AF_INET, GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, NULL, adapterInfo, &len);

		if (ret == ERROR_SUCCESS) {
			for (PIP_ADAPTER_ADDRESSES pAdapterInfo = adapterInfo; pAdapterInfo; pAdapterInfo = pAdapterInfo->Next) {
				// we want only enabled Ethernet interfaces
				if (pAdapterInfo->OperStatus == IfOperStatusUp && (pAdapterInfo->IfType == IF_TYPE_ETHERNET_CSMACD || pAdapterInfo->IfType == IF_TYPE_IEEE80211)) {
					PIP_ADAPTER_UNICAST_ADDRESS ua;
					for (ua = pAdapterInfo->FirstUnicastAddress; ua; ua = ua->Next) {
						// get the name of the adapter
						char buf[BUFSIZ] = { 0 };
						getnameinfo(ua->Address.lpSockaddr, ua->Address.iSockaddrLength, buf, sizeof(buf), NULL, 0, NI_NUMERICHOST);
						adapterData.emplace_back(Text::fromT(tstring(pAdapterInfo->FriendlyName)), buf, ua->OnLinkPrefixLength);
					}
				}
			}
		}

		HeapFree(GetProcessHeap(), 0, adapterInfo);

		if (ret != ERROR_BUFFER_OVERFLOW) {
			break;
		}
	}


#else
	struct ifaddrs* interfaces = nullptr;
	if(getifaddrs(&interfaces) == 0) {
		for(auto i = interfaces; i; i = i->ifa_next) {
			// only the interfaces that are up and lead somewhere
			if(!i->ifa_addr || i->ifa_addr->sa_family != (v6 ? AF_INET6 : AF_INET) ||
				!(i->ifa_flags & IFF_UP) || (i->ifa_flags & IFF_LOOPBACK))
			{
				continue;
			}
			// As on Windows, a link-local IPv6 address comes with its interface (fe80::1%eth0): binding to it takes both.
			char buf[NI_MAXHOST] = { 0 };
			if(getnameinfo(i->ifa_addr, v6 ? sizeof(sockaddr_in6) : sizeof(sockaddr_in), buf, sizeof(buf), nullptr, 0, NI_NUMERICHOST) != 0) {
				continue;
			}
			adapterData.emplace_back(i->ifa_name, buf, prefixLength(i->ifa_netmask, v6));
		}
		freeifaddrs(interfaces);
	}
#endif

	return adapterData;
}

namespace {
// Text::toLower maps ASCII as A-Z -> a-z and leaves other ASCII as is, in every locale (CharLowerW
// maps I to i even for Turkish), so ASCII characters - nearly every byte of most names - are
// compared without decoding them and without a CharLowerW call each. Share trees order and look
// up millions of names this way.
inline bool isAscii(char c) {
	return static_cast<unsigned char>(c) < 0x80;
}

inline char32_t asciiLower(char c) {
	return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : static_cast<unsigned char>(c);
}

/** The character at str in lower case; str moves on to the next one, so it must not be at the end of the text yet.
A byte that is no UTF-8 gets a number that no character has: it equals only the same byte. */
inline char32_t nextLower(const char*& str) {
	if(isAscii(*str)) {
		return asciiLower(*str++);
	}
	char32_t c;
	const int bytes = Text::utf8ToCodePoint(str, c);
	if(bytes < 0) {
		return 0x110000 + static_cast<unsigned char>(*str++);
	}
	str += bytes;
	// CharLowerW knows characters of one UTF-16 unit; the ones beyond have hardly any case.
	return sizeof(wchar_t) == 2 && c > 0xffff ? c : static_cast<char32_t>(Text::toLower(static_cast<wchar_t>(c)));
}
}

string Util::toString(const StringList& lst) {
	if(lst.empty())
		return emptyString;
	if(lst.size() == 1)
		return lst[0];
	return '[' + toString(",", lst) + ']';
}

string::size_type Util::findSubString(const string& aString, const string& aSubString, string::size_type start) noexcept {
	if(aString.length() < start)
		return (string::size_type)string::npos;

	if(aString.length() - start < aSubString.length())
		return (string::size_type)string::npos;

	if(aSubString.empty())
		return 0;

	// Hm, should start measure in characters or in bytes? bytes for now...
	const char* text = aString.c_str() + start;
	const char* const textEnd = aString.c_str() + aString.length();
	const char* const end = textEnd - aSubString.length() + 1;

	const char* pattern = aSubString.c_str();
	const char* const patternEnd = pattern + aSubString.length();
	const auto first = nextLower(pattern);

	while(text < end) {
		const char* const found = text;
		if(nextLower(text) == first) {
			// The same characters can have more bytes in the text than in the pattern: either may end first.
			const char* t = text;
			const char* p = pattern;
			for(;;) {
				if(p == patternEnd)
					return found - aString.c_str();

				if(t == textEnd || nextLower(t) != nextLower(p))
					break;
			}
		}
	}
	return (string::size_type)string::npos;
}

wstring::size_type Util::findSubString(const wstring& aString, const wstring& aSubString, wstring::size_type pos) noexcept {
	if(aString.length() < pos)
		return static_cast<wstring::size_type>(wstring::npos);

	if(aString.length() - pos < aSubString.length())
		return static_cast<wstring::size_type>(wstring::npos);

	if(aSubString.empty())
		return 0;

	wstring::size_type j = 0;
	wstring::size_type end = aString.length() - aSubString.length() + 1;

	for(; pos < end; ++pos) {
		if(Text::toLower(aString[pos]) == Text::toLower(aSubString[j])) {
			wstring::size_type tmp = pos+1;
			bool found = true;
			for(++j; j < aSubString.length(); ++j, ++tmp) {
				if(Text::toLower(aString[tmp]) != Text::toLower(aSubString[j])) {
					j = 0;
					found = false;
					break;
				}
			}

			if(found)
				return pos;
		}
	}
	return static_cast<wstring::size_type>(wstring::npos);
}

// These go on only while both texts do, and the shorter one comes first. A comparison of the characters alone
// cannot tell that a text has ended: one that is broken, or that weighs nothing, can equal the null there.

int Util::stricmp(const char* a, const char* b) {
	while(*a && *b) {
		const auto ca = nextLower(a), cb = nextLower(b);
		if(ca != cb) {
			return ca < cb ? -1 : 1;
		}
	}
	return *a ? 1 : *b ? -1 : 0;
}

int Util::strnicmp(const char* a, const char* b, size_t n) {
	const char* const end = a + n;
	while(a < end && *a && *b) {
		const auto ca = nextLower(a), cb = nextLower(b);
		if(ca != cb) {
			return ca < cb ? -1 : 1;
		}
	}
	return a >= end ? 0 : *a ? 1 : *b ? -1 : 0;
}

int compare(const std::string& a, const std::string& b) {
	return compare(a.c_str(), b.c_str());
}
int compare(const std::wstring& a, const std::wstring& b) {
	return compare(a.c_str(), b.c_str());
}
int compare(const char* a, const char* b) {
	// compare wide chars because the locale is usually not *.utf8 (never on Win)
	const auto next = [](const char*& str, wchar_t* wide) {
		char32_t c;
		str += abs(Text::utf8ToCodePoint(str, c));
		if(sizeof(wchar_t) == 2 && c > 0xffff) {
			*wide++ = static_cast<wchar_t>(0xd800 + ((c - 0x10000) >> 10));
			c = 0xdc00 + ((c - 0x10000) & 0x3ff);
		}
		*wide++ = static_cast<wchar_t>(c);
		*wide = 0;
	};

	wchar_t ca[3], cb[3];
	while(*a && *b) {
		if(*a == *b && isAscii(*a)) {
			++a;
			++b;
			continue;
		}
		next(a, ca);
		next(b, cb);
		auto comp = compare(const_cast<const wchar_t*>(ca), const_cast<const wchar_t*>(cb));
		if(comp) {
			return comp;
		}
	}
	return *a ? 1 : *b ? -1 : 0;
}
int compare(const wchar_t* a, const wchar_t* b) {
	return wcscoll(a, b);
}

string Util::cssColor(int color) {
	// assume it's a COLORREF (0x00BBGGRR, on Windows and as the Linux interface keeps its colors).
	char buf[8];
	snprintf(buf, sizeof(buf), "%.2X%.2X%.2X", color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF);
	return buf;
}

string Util::cssFont(const string& font) {
	StringTokenizer<string> st(font, ',');
	auto& l = st.getTokens();
	if(l.size() >= 4) {
		string ret = Util::toInt(l[3]) ? "italic" : "normal";
		ret += ' ';
		ret += l[2];
		ret += ' ';
		ret += Util::toString(abs(Util::toFloat(l[1])));
		ret += "px '";
		ret += l[0];
		ret += "'";
		return ret;
	}
	return string();
}

string Util::encodeURI(const string& aString, bool reverse) {
	// reference: rfc2396
	string ret;
	ret.reserve(aString.size());
	if(reverse) {
		for(string::size_type idx = 0; idx < aString.length(); ++idx) {
			if(aString.length() > idx + 2 && aString[idx] == '%' && isxdigit(static_cast<unsigned char>(aString[idx+1])) &&
				isxdigit(static_cast<unsigned char>(aString[idx+2])))
			{
				ret += fromHexEscape(aString.substr(idx+1,2));
				idx += 2;
			} else { // reference: rfc1630, magnet-uri draft
				ret += aString[idx] == '+' ? ' ' : aString[idx];
			}
		}
	} else {
		const string disallowed = ";/?:@&=+$," // reserved
								  "<>#%\" "    // delimiters
								  "{}|\\^[]`"; // unwise
		for(const auto c: aString) {
			if(c == ' ') {
				ret += '+';
			} else if(c <= 0x1F || c >= 0x7f || disallowed.find(c) != string::npos) {
				ret += toHexEscape(c);
			} else {
				ret += c;
			}
		}
	}
	return ret;
}

/**
 * This function takes a string and a set of parameters and transforms them according to
 * a simple formatting rule, similar to strftime. In the message, every parameter should be
 * represented by %[name]. It will then be replaced by the corresponding item in
 * the params stringmap. After that, the string is passed through strftime with the current
 * date/time and then finally written to the log file. If the parameter is not present at all,
 * it is removed from the string completely...
 */
string Util::formatParams(const string& msg, const ParamMap& params, FilterF filter) {
	string result;

	string::size_type i, j, k;
	i = 0;
	while (( j = msg.find("%[", i)) != string::npos) {
		if( (msg.size() < j + 2) || ((k = msg.find(']', j + 2)) == string::npos) ) {
			break;
		}

		result.append(msg, i, j - i);
		i = k + 1;

		auto param = params.find(msg.substr(j + 2, k - j - 2));

		if(param != params.end()) {
			auto replacementIt = std::get_if<string>(&param->second);
			auto replacement = replacementIt ? *replacementIt : std::get<std::function<string ()>>(param->second)();

			// replace all % in params with %% for strftime
			replace("%", "%%", replacement);

			if(filter) {
				replacement = filter(replacement);
			}

			result += replacement;
		}
	}
	result.append(msg, i);

	std::replace(result.begin(), result.end(), '\0', '_');
	result = formatTime(result, time(NULL));

	return result;
}

string Util::formatTime(const string &msg, const time_t t) {
	if(!msg.empty()) {
		tm loc {};
		if(!localTime(t, loc)) {
			return Util::emptyString;
		}

		size_t bufsize = msg.size() + 256;
		const size_t maxBufsize = bufsize + 1000 * 64;
		string buf(bufsize, 0);

		errno = 0;

		buf.resize(strftime(&buf[0], bufsize-1, msg.c_str(), &loc));

		while(buf.empty()) {
			if(errno == EINVAL || bufsize >= maxBufsize)
				return Util::emptyString;

			bufsize+=64;
			buf.resize(bufsize);
			buf.resize(strftime(&buf[0], bufsize-1, msg.c_str(), &loc));
		}

#ifdef _WIN32
		if(!Text::validateUtf8(buf))
#endif
		{
			buf = Text::toUtf8(buf);
		}
		return buf;
	}
	return Util::emptyString;
}

uint32_t Util::rand(uint32_t low, uint32_t high) {
	std::uniform_int_distribution<uint32_t> dist(low, high);
	return dist(mt);
}

bool Util::localTime(time_t t, tm& result) noexcept {
#ifdef _WIN32
	// The C library of Windows knows the years 1970 to 3000, and one of its versions ends the program when asked for others.
	return t >= 0 && t <= 32535215999LL && localtime_s(&result, &t) == 0;
#else
	return localtime_r(&t, &result) != nullptr;
#endif
}

string Util::getShortTimeString(time_t t) {
	tm local {};
	if(!localTime(t, local)) {
		return "xx:xx";
	}
	// When the text does not fit, strftime returns 0, and what it has left in the buffer has no end.
	char buf[255];
	const string text(buf, strftime(buf, sizeof(buf), SETTING(TIME_STAMPS_FORMAT).c_str(), &local));
#ifdef _WIN32
	if(Text::validateUtf8(text)) {
		return text;
	}
#endif
	return Text::toUtf8(text);
}

string Util::getTimeString() {
	time_t _tt;
	time(&_tt);

	return getTimeString(_tt);
}

string Util::getTimeString(time_t _tt) {
	return getTimeString(_tt, "%X");
}

string Util::getTimeString(time_t _tt, const string& formatting) {
	tm local {};
	if(!localTime(_tt, local)) {
		return "xx:xx:xx";
	}
	char buf[254];
	return string(buf, strftime(buf, sizeof(buf), formatting.c_str(), &local));
}

string Util::toAdcFile(const string& file) {
	if(file == "files.xml.bz2" || file == "files.xml")
		return file;

	string ret;
	ret.reserve(file.length() + 1);
	ret += '/';
	ret += file;
	for(string::size_type i = 0; i < ret.length(); ++i) {
		if(ret[i] == '\\') {
			ret[i] = '/';
		}
	}
	return ret;
}
string Util::toNmdcFile(const string& file) {
	if(file.empty())
		return Util::emptyString;

	string ret(file.substr(1));
	for(string::size_type i = 0; i < ret.length(); ++i) {
		if(ret[i] == '/') {
			ret[i] = '\\';
		}
	}
	return ret;
}

string Util::translateError(int aError) {
#ifdef _WIN32
	LPTSTR lpMsgBuf;
	DWORD chars = FormatMessage(
		FORMAT_MESSAGE_ALLOCATE_BUFFER |
		FORMAT_MESSAGE_FROM_SYSTEM |
		FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL,
		aError,
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), // Default language
		(LPTSTR) &lpMsgBuf,
		0,
		NULL
		);
	if(chars == 0) {
		return string();
	}
	string tmp = Text::fromT(lpMsgBuf);
	// Free the buffer.
	LocalFree( lpMsgBuf );
	string::size_type i = 0;

	while( (i = tmp.find_first_of("\r\n", i)) != string::npos) {
		tmp.erase(i, 1);
	}
	return tmp;
#else // _WIN32
	return Text::toUtf8(strerror(aError));
#endif // _WIN32
}

bool Util::getAway() {
	return away != 0;
}

void Util::incAway() {
	setAwayCounter(away + 1);
}

void Util::decAway() {
	setAwayCounter((away > 0) ? away - 1 : 0);
}

void Util::setAway(bool b) {
	// A choice replaces the automatic state: coming back to the computer doesn't undo it.
	idleAway = false;
	setAwayCounter(b ? (away + 1) : 0);
}

void Util::switchAway() {
	setAway(!getAway());
}

void Util::setIdleAway(bool idle) {
	if(idle == idleAway) {
		return;
	}
	idleAway = idle;
	idle ? incAway() : decAway();
}

void Util::setAwayCounter(uint8_t i) {
	auto prev = getAway();

	away = i;

	if(getAway() != prev) {
		if(getAway()) {
			awayTime = time(0);
		}
		ClientManager::getInstance()->infoUpdated();
	}
}

string Util::getTempPath() {
#ifdef _WIN32
	tstring path(MAX_PATH, _T('\0'));
	while(path.size() < 32768) {
		const auto length = ::GetTempPath(static_cast<DWORD>(path.size()), &path[0]);
		if(!length) {
			return emptyString;
		}
		if(length < path.size()) {
			path.resize(length);
			return Text::fromT(path);
		}
		path.resize(static_cast<size_t>(length) + 1, _T('\0'));
	}
	return emptyString;
#else
	// TMPDIR names the folder when it is not the usual one.
	const auto folder = ::getenv("TMPDIR");
	if(!folder || *folder != '/') {
		return "/tmp/";
	}
	string path(folder);
	if(path.back() != '/') {
		path += '/';
	}
	return path;
#endif
}

bool Util::isAdcUrl(const string& aHubURL) { 
	return Util::strnicmp("adc://", aHubURL.c_str(), 6) == 0; 
}
bool Util::isAdcsUrl(const string& aHubURL) { 
	return Util::strnicmp("adcs://", aHubURL.c_str(), 7) == 0; 
}
bool Util::isNmdcUrl(const string& aHubURL) { 
	return Util::strnicmp("dchub://", aHubURL.c_str(), 8) == 0; 
}

size_t noCaseStringHash::operator()(const string& s) const {
	size_t x = 0;
	auto end = s.data() + s.size();
	for(auto str = s.data(); str < end; ) {
		x = x * 32 - x + nextLower(str);
	}
	return x;
}

size_t noCaseStringHash::operator()(const wstring& s) const {
	size_t x = 0;
	auto y = s.data();
	for(decltype(s.size()) i = 0, j = s.size(); i < j; ++i) {
		x = x * 31 + static_cast<size_t>(Text::toLower(y[i]));
	}
	return x;
}

} // namespace dcpp
