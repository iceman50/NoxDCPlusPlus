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

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QSet>
#include <QStorageInfo>
#include <QSysInfo>
#include <QUrl>

#include <bzlib.h>
#include <maxminddb.h>
#include <miniupnpc/miniupnpc.h>
#include <openssl/opensslv.h>
#include <zlib.h>
#include <zstd.h>

#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <set>
#include <thread>

#include <dcpp/connection/socket/Socket.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/db/SQLiteDB.h>
#include <dcpp/core/version.h>
#include <dcpp/protocol/ProtocolFeatures.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace SystemStats {

using namespace dcpp;
using std::string;
using std::vector;

namespace {

typedef StatsTemplate::Values Values;

// Device strings: no control characters, no runs of spaces, no padding.
string tidy(const string& value) {
	string result;
	bool space = true;
	for(const char c: value) {
		if(static_cast<unsigned char>(c) <= ' ') {
			if(!space) result += ' ';
			space = true;
		} else {
			result += c;
			space = false;
		}
	}
	if(!result.empty() && result.back() == ' ') result.pop_back();
	return result;
}

string bytes(uint64_t value) { return Util::formatBytes(static_cast<int64_t>(value)); }

string number(uint64_t value) { return std::to_string(value); }

/** The whole text of a (small) file of /proc or /sys; empty when it can't be read. */
QByteArray readFile(const QString& path, qint64 limit = 1 << 20) {
	QFile file(path);
	if(!file.open(QIODevice::ReadOnly)) {
		return QByteArray();
	}
	// /proc files report no size: read what is there.
	return file.read(limit);
}

string firstLine(const QString& path) {
	const auto text = readFile(path, 4096);
	const auto end = text.indexOf('\n');
	return tidy((end < 0 ? text : text.left(end)).toStdString());
}

/** A value of /etc/os-release ("PRETTY_NAME"), without its quotes. */
string osRelease(const char* key) {
	for(const auto& line: readFile(QStringLiteral("/etc/os-release")).split('\n')) {
		const auto prefix = QByteArray(key) + '=';
		if(line.startsWith(prefix)) {
			auto value = line.mid(prefix.size()).trimmed();
			if(value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front()) {
				value = value.mid(1, value.size() - 2);
			}
			return tidy(value.toStdString());
		}
	}
	return string();
}

string nativeBits() {
	const auto architecture = QSysInfo::currentCpuArchitecture();
	return architecture.contains(QLatin1String("64")) || architecture == QLatin1String("riscv64") ? "64-bit" : "32-bit";
}

// "Debian GNU/Linux 13 (trixie) 64-bit (kernel 6.6.87.2-microsoft-standard-WSL2)".
string linuxVersion() {
	auto name = osRelease("PRETTY_NAME");
	if(name.empty()) {
		name = tidy(QSysInfo::prettyProductName().toStdString());
	}
	if(name.empty()) {
		name = "Linux";
	}
	string result = name + " " + nativeBits();
	const auto kernel = tidy(QSysInfo::kernelVersion().toStdString());
	if(!kernel.empty()) {
		result += " (kernel " + kernel + ")";
	}
	return result;
}

struct Cpu {
	string name = "Unknown CPU";
	string clock = "Unknown";
	unsigned cores = 0, threads = 0;
};

Cpu cpuInfo() {
	Cpu cpu;
	const auto text = readFile(QStringLiteral("/proc/cpuinfo"), 8 << 20);
	double mhz = 0;
	std::set<std::pair<string, string>> coreIds;
	string physical, modelName, model, hardware;
	unsigned counted = 0;
	for(const auto& line: text.split('\n')) {
		const auto colon = line.indexOf(':');
		if(colon < 0) {
			continue;
		}
		const auto key = line.left(colon).trimmed();
		const auto value = tidy(line.mid(colon + 1).toStdString());
		if(key == "processor") {
			++counted;
		} else if(key == "model name" && modelName.empty()) {
			modelName = value;
		} else if(key == "Model" && model.empty()) {
			model = value;
		} else if(key == "Hardware" && hardware.empty()) {
			hardware = value;
		} else if(key == "cpu MHz" && mhz == 0) {
			mhz = std::atof(value.c_str());
		} else if(key == "physical id") {
			physical = value;
		} else if(key == "core id") {
			coreIds.insert({ physical, value });
		}
	}
	for(const auto* name: { &modelName, &model, &hardware }) {
		if(!name->empty()) {
			cpu.name = *name;
			break;
		}
	}

	// The highest speed the processor can run at, as the name states it, where the system says; the speed it runs at
	// right now otherwise.
	const auto maxKHz = std::atof(firstLine(QStringLiteral("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq")).c_str());
	if(maxKHz > 0) {
		mhz = maxKHz / 1000;
	}
	if(mhz > 0) {
		cpu.clock = Util::toString(mhz / 1000) + " GHz";
	}

	const auto online = std::thread::hardware_concurrency();
	cpu.threads = online ? online : counted;
	cpu.cores = static_cast<unsigned>(coreIds.size());
	if(!cpu.cores && cpu.threads) {
		// Virtual machines and some other architectures say nothing of cores: a processor is a core.
		cpu.cores = cpu.threads;
	}
	return cpu;
}

struct Gpu {
	string name;
	string memory;
};

string hex4(unsigned value) {
	char text[8];
	snprintf(text, sizeof(text), "%04x", value & 0xffffu);
	return text;
}

string vendorShortName(unsigned vendor) {
	switch(vendor) {
	case 0x10de: return "NVIDIA";
	case 0x1002: case 0x1022: return "AMD";
	case 0x8086: return "Intel";
	case 0x1af4: return "Virtio";
	case 0x15ad: return "VMware";
	case 0x1234: return "QEMU";
	case 0x1414: return "Microsoft";
	case 0x1ab8: return "Parallels";
	case 0x80ee: return "VirtualBox";
	case 0x106b: return "Apple";
	case 0x5143: case 0x17cb: return "Qualcomm";
	default: return string();
	}
}

QString defaultIdsPath() {
	for(const char* path: { "/usr/share/hwdata/pci.ids", "/usr/share/misc/pci.ids", "/usr/share/pci.ids", "/var/lib/pciutils/pci.ids" }) {
		if(QFileInfo::exists(QString::fromLatin1(path))) {
			return QString::fromLatin1(path);
		}
	}
	return QString();
}

}

string pciDeviceName(unsigned vendor, unsigned device, const string& idsPath) {
	auto shortName = vendorShortName(vendor);
	string deviceName;
	QFile file(idsPath.empty() ? defaultIdsPath() : QString::fromStdString(idsPath));
	if(file.fileName().isEmpty() || !file.open(QIODevice::ReadOnly)) {
		file.setFileName(QString());
	} else {
		const auto vendorId = QByteArray::fromStdString(hex4(vendor));
		const auto deviceId = QByteArray::fromStdString(hex4(device));
		bool inVendor = false;
		while(!file.atEnd()) {
			const auto line = file.readLine();
			if(line.isEmpty() || line.startsWith('#') || line.startsWith('\n')) {
				continue;
			}
			if(line[0] != '\t') {
				if(inVendor) {
					break;
				}
				inVendor = line.size() > 6 && line.startsWith(vendorId) && line[4] == ' ';
				if(inVendor && shortName.empty()) {
					// A vendor this does not have a short name for: the list's name for it.
					shortName = tidy(line.mid(6).toStdString());
				}
			} else if(inVendor && line.size() > 7 && line[1] != '\t' && line.mid(1, 4) == deviceId && line[5] == ' ') {
				deviceName = tidy(line.mid(7).toStdString());
				break;
			}
		}
	}

	if(deviceName.empty()) {
		return (shortName.empty() ? "PCI " + hex4(vendor) : shortName) + " adapter " + hex4(device);
	}
	// "GA104 [GeForce RTX 3070]": what is in the brackets is the name people know it by.
	const auto open = deviceName.find('['), close = deviceName.rfind(']');
	if(open != string::npos && close != string::npos && close > open + 1) {
		deviceName = deviceName.substr(open + 1, close - open - 1);
	}
	if(!shortName.empty() && deviceName.compare(0, shortName.size(), shortName) != 0) {
		deviceName = shortName + " " + deviceName;
	}
	return deviceName;
}

namespace {

unsigned parseHex(const string& text) {
	return static_cast<unsigned>(std::strtoul(text.c_str(), nullptr, 16));
}

vector<Gpu> gpuInfo() {
	vector<Gpu> result;
	const QDir drm(QStringLiteral("/sys/class/drm"));
	auto cards = drm.entryList({ QStringLiteral("card*") }, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
	for(const auto& card: cards) {
		// card0, card1 are the adapters; card0-HDMI-A-1 and the like are their connectors.
		bool isNumber = false;
		card.mid(4).toInt(&isNumber);
		if(!isNumber) {
			continue;
		}
		const auto device = drm.filePath(card) + QStringLiteral("/device");
		const auto vendor = parseHex(firstLine(device + QStringLiteral("/vendor")));
		const auto id = parseHex(firstLine(device + QStringLiteral("/device")));
		if(!vendor) {
			continue;
		}
		Gpu gpu;
		gpu.name = pciDeviceName(vendor, id);
		const auto vram = firstLine(device + QStringLiteral("/mem_info_vram_total"));
		gpu.memory = vram.empty() ? "Unknown" : bytes(std::strtoull(vram.c_str(), nullptr, 10));
		result.push_back(std::move(gpu));
	}
	return result;
}

struct Drive {
	string path;
	uint64_t free = 0, total = 0;
	bool removable = false;
};

/** Whether the disk the device is on says it is removable (a USB stick, a card). */
bool isRemovable(const QString& device) {
	const auto name = QFileInfo(device).canonicalFilePath().section(QLatin1Char('/'), -1);
	if(name.isEmpty()) {
		return false;
	}
	auto real = QFileInfo(QStringLiteral("/sys/class/block/") + name).canonicalFilePath();
	if(real.isEmpty()) {
		return false;
	}
	if(QFile::exists(real + QStringLiteral("/partition"))) {
		real = QFileInfo(real).dir().absolutePath();
	}
	return firstLine(real + QStringLiteral("/removable")) == "1";
}

// Every local file system on a disk of this computer. Network and virtual file systems are left out (asking an
// unreachable one can freeze the window), and so are optical media, disk images (loop devices, snaps) and a
// file system that is mounted a second time.
vector<Drive> localDrives() {
	vector<Drive> result;
	QSet<QString> seen;
	auto volumes = QStorageInfo::mountedVolumes();
	std::stable_sort(volumes.begin(), volumes.end(), [](const QStorageInfo& a, const QStorageInfo& b) {
		return a.rootPath().size() < b.rootPath().size();
	});
	for(const auto& volume: volumes) {
		const auto device = QString::fromUtf8(volume.device());
		const auto type = QString::fromUtf8(volume.fileSystemType());
		if(!volume.isValid() || !volume.isReady() || !device.startsWith(QLatin1String("/dev/")) || !volume.bytesTotal()) {
			continue;
		}
		static const char* const excludedDevices[] = { "/dev/loop", "/dev/ram", "/dev/zram", "/dev/sr", "/dev/fd" };
		if(std::any_of(std::begin(excludedDevices), std::end(excludedDevices), [&](const char* prefix) { return device.startsWith(QLatin1String(prefix)); })) {
			continue;
		}
		static const char* const excludedTypes[] = { "squashfs", "iso9660", "udf", "overlay", "tmpfs", "devtmpfs", "ramfs", "erofs", "cramfs" };
		if(std::any_of(std::begin(excludedTypes), std::end(excludedTypes), [&](const char* name) { return type == QLatin1String(name); })) {
			continue;
		}
		const auto canonical = QFileInfo(device).canonicalFilePath();
		const auto key = canonical.isEmpty() ? device : canonical;
		if(seen.contains(key)) {
			continue;
		}
		seen.insert(key);

		Drive drive;
		drive.path = volume.rootPath().toStdString();
		drive.free = static_cast<uint64_t>(volume.bytesFree());
		drive.total = static_cast<uint64_t>(volume.bytesTotal());
		drive.removable = isRemovable(device);
		result.push_back(std::move(drive));
	}
	std::stable_sort(result.begin(), result.end(), [](const Drive& a, const Drive& b) {
		return Util::stricmp(a.path, b.path) < 0;
	});
	return result;
}

string compilerName() {
#if defined(__clang__)
	return string("Clang ") + __clang_version__;
#elif defined(__GNUC__)
	return string("GCC ") + __VERSION__;
#else
	return "Unknown";
#endif
}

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

/** Seconds since the system started, from /proc/uptime; -1 when it can't be read. */
double systemSeconds() {
	const auto text = firstLine(QStringLiteral("/proc/uptime"));
	return text.empty() ? -1 : std::atof(text.c_str());
}

string clientUptime() {
	// The 22nd field of /proc/self/stat is the start of the process in clock ticks after the system started; the
	// name (field 2) can hold spaces and brackets, so the fields are counted from the last bracket.
	const auto stat = readFile(QStringLiteral("/proc/self/stat"), 8192);
	const auto close = stat.lastIndexOf(')');
	const auto ticks = sysconf(_SC_CLK_TCK);
	const auto now = systemSeconds();
	if(close < 0 || ticks <= 0 || now < 0) {
		return "Unknown";
	}
	const auto fields = stat.mid(close + 1).trimmed().split(' ');
	// state is field 3, so starttime (field 22) is the 20th after the bracket
	if(fields.size() < 20) {
		return "Unknown";
	}
	const auto started = fields[19].toDouble() / static_cast<double>(ticks);
	return formatDuration(static_cast<uint64_t>(std::max(0.0, now - started)));
}

void addClient(Values& v) {
	v.set("app", FULL_APPNAME);
	v.set("version", versionString);
	v.set("version.full", versionString);
	v.set("build", versionBuild);
	v.set("compiler", compilerName());
	v.set("built", builtTime());
	v.set("uptime.client", clientUptime());
	const auto system = systemSeconds();
	v.set("uptime.system", system >= 0 ? formatDuration(static_cast<uint64_t>(system)) : string("Unknown"));
}

void addSystem(Values& v) {
	v.set("os", linuxVersion());
	const auto cpu = cpuInfo();
	v.set("cpu", cpu.name);
	v.set("clock", cpu.clock);
	v.set("cores", cpu.cores ? std::to_string(cpu.cores) : "Unknown");
	v.set("threads", std::to_string(cpu.threads));

	uint64_t total = 0, available = 0;
	bool haveAvailable = false;
	for(const auto& line: readFile(QStringLiteral("/proc/meminfo")).split('\n')) {
		const auto colon = line.indexOf(':');
		if(colon < 0) {
			continue;
		}
		const auto key = line.left(colon);
		const auto kib = static_cast<uint64_t>(line.mid(colon + 1).trimmed().split(' ').value(0).toULongLong());
		if(key == "MemTotal") {
			total = kib * 1024;
		} else if(key == "MemAvailable") {
			available = kib * 1024;
			haveAvailable = true;
		} else if(key == "MemFree" && !haveAvailable) {
			available = kib * 1024;
		}
	}
	if(total) {
		v.set("ram.free", bytes(available));
		v.set("ram.total", bytes(total));
		v.set("ram.used", std::to_string(static_cast<unsigned>((total - std::min(total, available)) * 100 / total)));
		v.set("ram.usedbytes", bytes(total - std::min(total, available)));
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
	for(const auto& gpu: gpuInfo()) {
		auto& row = v.addRow("gpu");
		row["name"] = gpu.name;
		row["vram"] = gpu.memory;
	}
}

void addStorage(Values& v) {
	const auto drives = localDrives();
	uint64_t storageFree = 0, storageTotal = 0, listedFree = 0, listedTotal = 0, listed = 0;
	v.declareGroup("drive");
	for(const auto& drive: drives) {
		if(!drive.removable) {
			storageFree += drive.free;
			storageTotal += drive.total;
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

void addLibraries(Values& v) {
	v.set("lib.zlib", tidy(zlibVersion()));
	v.set("lib.bzip2", tidy(BZ2_bzlibVersion()));
	v.set("lib.openssl", string(OPENSSL_FULL_VERSION_STR) + " - " + OPENSSL_RELEASE_DATE);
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
	v.set("nmdc.lock", tidy(ProtocolFeatures::nmdcLock()));
	v.set("nmdc.pk", tidy(ProtocolFeatures::nmdcPk()));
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
