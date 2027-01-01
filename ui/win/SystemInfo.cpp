/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../Core.h"

#include "../SystemInfo.h"

#include "../Convert.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

#include <dxgi.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <QCoreApplication>
#include <QSysInfo>

#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

namespace SystemInfo {

using namespace dcpp;
using std::string;
using std::vector;

namespace {

string bytes(uint64_t value) { return Util::formatBytes(static_cast<int64_t>(value)); }

string registryString(const wchar_t* path, const wchar_t* name) {
	wchar_t buffer[256] = {};
	DWORD size = sizeof(buffer) - sizeof(wchar_t);
	if(::RegGetValueW(HKEY_LOCAL_MACHINE, path, name, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS) {
		return string();
	}
	return tidy(Text::fromT(buffer));
}

bool registryNumber(const wchar_t* path, const wchar_t* name, DWORD& value) {
	DWORD size = sizeof(value);
	return ::RegGetValueW(HKEY_LOCAL_MACHINE, path, name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS;
}

string nativeBits() {
	SYSTEM_INFO info = {};
	::GetNativeSystemInfo(&info);
	return info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 || info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64 ? "64-bit" : "32-bit";
}

/** The version as Windows has it. (GetVersionEx says an older one to a program whose manifest does not name the newest.) */
bool versionOf(OSVERSIONINFOEXW& info) {
	info = {};
	info.dwOSVersionInfoSize = sizeof(info);
	using VersionFunction = LONG (WINAPI*)(OSVERSIONINFOEXW*);
	VersionFunction function = nullptr;
	const auto module = ::GetModuleHandleW(L"ntdll.dll");
	const auto address = module ? ::GetProcAddress(module, "RtlGetVersion") : nullptr;
	static_assert(sizeof(function) == sizeof(address), "The size of a pointer to a function");
	std::memcpy(&function, &address, sizeof(function));
	return function && function(&info) == 0;
}

/** The edition as people know it, from what the registry calls it. */
string editionName(const string& id, unsigned build) {
	struct Edition {
		const char* id;
		const char* name;
		/** A long-term servicing edition: LTSB before Windows 10 1809, LTSC since. */
		bool longTerm;
	};
	static const Edition editions[] = {
		{ "Core", "Home", false }, { "CoreN", "Home N", false }, { "CoreSingleLanguage", "Home Single Language", false },
		{ "CoreCountrySpecific", "Home China", false },
		{ "Professional", "Pro", false }, { "ProfessionalN", "Pro N", false },
		{ "ProfessionalWorkstation", "Pro for Workstations", false }, { "ProfessionalWorkstationN", "Pro N for Workstations", false },
		{ "ProfessionalEducation", "Pro Education", false }, { "ProfessionalEducationN", "Pro Education N", false },
		{ "Education", "Education", false }, { "EducationN", "Education N", false },
		{ "Enterprise", "Enterprise", false }, { "EnterpriseN", "Enterprise N", false },
		{ "EnterpriseG", "Enterprise G", false }, { "EnterpriseGN", "Enterprise G N", false },
		{ "EnterpriseS", "Enterprise", true }, { "EnterpriseSN", "Enterprise N", true },
		{ "IoTEnterprise", "IoT Enterprise", false }, { "IoTEnterpriseK", "IoT Enterprise Subscription", false },
		{ "IoTEnterpriseS", "IoT Enterprise", true }, { "IoTEnterpriseSK", "IoT Enterprise Subscription", true },
		{ "CloudEdition", "SE", false }, { "CloudEditionN", "SE N", false }, { "Cloud", "S", false },
		{ "ServerStandard", "Standard", false }, { "ServerDatacenter", "Datacenter", false },
		{ "ServerStandardCore", "Standard (Server Core)", false }, { "ServerDatacenterCore", "Datacenter (Server Core)", false },
		{ "ServerAzureStackHCICor", "Azure Stack HCI", false }
	};
	for(const auto& edition: editions) {
		if(Util::stricmp(id, string(edition.id)) != 0) {
			continue;
		}
		string name = edition.name;
		if(edition.longTerm) {
			switch(build) {
			case 10240: name += " LTSB 2015"; break;
			case 14393: name += " LTSB 2016"; break;
			case 17763: name += " LTSC 2019"; break;
			case 19044: name += " LTSC 2021"; break;
			case 26100: name += " LTSC 2024"; break;
			default: name += " LTSC"; break;
			}
		}
		return name;
	}
	return id;
}

string shortName(const OSVERSIONINFOEXW& info) {
	if(info.wProductType != VER_NT_WORKSTATION) {
		return "Windows Server";
	}
	return info.dwMajorVersion > 10 || info.dwBuildNumber >= 22000 ? "Windows 11" : "Windows 10";
}

uint64_t ticksOf(const FILETIME& value) {
	return (static_cast<uint64_t>(value.dwHighDateTime) << 32) | value.dwLowDateTime;
}

/** The time a program uses is counted in these. */
constexpr double TicksPerSecond = 10000000;

unsigned threadCount() {
	unsigned count = 0;
	const HANDLE list = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if(list == INVALID_HANDLE_VALUE) {
		return count;
	}
	PROCESSENTRY32W entry = {};
	entry.dwSize = sizeof(entry);
	for(BOOL more = ::Process32FirstW(list, &entry); more && !count; more = ::Process32NextW(list, &entry)) {
		if(entry.th32ProcessID == ::GetCurrentProcessId()) {
			count = entry.cntThreads;
		}
	}
	::CloseHandle(list);
	return count;
}

}

// "Windows 11 Version 24H2 Pro 64-bit (build 26100.2605)".
string name() {
	OSVERSIONINFOEXW info;
	if(!versionOf(info)) {
		return "Windows " + nativeBits();
	}
	const wchar_t* const key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
	auto version = registryString(key, L"DisplayVersion");
	if(version.empty()) {
		version = registryString(key, L"ReleaseId");
	}
	const auto edition = editionName(registryString(key, L"EditionID"), info.dwBuildNumber);
	DWORD revision = 0;
	const bool hasRevision = registryNumber(key, L"UBR", revision);
	return shortName(info) + (version.empty() ? "" : " Version " + version) + (edition.empty() ? "" : " " + edition) + " " + nativeBits() +
		" (build " + std::to_string(info.dwBuildNumber) + (hasRevision ? "." + std::to_string(revision) : string()) + ")";
}

Cpu cpu() {
	Cpu cpu;
	const wchar_t* const key = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
	const auto name = registryString(key, L"ProcessorNameString");
	if(!name.empty()) {
		cpu.name = name;
	}
	DWORD mhz = 0;
	if(registryNumber(key, L"~MHz", mhz) && mhz) {
		cpu.clock = Util::toString(static_cast<double>(mhz) / 1000) + " GHz";
	}

	// One record for each core, whatever number of threads it runs, in all groups of processors.
	DWORD length = 0;
	::GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
	vector<uint8_t> data(length);
	if(length && ::GetLogicalProcessorInformationEx(RelationProcessorCore, reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(data.data()), &length)) {
		for(size_t offset = 0; offset + offsetof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX, Processor) <= length;) {
			const auto* const record = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(data.data() + offset);
			if(!record->Size || record->Size > length - offset) {
				break;
			}
			if(record->Relationship == RelationProcessorCore) {
				++cpu.cores;
			}
			offset += record->Size;
		}
	}
	cpu.threads = ::GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
	return cpu;
}

vector<Gpu> gpus() {
	vector<Gpu> result;
	const auto module = ::LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if(!module) {
		return result;
	}
	using FactoryFunction = HRESULT (WINAPI*)(REFIID, void**);
	FactoryFunction create = nullptr;
	const auto address = ::GetProcAddress(module, "CreateDXGIFactory");
	static_assert(sizeof(create) == sizeof(address), "The size of a pointer to a function");
	std::memcpy(&create, &address, sizeof(create));
	IDXGIFactory* factory = nullptr;
	if(create && SUCCEEDED(create(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&factory)))) {
		for(UINT index = 0; index < 16; ++index) {
			IDXGIAdapter* adapter = nullptr;
			if(factory->EnumAdapters(index, &adapter) != S_OK) {
				break;
			}
			DXGI_ADAPTER_DESC info = {};
			// (Microsoft's own one draws with the processor: it is no adapter.)
			if(SUCCEEDED(adapter->GetDesc(&info)) && !(info.VendorId == 0x1414 && info.DeviceId == 0x8c)) {
				result.push_back({ tidy(Text::fromT(info.Description)), bytes(info.DedicatedVideoMemory) });
			}
			adapter->Release();
		}
		factory->Release();
	}
	::FreeLibrary(module);
	return result;
}

Memory memory() {
	Memory memory;
	MEMORYSTATUSEX status = {};
	status.dwLength = sizeof(status);
	if(::GlobalMemoryStatusEx(&status)) {
		memory.total = status.ullTotalPhys;
		memory.available = status.ullAvailPhys;
	}
	return memory;
}

// By volume, so that the ones that are mounted in a folder count, too.
vector<Drive> drives() {
	vector<Drive> result;
	// An empty card reader must not show a question for a disk.
	DWORD before = 0;
	const bool modeSet = ::SetThreadErrorMode(SEM_FAILCRITICALERRORS, &before);
	wchar_t volume[MAX_PATH] = {};
	const auto search = ::FindFirstVolumeW(volume, MAX_PATH);
	if(search != INVALID_HANDLE_VALUE) {
		do {
			const auto type = ::GetDriveTypeW(volume);
			ULARGE_INTEGER available = {}, total = {}, free = {};
			if((type != DRIVE_FIXED && type != DRIVE_REMOVABLE) || !::GetDiskFreeSpaceExW(volume, &available, &total, &free) || !total.QuadPart) {
				continue;
			}
			Drive drive;
			drive.free = free.QuadPart;
			drive.total = total.QuadPart;
			drive.removable = type == DRIVE_REMOVABLE;
			// The paths it has, one after the other; the first is the one that is shown.
			vector<wchar_t> names(MAX_PATH);
			DWORD needed = 0;
			if(!::GetVolumePathNamesForVolumeNameW(volume, names.data(), static_cast<DWORD>(names.size()), &needed) && ::GetLastError() == ERROR_MORE_DATA &&
				needed > names.size() && needed < 65536)
			{
				names.assign(needed, L'\0');
				::GetVolumePathNamesForVolumeNameW(volume, names.data(), static_cast<DWORD>(names.size()), &needed);
			}
			names.back() = L'\0';
			drive.path = Text::fromT(names.data());
			drive.mounted = !drive.path.empty();
			result.push_back(std::move(drive));
		} while(::FindNextVolumeW(search, volume, MAX_PATH));
		::FindVolumeClose(search);
	}
	if(modeSet) {
		::SetThreadErrorMode(before, nullptr);
	}
	std::stable_sort(result.begin(), result.end(), [](const Drive& a, const Drive& b) {
		return Util::stricmp(a.path, b.path) < 0;
	});
	return result;
}

double systemSeconds() {
	return static_cast<double>(::GetTickCount64()) / 1000;
}

double programSeconds() {
	FILETIME created = {}, exited = {}, kernel = {}, user = {}, now = {};
	::GetSystemTimeAsFileTime(&now);
	if(!::GetProcessTimes(::GetCurrentProcess(), &created, &exited, &kernel, &user) || ticksOf(now) < ticksOf(created)) {
		return -1;
	}
	return static_cast<double>(ticksOf(now) - ticksOf(created)) / TicksPerSecond;
}

string compiler() {
#if defined(__clang__)
	return string("LLVM-MinGW Clang ") + __clang_version__;
#else
	return string("MinGW-w64 GCC ") + __VERSION__;
#endif
}

Usage usage() {
	Usage result;
	const HANDLE process = ::GetCurrentProcess();
	PROCESS_MEMORY_COUNTERS memory = {};
	memory.cb = sizeof(memory);
	if(::GetProcessMemoryInfo(process, &memory, sizeof(memory))) {
		result.memory = memory.WorkingSetSize;
		result.peakMemory = memory.PeakWorkingSetSize;
	}
	result.threads = threadCount();
	FILETIME created = {}, exited = {}, kernel = {}, user = {};
	if(::GetProcessTimes(process, &created, &exited, &kernel, &user)) {
		result.cpuSeconds = static_cast<double>(ticksOf(kernel) + ticksOf(user)) / TicksPerSecond;
	}
	return result;
}

Lines aboutSystem() {
	OSVERSIONINFOEXW info;
	return { { QStringLiteral("Windows"), !versionOf(info) ? QStringLiteral("Unknown") :
		QStringLiteral("%1 %2.%3.%4").arg(qs(shortName(info))).arg(info.dwMajorVersion).arg(info.dwMinorVersion).arg(info.dwBuildNumber) } };
}

Lines aboutProcess() {
	Lines lines;
	const auto unavailable = QStringLiteral("Unavailable");
	const HANDLE process = ::GetCurrentProcess();
	FILETIME created = {}, exited = {}, kernel = {}, user = {};
	const auto seconds = [](const FILETIME& time) { return qs(Util::formatSeconds(static_cast<int64_t>(static_cast<double>(ticksOf(time)) / TicksPerSecond))); };
	lines.emplace_back(QStringLiteral("CPU time"), ::GetProcessTimes(process, &created, &exited, &kernel, &user) ?
		QStringLiteral("%1 kernel, %2 user (h:mm:ss)").arg(seconds(kernel), seconds(user)) : unavailable);

	const auto threads = threadCount();
	lines.emplace_back(QStringLiteral("Threads"), threads ? QString::number(threads) : unavailable);
	DWORD handles = 0;
	lines.emplace_back(QStringLiteral("Handles"), ::GetProcessHandleCount(process, &handles) ? QString::number(handles) : unavailable);
	const auto objects = [process, &unavailable](DWORD kind) {
		::SetLastError(ERROR_SUCCESS);
		const auto count = ::GetGuiResources(process, kind);
		return count || ::GetLastError() == ERROR_SUCCESS ? QString::number(count) : unavailable;
	};
	lines.emplace_back(QStringLiteral("GDI objects"), objects(GR_GDIOBJECTS));
	lines.emplace_back(QStringLiteral("USER objects"), objects(GR_USEROBJECTS));

	PROCESS_MEMORY_COUNTERS_EX memory = {};
	memory.cb = sizeof(memory);
	const bool known = ::GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory));
	const auto size = [known, &unavailable](SIZE_T value) { return known ? qs(bytes(value)) : unavailable; };
	lines.emplace_back(QStringLiteral("Working set (resident memory)"), size(memory.WorkingSetSize));
	lines.emplace_back(QStringLiteral("Peak working set"), size(memory.PeakWorkingSetSize));
	lines.emplace_back(QStringLiteral("Private bytes (committed memory)"), size(memory.PrivateUsage));
	return lines;
}

}

}
