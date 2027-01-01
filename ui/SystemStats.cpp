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

#include "Core.h"
#include "SystemStats.h"

#include "SystemInfo.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QUrl>

#include <bzlib.h>
#include <maxminddb.h>
#include <miniupnpc/miniupnpc.h>
#include <openssl/crypto.h>
#include <zlib.h>
#include <zstd.h>

#include <algorithm>
#include <cstdio>

#include <dcpp/connection/socket/Socket.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/db/SQLiteDB.h>
#include <dcpp/core/version.h>
#include <dcpp/hub/Client.h>
#include <dcpp/protocol/ProtocolFeatures.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace SystemStats {

using namespace dcpp;
using std::string;

namespace {

typedef StatsTemplate::Values Values;

string bytes(uint64_t value) { return Util::formatBytes(static_cast<int64_t>(value)); }

string number(uint64_t value) { return std::to_string(value); }

// When the program file was last written, in the format of __DATE__ __TIME__ ("Dec  1 2026 17:02:38"), because a
// compile-time stamp would only change when this one file did.
string builtTime() {
	const auto time = QFileInfo(QCoreApplication::applicationFilePath()).lastModified();
	if(!time.isValid() || time.date().month() < 1) {
		return "Unknown";
	}
	static const char* const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	char text[40];
	snprintf(text, sizeof(text), "%s %2d %d %02d:%02d:%02d", months[time.date().month() - 1], time.date().day(), time.date().year(),
		time.time().hour(), time.time().minute(), time.time().second());
	return text;
}

void addClient(Values& v) {
	v.set("app", FULL_APPNAME);
	v.set("version", versionString);
	v.set("version.full", versionString);
	v.set("build", versionBuild);
	v.set("compiler", SystemInfo::compiler());
	v.set("built", builtTime());
	const auto uptime = [](double seconds) { return seconds >= 0 ? formatDuration(static_cast<uint64_t>(seconds)) : string("Unknown"); };
	v.set("uptime.client", uptime(SystemInfo::programSeconds()));
	v.set("uptime.system", uptime(SystemInfo::systemSeconds()));

	const auto usage = SystemInfo::usage();
	v.set("ram.client", usage.memory ? bytes(usage.memory) : "Unknown");
	v.set("ram.clientpeak", usage.peakMemory ? bytes(usage.peakMemory) : "Unknown");
	v.set("threads.client", usage.threads ? number(usage.threads) : "Unknown");
	v.set("cputime.client", uptime(usage.cpuSeconds));
}

void addSystem(Values& v) {
	v.set("os", SystemInfo::name());
	const auto cpu = SystemInfo::cpu();
	v.set("cpu", cpu.name);
	v.set("clock", cpu.clock);
	v.set("cores", cpu.cores ? std::to_string(cpu.cores) : "Unknown");
	v.set("threads", std::to_string(cpu.threads));

	const auto memory = SystemInfo::memory();
	if(memory.total) {
		const auto used = memory.total - std::min(memory.total, memory.available);
		v.set("ram.free", bytes(memory.available));
		v.set("ram.total", bytes(memory.total));
		v.set("ram.used", std::to_string(static_cast<unsigned>(used * 100 / memory.total)));
		v.set("ram.usedbytes", bytes(used));
	} else {
		for(const char* name: { "ram.free", "ram.total", "ram.used", "ram.usedbytes" }) v.set(name, "Unknown");
	}

	string resolution = "Unknown";
	if(const auto* screen = QGuiApplication::primaryScreen()) {
		const auto size = screen->size() * screen->devicePixelRatio();
		resolution = number(static_cast<uint64_t>(size.width())) + "x" + number(static_cast<uint64_t>(size.height()));
	}
	v.set("resolution", resolution);
	v.declareGroup("gpu");
	for(const auto& gpu: SystemInfo::gpus()) {
		auto& row = v.addRow("gpu");
		row["name"] = gpu.name;
		row["vram"] = gpu.memory;
	}
}

void addStorage(Values& v) {
	const auto drives = SystemInfo::drives();
	uint64_t storageFree = 0, storageTotal = 0, listedFree = 0, listedTotal = 0, listed = 0;
	v.declareGroup("drive");
	for(const auto& drive: drives) {
		if(!drive.removable) {
			storageFree += drive.free;
			storageTotal += drive.total;
		}
		if(!drive.mounted) {
			continue;
		}
		listedFree += drive.free;
		listedTotal += drive.total;
		++listed;
		auto& row = v.addRow("drive");
		row["path"] = drive.path;
		row["free"] = bytes(drive.free);
		row["total"] = bytes(drive.total);
		row["type"] = drive.removable ? "Removable" : "Fixed";
		row["note"] = drive.removable ? " (removable)" : "";
	}
	v.set("storage.free", bytes(storageFree));
	v.set("storage.total", bytes(storageTotal));
	v.set("drives.free", bytes(listedFree));
	v.set("drives.total", bytes(listedTotal));
	v.set("drives.count", number(listed));
}

// "4.0.1 - 1 Dec 2026", of the library in use: the one of the system can be newer than what the program was built with.
string openSsl() {
	const string version = OpenSSL_version(OPENSSL_FULL_VERSION_STRING), text = OpenSSL_version(OPENSSL_VERSION);
	const auto found = text.find(version + ' ');
	return SystemInfo::tidy(version + (found == string::npos ? string() : " - " + text.substr(found + version.size() + 1)));
}

void addLibraries(Values& v) {
	v.set("lib.qt", qVersion());
	v.set("lib.zlib", SystemInfo::tidy(zlibVersion()));
	v.set("lib.bzip2", SystemInfo::tidy(BZ2_bzlibVersion()));
	v.set("lib.openssl", openSsl());
	v.set("lib.miniupnpc", MINIUPNPC_VERSION);
	const auto geoip = MMDB_lib_version();
	v.set("lib.geoip", geoip && *geoip ? geoip : "Bundled");
	v.set("lib.sqlite", SQLiteDB::getLibraryVersion());
	v.set("lib.zstd", ZSTD_versionString());
}

// What the program says it supports, as the code that sends it builds it.
void addProtocol(Values& v) {
	v.set("adc.supports.hub", ProtocolFeatures::join(ProtocolFeatures::adcHub()));
	v.set("adc.supports.info", ProtocolFeatures::join(ProtocolFeatures::adcInfoTypical()));
	v.set("adc.supports.client", ProtocolFeatures::join(ProtocolFeatures::adcClient(true)));
	v.set("nmdc.supports.hub", ProtocolFeatures::join(ProtocolFeatures::nmdcHub()));
	v.set("nmdc.supports.client", ProtocolFeatures::join(ProtocolFeatures::nmdcClient(false)));
	v.set("nmdc.lock", SystemInfo::tidy(ProtocolFeatures::nmdcLock()));
	v.set("nmdc.pk", SystemInfo::tidy(ProtocolFeatures::nmdcPk()));
}

void addNetwork(Values& v) {
	const auto up = SETTING(TOTAL_UPLOAD), down = SETTING(TOTAL_DOWNLOAD);
	v.set("net.session_up", bytes(Socket::getTotalUp()));
	v.set("net.total_up", bytes(up));
	v.set("net.session_down", bytes(Socket::getTotalDown()));
	v.set("net.total_down", bytes(down));
	// A new installation has nothing downloaded to divide by.
	v.set("net.ratio", down > 0 ? Util::toString(double(up) / double(down)) : "N/A");

	const auto uploads = UploadManager::getInstance();
	v.set("net.uploads", uploads ? number(uploads->getUploadCount()) : "0");
	v.set("net.up_speed", uploads ? bytes(std::max<int64_t>(0, uploads->getRunningAverage())) : bytes(0));
	const auto downloads = DownloadManager::getInstance();
	v.set("net.downloads", downloads ? number(downloads->getDownloadCount()) : "0");
	v.set("net.down_speed", downloads ? bytes(std::max<int64_t>(0, downloads->getRunningAverage())) : bytes(0));
}

void addShare(Values& v) {
	const auto share = ShareManager::getInstance();
	v.set("share.size", bytes(share ? static_cast<uint64_t>(std::max<int64_t>(0, share->getShareSize())) : 0));
	v.set("share.files", number(share ? share->getSharedFiles() : 0));
	const auto uploads = UploadManager::getInstance();
	v.set("slots.free", number(uploads ? static_cast<uint64_t>(std::max(0, uploads->getFreeSlots())) : 0));
	v.set("slots.total", number(static_cast<uint64_t>(std::max(0, SETTING(SLOTS)))));
	v.set("hubs", Client::getCounts());
}

} // namespace

string formatDuration(uint64_t seconds, size_t levels) {
	static const struct { uint64_t length; const char* name; } units[] = {
		{ 60 * 60 * 24 * 7, "week" }, { 60 * 60 * 24, "day" }, { 60 * 60, "hour" }, { 60, "minute" }, { 1, "second" }
	};
	string result;
	for(const auto& unit: units) {
		const auto count = seconds / unit.length;
		if(!count) continue;
		if(!result.empty()) result += ' ';
		result += std::to_string(count) + ' ' + unit.name;
		if(count != 1) result += 's';
		if(--levels == 0) return result;
		seconds %= unit.length;
	}
	return result.empty() ? "0 seconds" : result;
}

namespace {

std::function<bool (const QString&)>& fileOpener() {
	static std::function<bool (const QString&)> opener;
	return opener;
}

}

void setFileOpener(std::function<bool (const QString& path)> opener) {
	fileOpener() = std::move(opener);
}

void openTemplateFile() {
	const auto path = StatsTemplate::filePath();
	if(File::getSize(path) < 0) StatsTemplate::writeDefaultFile(path, false);
	const auto local = QString::fromStdString(path);
	const bool opened = fileOpener() ? fileOpener()(local) : QDesktopServices::openUrl(QUrl::fromLocalFile(local));
	if(!opened) {
		throw Exception("No program is set to open text files");
	}
}

void resetTemplates() {
	StatsTemplate::writeDefaultFile(StatsTemplate::filePath(), true);
}

StatsTemplate::Values collect() {
	Values v;
	addClient(v);
	addSystem(v);
	addStorage(v);
	addLibraries(v);
	addProtocol(v);
	addNetwork(v);
	addShare(v);
	return v;
}

StatsTemplate::Result report(const string& name, bool rich) {
	string warning;
	const auto file = StatsTemplate::loadFile(StatsTemplate::filePath(), warning);
	auto result = StatsTemplate::render(file, name, rich, collect());
	if(!warning.empty()) result.warning = warning + (result.warning.empty() ? string() : "\n" + result.warning);
	return result;
}

}

}
