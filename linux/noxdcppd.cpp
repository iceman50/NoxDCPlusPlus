/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// noxdcppd: the NoxDC++ core without windows. It does what the main window does around the core (timers,
// the listening ports, the hubs of last time, the web API's settings and shutdown calls) and runs until it is
// told to stop. The web server is its user interface: the API and the browser UI in web-resources/.

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include <atomic>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <fcntl.h>
#include <pthread.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

#include <openssl/crypto.h>

#include <libintl.h>

// Some core headers use _() and leave its meaning to the program. This one has no texts of its own, so the
// core's translations (domain libdcpp) are what it shows.
#define _(String) dgettext("libdcpp", String)

#include <dcpp/core/header/compiler.h>
#include <dcpp/core/header/format.h>
#include <dcpp/DCPlusPlus.h>
#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/version.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/recents/WindowManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/web/WebServerManager.h>
#include <dcpp/web/api/WebUser.h>
#include <dcpp/web/api/WebUserManager.h>
#include <dcpp/web/modules/CoreSettings.h>
#include <dcpp/web/modules/SettingApi.h>

#include "common/HostUtil.h"
#include "common/ProfileLanguage.h"

using namespace dcpp;
using std::string;
using nox::ProfileLock;
using nox::isFolder;
using nox::programFolder;
using nox::withSlash;

namespace {

constexpr size_t minPasswordLength = 8;

struct Options {
	string config, resources, downloads;
	string tlsBind, plainBind;
	/** -1 leaves the port as it is configured. */
	int tlsPort = -1, plainPort = -1;
	std::vector<string> connect;
	string addAdmin, setPassword;
	bool verbose = false, help = false, version = false;
};

void usage(FILE* out) {
	std::fprintf(out,
		"Usage: noxdcppd [options]\n"
		"\n"
		"Runs NoxDC++ without windows. Its user interface is the web server (https://localhost:5601/ by default).\n"
		"\n"
		"  --config DIR          the profile folder (default: ~/.noxdc++/)\n"
		"  --resources DIR       the folder with web-resources/ (default: ../share/noxdcpp next to the program)\n"
		"  --downloads DIR       where downloads go (default: ~/Downloads/)\n"
		"  --web-bind ADDRESS    the address the HTTPS port listens on (default: localhost; 0.0.0.0 for every one)\n"
		"  --web-tls-port N      the HTTPS port (default: 5601; 0 turns it off)\n"
		"  --web-plain-bind ADR  the address the plain HTTP port listens on (default: localhost)\n"
		"  --web-plain-port N    the plain HTTP port (default: 5600; 0 turns it off)\n"
		"  --connect URL         connect to this hub as well as the ones from last time (repeatable)\n"
		"  --verbose             also show the messages that are only for tracing\n"
		"\n"
		"  --add-admin NAME      create an administrator account for the web server and exit\n"
		"  --set-password NAME   change the password of an account and exit\n"
		"                        (the password is asked for, or read from the first line of standard input)\n"
		"\n"
		"  --version, --help\n"
		"\n"
		"The ports and addresses given here are for this run only; a service needs them in its command.\n"
		"SIGTERM, SIGINT or SIGHUP stops the program cleanly; a second SIGINT ends it at once.\n");
}

bool parseNumber(const string& text, int& value) {
	char* end = nullptr;
	errno = 0;
	const auto parsed = std::strtol(text.c_str(), &end, 10);
	if(text.empty() || *end != '\0' || errno || parsed < 0 || parsed > 65535) {
		return false;
	}
	value = static_cast<int>(parsed);
	return true;
}

/** Reads the options; false (after saying why) when they are no good. */
bool parseOptions(int argc, char** argv, Options& o) {
	for(int i = 1; i < argc; ++i) {
		string arg = argv[i], value;
		bool hasValue = false;
		const auto equals = arg.find('=');
		if(arg.compare(0, 2, "--") == 0 && equals != string::npos) {
			value = arg.substr(equals + 1);
			arg.resize(equals);
			hasValue = true;
		}
		const auto take = [&](string& into) {
			if(!hasValue) {
				if(i + 1 >= argc) {
					std::fprintf(stderr, "noxdcppd: %s needs a value\n", arg.c_str());
					return false;
				}
				value = argv[++i];
			}
			into = value;
			return true;
		};
		const auto takePort = [&](int& into) {
			string text;
			if(!take(text)) {
				return false;
			}
			if(!parseNumber(text, into)) {
				std::fprintf(stderr, "noxdcppd: %s must be a port number from 0 to 65535\n", arg.c_str());
				return false;
			}
			return true;
		};

		if(arg == "--help" || arg == "-h") o.help = true;
		else if(arg == "--version") o.version = true;
		else if(arg == "--verbose") o.verbose = true;
		else if(arg == "--config") { if(!take(o.config)) return false; }
		else if(arg == "--resources") { if(!take(o.resources)) return false; }
		else if(arg == "--downloads") { if(!take(o.downloads)) return false; }
		else if(arg == "--web-bind") { if(!take(o.tlsBind)) return false; }
		else if(arg == "--web-plain-bind") { if(!take(o.plainBind)) return false; }
		else if(arg == "--web-tls-port") { if(!takePort(o.tlsPort)) return false; }
		else if(arg == "--web-plain-port") { if(!takePort(o.plainPort)) return false; }
		else if(arg == "--connect") { string url; if(!take(url)) return false; o.connect.push_back(url); }
		else if(arg == "--add-admin") { if(!take(o.addAdmin)) return false; }
		else if(arg == "--set-password") { if(!take(o.setPassword)) return false; }
		else {
			std::fprintf(stderr, "noxdcppd: unknown option %s (see --help)\n", arg.c_str());
			return false;
		}
	}
	return true;
}

/** The folder with web-resources/: as asked, else where an installation (../share/noxdcpp) or the build tree has it. */
string findResources(const string& asked) {
	if(!asked.empty()) {
		return withSlash(asked);
	}
	const auto here = programFolder();
	for(const auto& candidate: { here + "../share/noxdcpp/", string("/usr/local/share/noxdcpp/"), string("/usr/share/noxdcpp/") }) {
		if(isFolder(candidate + "web-resources")) {
			return candidate;
		}
	}
	return string();
}

// ---- Output ------------------------------------------------------------------------------------------

/** Prints what the core logs. Under systemd the severity goes in as the priority prefix, and the time is left to the journal. */
class ConsoleLog : public LogManagerListener {
public:
	explicit ConsoleLog(bool verbose) : verbose(verbose), journal(std::getenv("JOURNAL_STREAM") != nullptr) { }

	void print(LogMessage::Severity severity, const string& area, const string& text) const {
		if(severity == LogMessage::SEV_VERBOSE && !verbose) {
			return;
		}
		static const char* const priorities[] = { "<7>", "<6>", "<4>", "<3>" };
		static const char* const names[] = { "verbose", "info", "warning", "error" };
		const auto level = static_cast<size_t>(severity) < 4 ? static_cast<size_t>(severity) : 1;
		if(journal) {
			std::fprintf(stderr, "%s[%s] %s\n", priorities[level], area.c_str(), text.c_str());
		} else {
			char stamp[32];
			const auto now = std::time(nullptr);
			std::tm local;
			::localtime_r(&now, &local);
			std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &local);
			std::fprintf(stderr, "%s %-7s [%s] %s\n", stamp, names[level], area.c_str(), text.c_str());
		}
		std::fflush(stderr);
	}

private:
	void on(Message, const LogMessagePtr& message) noexcept override {
		print(message->getSeverity(), message->getArea(), message->getText());
	}

	const bool verbose, journal;
};

// ---- Accounts ----------------------------------------------------------------------------------------

string askPassword(const char* prompt) {
	string password;
	if(::isatty(STDIN_FILENO)) {
		termios previous;
		if(::tcgetattr(STDIN_FILENO, &previous) == 0) {
			termios silent = previous;
			silent.c_lflag &= ~static_cast<tcflag_t>(ECHO);
			::tcsetattr(STDIN_FILENO, TCSAFLUSH, &silent);
			std::fputs(prompt, stderr);
			std::getline(std::cin, password);
			::tcsetattr(STDIN_FILENO, TCSAFLUSH, &previous);
			std::fputc('\n', stderr);
			return password;
		}
	}
	std::getline(std::cin, password);
	return password;
}

void wipe(string& secret) {
	if(!secret.empty()) {
		OPENSSL_cleanse(&secret[0], secret.size());
	}
}

/** The accounts as the profile has them. False (with the reason said) when the file can't be read: it is never written then. */
bool loadAccounts(web::WebUserManager& users, const string& configDir) {
	string problem;
	users.setLogF([&problem](const string& message) { problem += message + "\n"; });
	users.setConfigPath(configDir + "web-users.json");
	users.load();
	if(!problem.empty()) {
		std::fprintf(stderr, "noxdcppd: %sweb-users.json was left as it is.\n", problem.c_str());
		return false;
	}
	return true;
}

bool hasAdmin(const web::WebUserManager& users) {
	for(const auto& user: users.getUsers()) {
		if(user->isAdmin()) {
			return true;
		}
	}
	return false;
}

/** --add-admin and --set-password. Works on the file alone: the core is not started, so nothing else in the profile is touched. */
int manageAccount(const string& configDir, const string& name, bool create) {
	if(!web::WebUser::validateUsername(name)) {
		std::fprintf(stderr, "noxdcppd: the user name may only have letters, digits and underscores, up to %zu of them\n",
			web::WebUser::maxNameLength);
		return 1;
	}
	web::WebUserManager users(nullptr);
	if(!loadAccounts(users, configDir)) {
		return 1;
	}
	auto user = users.getUser(name);
	if(create && user) {
		std::fprintf(stderr, "noxdcppd: an account named %s exists already (--set-password changes its password)\n", name.c_str());
		return 1;
	}
	if(!create && !user) {
		std::fprintf(stderr, "noxdcppd: there is no account named %s\n", name.c_str());
		return 1;
	}

	auto password = askPassword("Password: ");
	if(::isatty(STDIN_FILENO)) {
		auto again = askPassword("Type the password again: ");
		const bool same = password == again;
		wipe(again);
		if(!same) {
			wipe(password);
			std::fprintf(stderr, "noxdcppd: the two passwords don't match\n");
			return 1;
		}
	}
	if(password.size() < minPasswordLength) {
		wipe(password);
		std::fprintf(stderr, "noxdcppd: the password must have at least %zu characters\n", minPasswordLength);
		return 1;
	}

	try {
		if(create) {
			user = std::make_shared<web::WebUser>(name, true);
			user->setPassword(password);
			users.addUser(user);
		} else {
			user->setPassword(password);
			// Whoever is logged in with the old password has to log in again.
			users.updateUser(user, true);
		}
	} catch(const std::exception& e) {
		wipe(password);
		std::fprintf(stderr, "noxdcppd: %s\n", e.what());
		return 1;
	}
	wipe(password);

	users.save();
	const auto path = configDir + "web-users.json";
	if(File::getSize(path) <= 0) {
		std::fprintf(stderr, "noxdcppd: %s could not be written\n", path.c_str());
		return 1;
	}
	std::fprintf(stderr, "%s %s in %s\n", create ? "Created the administrator" : "Changed the password of", name.c_str(), path.c_str());
	return 0;
}

// ---- Running -----------------------------------------------------------------------------------------

/** The hubs of last time come back, the way the hub windows of the Windows client do (the same saved list). */
void reconnectHubs(const std::vector<string>& extra) {
	auto& hubs = web::WebServerManager::getInstance()->getHubService();
	std::vector<string> urls;
	for(const auto& window: WindowManager::getInstance()->getList()) {
		if(window.getId() != WindowManager::hub()) {
			continue;
		}
		const auto address = window.getParams().find("Address");
		if(address != window.getParams().end() && !address->second.empty()) {
			urls.push_back(address->second.content);
		}
	}
	urls.insert(urls.end(), extra.begin(), extra.end());

	for(const auto& url: urls) {
		try {
			if(!hubs.findByUrl(url)) {
				hubs.connect(url);
			}
		} catch(const std::exception& e) {
			LogManager::getInstance()->message("Could not connect to " + url + ": " + e.what(), LogMessage::SEV_ERROR, "noxdcppd");
		}
	}
}

/** Remember the open hubs for the next start. */
void rememberHubs() {
	auto* windows = WindowManager::getInstance();
	windows->clear();
	for(const auto& hub: web::WebServerManager::getInstance()->getHubService().getHubs()) {
		WindowParams params;
		params["Address"] = WindowParam(hub->getUrl(), WindowParam::FLAG_IDENTIFIES);
		windows->add(WindowManager::hub(), params);
	}
}

void applyWebOptions(web::WebServerSettings& settings, const Options& o) {
	using web::WebServerSettings;
	if(!o.tlsBind.empty()) settings.get(WebServerSettings::TLS_BIND).setValue(o.tlsBind);
	if(!o.plainBind.empty()) settings.get(WebServerSettings::PLAIN_BIND).setValue(o.plainBind);
	if(o.tlsPort >= 0) settings.get(WebServerSettings::TLS_PORT).setValue(o.tlsPort);
	if(o.plainPort >= 0) settings.get(WebServerSettings::PLAIN_PORT).setValue(o.plainPort);
}

bool hasWebOptions(const Options& o) {
	return !o.tlsBind.empty() || !o.plainBind.empty() || o.tlsPort >= 0 || o.plainPort >= 0;
}

/** `console` is listening to the core's log, so it has to outlive the core: it belongs to the caller. */
int run(const Options& o, const string& configDir, ConsoleLog& console) {
	nox::setMessageLanguage(nox::languageOfProfile(configDir));
	startup();
	LogManager::getInstance()->addListener(&console);
	load([&console](const string& step) { console.print(LogMessage::SEV_INFO, "load", step); }, nullptr);

	auto* web = web::WebServerManager::getInstance();
	// The settings the web API changes are applied here, as the settings window applies them.
	web::SettingApi::setCoreSettingsChanged([](unsigned effects) {
		if(effects & web::CoreSettings::EFFECT_CONNECTIVITY) {
			try {
				ConnectivityManager::getInstance()->setup(true, true);
			} catch(const Exception& e) {
				LogManager::getInstance()->message(e.getError(), LogMessage::SEV_ERROR, "noxdcppd");
			}
		}
		if(effects & web::CoreSettings::EFFECT_PROXY) {
			Socket::socksUpdated();
		}
		if(effects & web::CoreSettings::EFFECT_SHARE) {
			ShareManager::getInstance()->setDirty();
			ShareManager::getInstance()->refresh(true);
		}
		ClientManager::getInstance()->infoUpdated();
	});
	// "Shut down" from the web API ends the program as a signal does.
	web->setShutdownF([] { ::kill(::getpid(), SIGTERM); });

	File::ensureDirectory(SETTING(LOG_DIRECTORY));
	TimerManager::getInstance()->start();
	try {
		ConnectivityManager::getInstance()->setup(true, true);
	} catch(const Exception& e) {
		LogManager::getInstance()->message(e.getError(), LogMessage::SEV_ERROR, "noxdcppd");
	}

	// The web server is how this program is used, so it runs whatever the profile says about it.
	SettingsManager::getInstance()->set(SettingsManager::WEB_SERVER_ENABLED, true);
	if(hasWebOptions(o)) {
		web->stop();
		applyWebOptions(web->getSettings(), o);
	}
	if(!web->isRunning() && !web->start()) {
		std::fprintf(stderr, "noxdcppd: the web server could not be started (see above); there is no way to use the program without it\n");
		web::SettingApi::setCoreSettingsChanged(nullptr);
		web->setShutdownF(nullptr);
		shutdown();
		return 1;
	}

	reconnectHubs(o.connect);

	std::fprintf(stderr, "%s is up. Profile: %s\n", appTitle.c_str(), configDir.c_str());
	if(!web->getTlsPort().empty()) {
		std::fprintf(stderr, "Web UI: https://localhost:%s/  (certificate SHA-256 %s)\n", web->getTlsPort().c_str(),
			web->getTlsFingerprint().c_str());
	}
	if(!web->getPlainPort().empty()) {
		std::fprintf(stderr, "Web UI: http://localhost:%s/\n", web->getPlainPort().c_str());
	}
	std::fflush(stderr);
	return 0;
}

void stopCore() {
	web::SettingApi::setCoreSettingsChanged(nullptr);
	web::WebServerManager::getInstance()->setShutdownF(nullptr);
	rememberHubs();
	// As the main window does before it lets the core go: no new connections come in or out.
	SearchManager::getInstance()->disconnect();
	ConnectionManager::getInstance()->disconnect();
	shutdown();
}

} // namespace

int main(int argc, char** argv) {
	Options options;
	if(!parseOptions(argc, argv, options)) {
		return 1;
	}
	if(options.help) {
		usage(stdout);
		return 0;
	}
	if(options.version) {
		// Needs no core: the version is a constant of the program.
		std::printf("noxdcppd %s\n", fullVersionString.c_str());
		return 0;
	}
	if(!options.addAdmin.empty() && !options.setPassword.empty()) {
		std::fprintf(stderr, "noxdcppd: use --add-admin or --set-password, not both\n");
		return 1;
	}

	// Every thread the core starts inherits this, so the signals come to the one that waits for them below.
	sigset_t stopSignals;
	sigemptyset(&stopSignals);
	sigaddset(&stopSignals, SIGINT);
	sigaddset(&stopSignals, SIGTERM);
	sigaddset(&stopSignals, SIGHUP);
	pthread_sigmask(SIG_BLOCK, &stopSignals, nullptr);

	if(::geteuid() == 0) {
		std::fprintf(stderr, "noxdcppd: warning: running as root; a user of its own is safer\n");
	}

	Util::PathsMap paths;
	string configDir;
	bool newProfile = false;
	if(!options.config.empty()) {
		configDir = withSlash(options.config);
		newProfile = !isFolder(configDir);
		paths[Util::PATH_USER_CONFIG] = configDir;
		paths[Util::PATH_USER_LOCAL] = configDir;
		paths[Util::PATH_FILE_LISTS] = configDir + "FileLists/";
		paths[Util::PATH_HUB_LISTS] = configDir + "HubLists/";
		paths[Util::PATH_NOTEPAD] = configDir + "Notepad.txt";
	}
	const auto resources = findResources(options.resources);
	if(!resources.empty()) {
		paths[Util::PATH_RESOURCES] = resources;
		paths[Util::PATH_LOCALE] = resources + "locale/";
	}
	if(!options.downloads.empty()) {
		paths[Util::PATH_DOWNLOADS] = withSlash(options.downloads);
	}
	if(options.config.empty()) {
		const char* home = std::getenv("HOME");
		newProfile = !isFolder(string(home ? home : "/tmp") + "/.noxdc++");
	}
	Util::initialize(paths);
	configDir = Util::getPath(Util::PATH_USER_CONFIG);

	// What is in the profile (keys, accounts) is nobody else's business. A folder that already existed is left as its owner made it.
	struct stat info;
	if(::stat(configDir.c_str(), &info) == 0 && (info.st_mode & 077)) {
		if(newProfile) {
			::chmod(configDir.c_str(), 0700);
		} else {
			std::fprintf(stderr, "noxdcppd: warning: %s can be read by other users (it holds the web accounts and the keys)\n",
				configDir.c_str());
		}
	}

	ProfileLock lock;
	if(!lock.take(configDir + "noxdcppd.lock", "noxdcppd")) {
		if(!lock.couldNotOpen()) {
			std::fprintf(stderr, "noxdcppd: another copy is using %s\n", configDir.c_str());
		}
		return 2;
	}

	if(!options.addAdmin.empty()) {
		return manageAccount(configDir, options.addAdmin, true);
	}
	if(!options.setPassword.empty()) {
		return manageAccount(configDir, options.setPassword, false);
	}

	{
		web::WebUserManager users(nullptr);
		if(!loadAccounts(users, configDir)) {
			return 1;
		}
		if(!hasAdmin(users)) {
			std::fprintf(stderr, "noxdcppd: the web server has no administrator account, and it is the only way to use the program.\n"
				"Create one with: noxdcppd%s%s --add-admin NAME\n", options.config.empty() ? "" : " --config ",
				options.config.c_str());
			return 1;
		}
	}
	if(resources.empty()) {
		std::fprintf(stderr, "noxdcppd: warning: web-resources/ was not found (see --resources); the API works, the browser UI does not\n");
	}

	string reason;
	if(const auto file = findUnreadable(reason); !file.empty()) {
		std::fprintf(stderr, "noxdcppd: %s cannot be opened: %s\n", file.c_str(), reason.c_str());
		return 2;
	}

	ConsoleLog console(options.verbose);
	const int started = run(options, configDir, console);
	if(started != 0) {
		return started;
	}

	int signal = 0;
	sigwait(&stopSignals, &signal);
	std::fprintf(stderr, "Stopping (%s)...\n", signal == SIGINT ? "SIGINT" : signal == SIGHUP ? "SIGHUP" : "SIGTERM");
	// A second Ctrl-C ends it at once, should stopping hang.
	std::signal(SIGINT, SIG_DFL);
	sigset_t interrupt;
	sigemptyset(&interrupt);
	sigaddset(&interrupt, SIGINT);
	pthread_sigmask(SIG_UNBLOCK, &interrupt, nullptr);

	stopCore();
	std::fprintf(stderr, "Stopped.\n");
	return 0;
}
