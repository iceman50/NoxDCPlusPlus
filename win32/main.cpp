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

#include "stdafx.h"
#include <dcpp/util/Util.h>
#include <win32/util/UiServices.h>

#include <exception>

#include <win32/CrashLogger.h>
#include <win32/dwtTexts.h>
#include <win32/MainWindow.h>
#include <win32/plugins/PluginUiWin.h>
#include <win32/SingleInstance.h>
#include <win32/SplashWindow.h>

#include <dcpp/DCPlusPlus.h>
#include <dcpp/hash/value/MerkleTree.h>
#include <dcpp/core/io/File.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/core/thread/Thread.h>
#include <dcpp/connectivity/MappingManager.h>
#include <dcpp/connectivity/WindowsFirewall.h>
#include <dcpp/core/localization/ResourceManager.h>
#include <dcpp/core/version.h>
#include <dcpp/settings/ProfileImport.h>

#include <dwt/Application.h>

#define WMU_WHERE_ARE_YOU_MSG _T("WMU_WHERE_ARE_YOU-{97AC0BBA-379E-403B-BDC8-7798CE766CAD}")

const UINT SingleInstance::WMU_WHERE_ARE_YOU = ::RegisterWindowMessage(WMU_WHERE_ARE_YOU_MSG);

static void sendCmdLine(HWND hOther, const tstring& cmdLine) {
	COPYDATASTRUCT cpd;
	cpd.dwData = 0;
	cpd.cbData = static_cast<DWORD>(sizeof(TCHAR) * (cmdLine.length() + 1));
	cpd.lpData = (void *)cmdLine.c_str();
	::SendMessage(hOther, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cpd));
}

struct OtherInstances {
	// The copy that uses our settings folder.
	HWND same = nullptr;
	// A copy too old to tell which settings folder it uses; ours, if this program was updated while it was running.
	HWND older = nullptr;
};

BOOL CALLBACK searchOtherInstance(HWND hWnd, LPARAM lParam) {
	auto& found = *reinterpret_cast<OtherInstances*>(lParam);
	ULONG_PTR result;
	if(::SendMessageTimeout(hWnd, SingleInstance::WMU_WHERE_ARE_YOU, SingleInstance::profile, 0, SMTO_BLOCK | SMTO_ABORTIFHUNG, 5000, &result)) {
		if(static_cast<LRESULT>(result) == SingleInstance::sameProfile()) {
			found.same = hWnd;
			return FALSE;
		}
		if(result == SingleInstance::WMU_WHERE_ARE_YOU && !found.older) {
			found.older = hWnd;
		}
	}
	return TRUE;
}

#ifdef _DEBUG
void (*old_handler)();

// Dummy function to have something to break at
void term_handler() {
	old_handler();
}
#endif

namespace {

// The folder given with /import "<folder>"; false when the switch isn't there. dwt's parser drops backslashes, so
// the arguments are split the way Windows splits them. /replace beside it: the replacement of the settings this program
// has already has been agreed to (File > Import DC++ settings).
bool importArgument(tstring& folder, bool* replace = nullptr) {
	int count = 0;
	auto args = ::CommandLineToArgvW(::GetCommandLineW(), &count);
	if(!args) {
		return false;
	}

	bool found = false;
	for(int i = 1; i < count; ++i) {
		if(replace && ::lstrcmpiW(args[i], L"/replace") == 0) {
			*replace = true;
		} else if(!found && ::lstrcmpiW(args[i], L"/import") == 0) {
			found = true;
			if(i + 1 < count) {
				folder = args[i + 1];
				// "C:\folder\" ends in an escaped quote rather than in the end of the argument.
				if(!folder.empty() && folder.back() == L'"') {
					folder.back() = L'\\';
				}
			}
		}
	}

	::LocalFree(args);
	return found;
}

int importMessage(const tstring& text, UINT flags) {
	return ::MessageBox(nullptr, text.c_str(), _T(APPNAME), flags | MB_SETFOREGROUND);
}

tstring importList(const StringList& names) {
	tstring ret;
	for(const auto& name: names) {
		ret += _T("\n") + Text::toT(name);
	}
	return ret;
}

// Settings of DC++ are offered at the first start, and /import "<folder>" brings them over on request. This runs
// before anything reads or writes the profile of this program. False: the user wants the program closed.
bool importProfile() {
	tstring folder;
	bool replace = false;
	const bool requested = importArgument(folder, &replace);

	const auto config = Util::getPath(Util::PATH_USER_CONFIG);
	const auto local = Util::getPath(Util::PATH_USER_LOCAL);
	const bool hasSettings = ProfileImport::hasSettings(config);
	if(!requested && hasSettings) {
		return true;
	}

	bindtextdomain(PACKAGE, LOCALEDIR);
	bind_textdomain_codeset(PACKAGE, "UTF-8");
	textdomain(PACKAGE);

	// Settings of DC++ right here (this program was unpacked or installed over a portable DC++) go before those in
	// AppData. The program folder is also the settings folder in the portable layout, but not with the installer's default.
	const auto program = Util::getPath(Util::PATH_GLOBAL_CONFIG);
	auto source = ProfileImport::describe(requested ? Text::fromT(folder) : config);
	if(!requested && source.empty()) {
		source = ProfileImport::describe(program);
	}
	if(!requested && source.empty()) {
		source = ProfileImport::findDefault();
	}
	if(source.empty()) {
		if(requested) {
			importMessage(str(TF_("There are no DC++ settings in \"%1%\". Give the folder that holds DCPlusPlus.xml.") % folder),
				MB_OK | MB_ICONWARNING);
		}
		return true;
	}

	// DC++ in the folder of this program: both work on the same favorite hubs, queue and hashes.
	const bool shared = ProfileImport::sameFolder(source.config, config);
	if(shared) {
		while(ProfileImport::isRunning(source)) {
			if(importMessage(T_("DC++ is running from the folder of NoxDC++. Close it and choose Retry, or choose Cancel to close NoxDC++."),
				MB_RETRYCANCEL | MB_ICONWARNING) != IDRETRY)
			{
				return false;
			}
		}
	}

	ProfileImport::Options options;
	// Themes and packages in the program folder are found there; a copy in the settings folder would double them.
	options.packages = !ProfileImport::sameFolder(source.config, program);
	if(!requested && shared) {
		const auto answer = importMessage(str(TF_("The folder of NoxDC++ holds the settings of DC++:\n%1%\n\nUse them in NoxDC++?\n\n"
			"Yes: DCPlusPlus.xml is copied to NoxDCPlusPlus.xml, and stays as it is.\n"
			"No: NoxDC++ starts with new settings.\n"
			"Cancel: NoxDC++ closes and nothing is changed.\n\n"
			"With Yes or No, NoxDC++ takes over the other files here (favorite hubs, download queue, certificate, file hashes) "
			"and changes them. To leave those of DC++ alone, choose Cancel, unpack NoxDC++ into a folder of its own and start "
			"it there with /import.") % Text::toT(source.config)), MB_YESNOCANCEL | MB_ICONQUESTION);
		if(answer != IDYES) {
			return answer == IDNO;
		}
	} else if(!requested) {
		if(importMessage(str(TF_("The settings of DC++ are in %1%.\n\nCopy them to NoxDC++? Settings, favorite hubs, "
			"the download queue, your certificate and the hashes of your files are copied. Nothing in the folder of DC++ "
			"is changed.\n\nDon't use DC++ and NoxDC++ on the same hub at the same time: they are the same user there.")
			% Text::toT(source.config)), MB_YESNO | MB_ICONQUESTION) != IDYES)
		{
			return true;
		}
	} else if(hasSettings) {
		if(!replace && importMessage(str(TF_("NoxDC++ already has settings in %1%.\n\nReplace them with those of DC++ from %2%? "
			"Each file that is replaced is kept with .bak added to its name.")
			% Text::toT(config) % Text::toT(source.config)), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
		{
			return true;
		}
		options.overwrite = true;
	}

	while(ProfileImport::isRunning(source)) {
		if(importMessage(T_("DC++ is running. Close it and choose Retry to copy everything.\n\nCancel goes on without "
			"the hashes of your files, which means that your share is hashed again."), MB_RETRYCANCEL | MB_ICONWARNING) != IDRETRY)
		{
			break;
		}
	}

	const auto result = ProfileImport::import(source, config, local, options);
	if(!result.failed.empty()) {
		importMessage(T_("These could not be copied:") + importList(result.failed), MB_OK | MB_ICONWARNING);
	} else if(requested) {
		importMessage(str(TF_("Copied from %1%:") % Text::toT(source.config)) + importList(result.copied),
			MB_OK | MB_ICONINFORMATION);
	}
	// Without its settings, a program in the folder of DC++ would go on to change DC++'s other files for nothing.
	return result.settings || !shared;
}

// Starts this program again to import from the folder, once this run has saved everything and closed.
void restartToImport(const tstring& program, tstring folder) {
	const auto shown = folder;
	// A backslash before the closing quote would escape it.
	if(!folder.empty() && folder.back() == _T('\\')) {
		folder += _T('\\');
	}
	tstring command = _T("\"") + program + _T("\" /import \"") + folder + _T("\" /replace");

	STARTUPINFO startup = { sizeof(startup) };
	PROCESS_INFORMATION process = {};
	if(::CreateProcess(program.c_str(), &command[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
		// Its dialogs go in front, as those of this program did.
		::AllowSetForegroundWindow(process.dwProcessId);
		::CloseHandle(process.hThread);
		::CloseHandle(process.hProcess);
	} else {
		importMessage(str(TF_("NoxDC++ could not be started again. To import the settings, start it with /import \"%1%\".") % shown),
			MB_OK | MB_ICONWARNING);
	}
}

} // namespace

int dwtMain(dwt::Application& app) {
#ifdef _DEBUG
	old_handler = std::set_terminate(&term_handler);

#ifndef CONSOLE
	// attach to the parent console, or create one
	if(AttachConsole(ATTACH_PARENT_PROCESS) || AllocConsole())
		freopen("conout$", "w", stdout);
#endif
#endif

	// https://www.kb.cert.org/vuls/id/707943 part III, "For Developers".
	::SetDllDirectory(_T(""));

	// Started elevated by the Connectivity settings page, the installer or the uninstaller to
	// change Windows Firewall for this program; DC++ itself doesn't start.
	for(const auto& param: app.getCommandLine().getParams()) {
		if(param == _T("/firewall-allow") || param == _T("/firewall-remove")) {
			WindowsFirewall::ComScope com;
			const auto program = WindowsFirewall::currentProgram();
			return WindowsFirewall::helperResult(param == _T("/firewall-allow") ?
				WindowsFirewall::allowProgram(program) : WindowsFirewall::removeProgram(program));
		}
	}

	Util::initialize();

	CrashLogger crashLogger;

	string configPathHash;
	{
		std::string configPath = Util::getPath(Util::PATH_USER_CONFIG);
		TigerTree tth(TigerTree::calcBlockSize(configPath.size(), 1));
		tth.update(configPath.data(), configPath.size());
		tth.finalize();
		configPathHash = tth.getRoot().toBase32();
		memcpy(&SingleInstance::profile, tth.getRoot().data, sizeof(SingleInstance::profile));
	}
#ifndef _DEBUG
	SingleInstance dcapp(Text::toT(string("{NOXDCPLUSPLUS-F818801A-178D-46EC-9BFD-4078CFF4AA41}") + configPathHash).c_str());
	if(dcapp.isRunning()) {
#else
	SingleInstance dcapp(Text::toT(string("{NOXDCPLUSPLUS-F818801A-178D-46EC-9BFD-4078CFF4AA40}") + configPathHash).c_str());
	if(dcapp.isRunning() && app.getCommandLine().getParams().size() > 1) {
#endif
		tstring folder;
		if(importArgument(folder)) {
			// The running program would ignore the switch; say why nothing was imported.
			importMessage(T_("NoxDC++ is running. Close it, then start it with /import again."), MB_OK | MB_ICONWARNING);
			return 1;
		}

		OtherInstances found;
		::EnumWindows(&searchOtherInstance, (LPARAM)&found);
		HWND hOther = found.same ? found.same : found.older;

		if(hOther) {
			// pop up
			::SetForegroundWindow(hOther);

			if( ::IsIconic(hOther)) {
				// restore
				::ShowWindow(hOther, SW_RESTORE);
			}
			sendCmdLine(hOther, app.getCommandLine().getParamsRaw());
		}

		return 1;
	}

	try {
		std::string module = File(Text::fromT(app.getModuleFileName()), File::READ, File::OPEN).read();
		TigerTree tth(TigerTree::calcBlockSize(module.size(), 1));
		tth.update(module.data(), module.size());
		tth.finalize();
		UiServices::tth = Text::toT(tth.getRoot().toBase32());
	} catch(const FileException&) {
		dcdebug("Failed reading exe\n");
	}

	try {
		if(!importProfile()) {
			return 0;
		}

		auto splash = new SplashWindow();

		startup();
		PluginUiWin::init();

		bindtextdomain(PACKAGE, LOCALEDIR);
		textdomain(PACKAGE);

		// load in a separate thread to avoid freezing the GUI thread.
		struct Loader : Thread {
			Loader(SplashWindow& splash) : Thread(), splash(splash) { }
			int run() {
				bool settingsReady = false;
				load([this, &settingsReady](const string& str) {
					if(!settingsReady) {
						this->splash.settingsLoaded();
						settingsReady = true;
					}
					this->splash(str);
				}, [this](float progress) {
					// Leave room for UI creation after the core loading stages finish.
					this->splash(progress * 0.9f);
				});

				splash(_("Starting user interface"));

				dwt::Application::instance().callAsync([this] {
					if(ResourceManager::getInstance()->isRTL()) {
						SetProcessDefaultLayout(LAYOUT_RTL);
					}

					dwtTexts::init();

					UiServices::init();

					MainWindow* wnd = new MainWindow;
					UiServices::mainWindow = wnd;

					this->splash.finish();
				});
				return 0;
			}
			SplashWindow& splash;
		} loader { *splash };

		loader.start();
		app.run();

	} catch(const std::exception& e) {
		dcdebug("Exception: %s\n", e.what());
	} catch(...) {
		dcdebug("Unknown exception");
	}
	PluginUiWin::uninit();
	UiServices::uninit();

	shutdown();

	if(!UiServices::importFolder.empty()) {
		// The program that is started must not take this one for a running instance.
		dcapp.release();
		restartToImport(app.getModuleFileName(), UiServices::importFolder);
	}

	return 0;
}

