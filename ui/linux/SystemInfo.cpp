/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "SystemInfo.h"

#include "Convert.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QStorageInfo>
#include <QSysInfo>

#include <dlfcn.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <thread>

#include <dcpp/util/Util.h>

namespace nox {

namespace SystemInfo {

using namespace dcpp;
using std::string;
using std::vector;

namespace {

string bytes(uint64_t value) { return Util::formatBytes(static_cast<int64_t>(value)); }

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

unsigned parseHex(const string& text) {
	return static_cast<unsigned>(std::strtoul(text.c_str(), nullptr, 16));
}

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

/** What follows the name in /proc/self/stat, which starts with the third field. The name (the second one) can hold spaces and brackets,
so the fields are counted from the last bracket. */
QList<QByteArray> processFields() {
	const auto stat = readFile(QStringLiteral("/proc/self/stat"), 8192);
	const auto close = stat.lastIndexOf(')');
	return close < 0 ? QList<QByteArray>() : stat.mid(close + 1).trimmed().split(' ');
}

/** A number of /proc/self/status, in its own unit (kB for memory); less than 0 when it is not there. */
qint64 statusNumber(const QString& text, const QString& key) {
	const auto match = QRegularExpression(QLatin1Char('^') + key + QStringLiteral(":\\s+(\\d+)"), QRegularExpression::MultilineOption).match(text);
	return match.hasMatch() ? match.captured(1).toLongLong() : -1;
}

/** One in kB, as text; "Unavailable" when it is not there. */
QString kilobytesOf(const QString& text, const QString& key) {
	const auto value = statusNumber(text, key);
	return value >= 0 ? qs(Util::formatBytes(value * 1024)) : QStringLiteral("Unavailable");
}

/** What is used of DXCore, the library with which WSL lists the graphics adapters of Windows. Its objects start with a pointer to a
table of functions, which are here in the order of Microsoft's dxcore_interface.h up to the last one that is called. These are no
classes with virtual functions on purpose: the compiler sees that nothing here implements them, and takes the calls out. */
namespace dxcore {

struct Guid {
	uint32_t a;
	uint16_t b, c;
	uint8_t d[8];
};

constexpr Guid factoryId = { 0x78ee5945, 0xc36e, 0x4b13, { 0xa6, 0x69, 0x00, 0x5d, 0xd1, 0x1c, 0x0f, 0x06 } };
constexpr Guid listId = { 0x526c7776, 0x40e9, 0x459b, { 0xb7, 0x11, 0xf3, 0x2a, 0xd7, 0x6d, 0xfc, 0x28 } };
constexpr Guid adapterId = { 0xf0db4c7f, 0xfe5a, 0x42a2, { 0xbd, 0x62, 0xf2, 0xa6, 0xcf, 0x6f, 0xc8, 0x3e } };
constexpr Guid d3d12Graphics = { 0x0c9ece4d, 0x2f6e, 0x4f01, { 0x8c, 0x96, 0xe8, 0x9e, 0x33, 0x1b, 0x47, 0xb1 } };
constexpr Guid d3d11Graphics = { 0x8c47866b, 0x7583, 0x450d, { 0xf0, 0xf0, 0x6b, 0xad, 0xa8, 0x95, 0xaf, 0x4b } };

enum Property : uint32_t { DRIVER_DESCRIPTION = 2, DEDICATED_MEMORY = 7, IS_HARDWARE = 11 };

struct Adapter {
	struct Table {
		int32_t (*queryInterface)(Adapter*, const Guid& id, void** object);
		uint32_t (*addRef)(Adapter*);
		uint32_t (*release)(Adapter*);
		bool (*isValid)(Adapter*);
		bool (*isAttributeSupported)(Adapter*, const Guid& attribute);
		bool (*isPropertySupported)(Adapter*, uint32_t property);
		int32_t (*getProperty)(Adapter*, uint32_t property, size_t size, void* data);
		int32_t (*getPropertySize)(Adapter*, uint32_t property, size_t* size);
	};
	const Table* table;
};

struct AdapterList {
	struct Table {
		int32_t (*queryInterface)(AdapterList*, const Guid& id, void** object);
		uint32_t (*addRef)(AdapterList*);
		uint32_t (*release)(AdapterList*);
		int32_t (*getAdapter)(AdapterList*, uint32_t index, const Guid& id, void** adapter);
		uint32_t (*getAdapterCount)(AdapterList*);
	};
	const Table* table;
};

struct Factory {
	struct Table {
		int32_t (*queryInterface)(Factory*, const Guid& id, void** object);
		uint32_t (*addRef)(Factory*);
		uint32_t (*release)(Factory*);
		int32_t (*createAdapterList)(Factory*, uint32_t count, const Guid* attributes, const Guid& id, void** list);
	};
	const Table* table;
};

typedef int32_t (*CreateFactory)(const Guid& id, void** factory);

/** The function that everything starts with; null when this is not WSL, or its graphics support is off. */
CreateFactory createFactory() {
	// The device is looked at first: the library is of no use without it. WSL puts the library there itself; whether the loader
	// finds it by its name depends on a setting (ldconfig in wsl.conf). It stays loaded, as Qt may use it for drawing too.
	static const auto create = []() -> CreateFactory {
		if(::access("/dev/dxg", F_OK) != 0) {
			return nullptr;
		}
		const auto library = ::dlopen("/usr/lib/wsl/lib/libdxcore.so", RTLD_NOW | RTLD_LOCAL);
		const auto address = library ? ::dlsym(library, "DXCoreCreateAdapterFactory") : nullptr;
		CreateFactory function = nullptr;
		static_assert(sizeof(function) == sizeof(address), "The size of a pointer to a function");
		std::memcpy(&function, &address, sizeof(function));
		return function;
	}();
	return create;
}

Gpu describe(Adapter* adapter) {
	Gpu gpu;
	size_t size = 0;
	if(adapter->table->getPropertySize(adapter, DRIVER_DESCRIPTION, &size) >= 0 && size > 0 && size <= 4096) {
		string text(size, '\0');
		if(adapter->table->getProperty(adapter, DRIVER_DESCRIPTION, size, text.data()) >= 0) {
			gpu.name = tidy(text.c_str());
		}
	}
	uint64_t memory = 0;
	gpu.memory = adapter->table->getProperty(adapter, DEDICATED_MEMORY, sizeof(memory), &memory) >= 0 ? bytes(memory) : "Unknown";
	return gpu;
}

/** The adapters of Windows under WSL, by the names they have there. */
vector<Gpu> gpus() {
	vector<Gpu> result;
	const auto create = createFactory();
	Factory* factory = nullptr;
	if(!create || create(factoryId, reinterpret_cast<void**>(&factory)) < 0 || !factory) {
		return result;
	}
	// One with a driver that is too old for Direct3D 12 is only in the second list.
	for(const auto* attribute: { &d3d12Graphics, &d3d11Graphics }) {
		AdapterList* list = nullptr;
		if(factory->table->createAdapterList(factory, 1, attribute, listId, reinterpret_cast<void**>(&list)) < 0 || !list) {
			continue;
		}
		const auto count = std::min(list->table->getAdapterCount(list), 16u);
		for(uint32_t index = 0; index < count; ++index) {
			Adapter* adapter = nullptr;
			if(list->table->getAdapter(list, index, adapterId, reinterpret_cast<void**>(&adapter)) < 0 || !adapter) {
				continue;
			}
			// (Microsoft's own one draws with the processor: it is no adapter.)
			bool hardware = true;
			if(adapter->table->getProperty(adapter, IS_HARDWARE, sizeof(hardware), &hardware) < 0 || hardware) {
				auto gpu = describe(adapter);
				if(!gpu.name.empty()) {
					result.push_back(std::move(gpu));
				}
			}
			adapter->table->release(adapter);
		}
		list->table->release(list);
		if(!result.empty()) {
			break;
		}
	}
	factory->table->release(factory);
	return result;
}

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

// "Debian GNU/Linux 13 (trixie) 64-bit (kernel 6.6.87.2-microsoft-standard-WSL2)".
string name() {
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

Cpu cpu() {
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

vector<Gpu> gpus() {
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
	// Under WSL the adapters are no PCI devices of Linux: there is at most a card without a maker above (vgem).
	for(auto& gpu: dxcore::gpus()) {
		result.push_back(std::move(gpu));
	}
	return result;
}

Memory memory() {
	Memory memory;
	bool haveAvailable = false;
	for(const auto& line: readFile(QStringLiteral("/proc/meminfo")).split('\n')) {
		const auto colon = line.indexOf(':');
		if(colon < 0) {
			continue;
		}
		const auto key = line.left(colon);
		const auto kib = static_cast<uint64_t>(line.mid(colon + 1).trimmed().split(' ').value(0).toULongLong());
		if(key == "MemTotal") {
			memory.total = kib * 1024;
		} else if(key == "MemAvailable") {
			memory.available = kib * 1024;
			haveAvailable = true;
		} else if(key == "MemFree" && !haveAvailable) {
			memory.available = kib * 1024;
		}
	}
	return memory;
}

// Every local file system on a disk of this computer. Network and virtual file systems are left out (asking an
// unreachable one can freeze the window), and so are optical media, disk images (loop devices, snaps) and a
// file system that is mounted a second time.
vector<Drive> drives() {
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

/** Seconds since the system started, from /proc/uptime; -1 when it can't be read. */
double systemSeconds() {
	const auto text = firstLine(QStringLiteral("/proc/uptime"));
	return text.empty() ? -1 : std::atof(text.c_str());
}

double programSeconds() {
	// The 22nd field is the start of the process in clock ticks after the system started.
	const auto fields = processFields();
	const auto ticks = sysconf(_SC_CLK_TCK);
	const auto now = systemSeconds();
	if(fields.size() < 20 || ticks <= 0 || now < 0) {
		return -1;
	}
	return std::max(0.0, now - fields[19].toDouble() / static_cast<double>(ticks));
}

string compiler() {
#if defined(__clang__)
	return string("Clang ") + __clang_version__;
#elif defined(__GNUC__)
	return string("GCC ") + __VERSION__;
#else
	return "Unknown";
#endif
}

Usage usage() {
	Usage result;
	const auto status = QString::fromUtf8(readFile(QStringLiteral("/proc/self/status")));
	const auto number = [&status](const char* key) { return static_cast<uint64_t>(std::max<qint64>(0, statusNumber(status, QLatin1String(key)))); };
	result.memory = number("VmRSS") * 1024;
	result.peakMemory = number("VmHWM") * 1024;
	result.threads = static_cast<unsigned>(number("Threads"));
	const auto fields = processFields();
	const double ticks = static_cast<double>(::sysconf(_SC_CLK_TCK));
	if(fields.size() > 12 && ticks > 0) {
		result.cpuSeconds = (fields[11].toDouble() + fields[12].toDouble()) / ticks;
	}
	return result;
}

Lines aboutSystem() {
	return { { QStringLiteral("Linux"), QSysInfo::prettyProductName() + QStringLiteral(" (kernel ") + QSysInfo::kernelVersion() + QLatin1Char(')') } };
}

Lines aboutProcess() {
	Lines lines;
	const auto fields = processFields();
	const double ticks = static_cast<double>(::sysconf(_SC_CLK_TCK));
	auto cpu = QStringLiteral("Unavailable");
	if(fields.size() > 19 && ticks > 0) {
		cpu = QStringLiteral("%1 kernel, %2 user (h:mm:ss)")
			.arg(qs(Util::formatSeconds(static_cast<int64_t>(fields[12].toDouble() / ticks))))
			.arg(qs(Util::formatSeconds(static_cast<int64_t>(fields[11].toDouble() / ticks))));
	}
	lines.emplace_back(QStringLiteral("CPU time"), cpu);

	const auto status = QString::fromUtf8(readFile(QStringLiteral("/proc/self/status")));
	const auto threads = statusNumber(status, QStringLiteral("Threads"));
	lines.emplace_back(QStringLiteral("Threads"), threads > 0 ? QString::number(threads) : QStringLiteral("Unavailable"));
	const auto handles = QDir(QStringLiteral("/proc/self/fd")).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).size();
	lines.emplace_back(QStringLiteral("Open files and sockets"), handles > 0 ? QString::number(handles) : QStringLiteral("Unavailable"));
	lines.emplace_back(QStringLiteral("Resident memory (VmRSS)"), kilobytesOf(status, QStringLiteral("VmRSS")));
	lines.emplace_back(QStringLiteral("Peak resident memory (VmHWM)"), kilobytesOf(status, QStringLiteral("VmHWM")));
	lines.emplace_back(QStringLiteral("Virtual memory (VmSize)"), kilobytesOf(status, QStringLiteral("VmSize")));
	lines.emplace_back(QStringLiteral("Data segment (VmData)"), kilobytesOf(status, QStringLiteral("VmData")));
	return lines;
}

}

}
