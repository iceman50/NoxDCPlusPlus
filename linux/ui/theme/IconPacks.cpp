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
#include "IconPacks.h"

#include "Convert.h"
#include "DataFolder.h"
#include "PictureReader.h"

#include <QDir>
#include <QHash>
#include <QPixmap>

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include <dcpp/core/io/File.h>
#include <dcpp/core/io/compress/PackageCache.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/StringTokenizer.h>
#include <dcpp/util/text/Text.h>

namespace nox {

using namespace dcpp;

namespace {

constexpr int64_t maxArchiveSize = 32 * 1024 * 1024;
constexpr size_t maxIconFileSize = 4 * 1024 * 1024;
constexpr size_t maxManifestSize = 256 * 1024;
constexpr size_t maxPackageIcons = 512;
constexpr size_t maxMetadataLength = 128;
constexpr size_t maxArchivePathLength = 512;
/** Limits on what a package may extract to: room for every icon, and a few times what the bundled packages hold. */
constexpr size_t maxArchiveEntries = 1024;
constexpr uint64_t maxExtractedSize = 128 * 1024 * 1024;
constexpr const char* darkPackFile = "Dark.dcico";

struct State {
	bool darkMode = false;
	bool resolved = false;
	int generation = 0;
	std::string activePack;
	/** Where the active package is extracted. */
	std::string activeFolder;
	std::unordered_map<std::string, std::string> entries;
	QHash<QString, QIcon> icons;
};

State& state() {
	static State value;
	return value;
}

bool safeRelativePath(std::string path) {
	if(path.empty() || path.front() == '/' || path.front() == '\\' || path.find(':') != std::string::npos) {
		return false;
	}
	std::replace(path.begin(), path.end(), '\\', '/');
	StringTokenizer<std::string> parts(path, '/');
	for(const auto& part: parts.getTokens()) {
		if(part.empty() || part == "." || part == "..") {
			return false;
		}
	}
	return true;
}

std::string packDirectory(const std::string& base) {
	return base + "IconPacks" PATH_SEPARATOR_STR;
}

std::string shippedDirectory() {
	const auto folder = dataFolder();
	return folder.empty() ? std::string() : packDirectory(folder);
}

std::string userDirectory() {
	return packDirectory(Util::getPath(Util::PATH_USER_CONFIG));
}

/** A manifest path (with / or \) as a path below an extracted package's folder. */
std::string nativePath(std::string path) {
	std::replace(path.begin(), path.end(), '/', PATH_SEPARATOR);
	std::replace(path.begin(), path.end(), '\\', PATH_SEPARATOR);
	return path;
}

struct Manifest {
	IconPacks::Package package;
	std::string folder;
};

/** Read a package's manifest, from its extracted copy (a package is extracted the first time it is read). Throws. */
Manifest readManifest(const std::string& path, std::unordered_map<std::string, std::string>* entries) {
	if(Text::toLower(Util::getFileExt(path)) != ".dcico") {
		throw Exception("Invalid icon package extension");
	}
	const auto archiveSize = File::getSize(path);
	if(archiveSize <= 0 || archiveSize > maxArchiveSize) {
		throw Exception("Invalid icon package size");
	}

	const auto directory = PackageCache::extract(path, "IconPacks", { maxArchiveEntries, maxIconFileSize, maxExtractedSize });
	const auto manifest = directory + "info.xml";
	const auto manifestSize = File::getSize(manifest);
	if(manifestSize <= 0 || manifestSize > static_cast<int64_t>(maxManifestSize)) {
		throw Exception("Invalid icon package");
	}
	SimpleXML xml;
	xml.fromXML(File(manifest, File::READ, File::OPEN).read());
	if(!xml.findChild("dcico")) {
		throw Exception("Invalid icon package");
	}
	xml.stepIn();
	if(!xml.findChild("Name") || xml.getChildData().empty() || xml.getChildData().size() > maxMetadataLength) {
		throw Exception("Invalid icon package");
	}
	const auto name = xml.getChildData();
	xml.resetCurrentChild();
	if(!xml.findChild("Version") || xml.getChildData().size() > maxMetadataLength || Util::toDouble(xml.getChildData()) <= 0) {
		throw Exception("Invalid icon package");
	}
	const auto version = xml.getChildData();
	xml.resetCurrentChild();
	std::string scheme = "any";
	if(xml.findChild("Scheme") && !xml.getChildData().empty()) {
		if(xml.getChildData().size() > maxMetadataLength) {
			throw Exception("Invalid icon package");
		}
		scheme = Text::toLower(xml.getChildData());
	}
	xml.resetCurrentChild();
	if(!xml.findChild("Icons")) {
		throw Exception("Invalid icon package");
	}
	xml.stepIn();

	std::unordered_set<std::string> names;
	size_t iconCount = 0;
	while(xml.findChild("Icon")) {
		auto nameValue = xml.getChildAttrib("Name");
		auto fileValue = xml.getChildAttrib("File");
		if(nameValue.empty() || nameValue.size() > maxMetadataLength || fileValue.size() > maxArchivePathLength ||
			!safeRelativePath(fileValue) || Text::toLower(Util::getFileExt(fileValue)) != ".ico")
		{
			continue;
		}
		const auto normalizedName = Text::toLower(nameValue);
		if(!names.insert(normalizedName).second) {
			throw Exception("Duplicate icon package entry");
		}
		if(++iconCount > maxPackageIcons) {
			throw Exception("Too many icon package entries");
		}
		if(entries) {
			(*entries)[normalizedName] = fileValue;
		}
	}
	if(!iconCount) {
		throw Exception("Icon package contains no usable icons");
	}
	Manifest result;
	result.package.name = qs(name);
	result.package.version = qs(version);
	result.package.scheme = qs(scheme);
	result.package.path = qs(path);
	result.package.iconCount = static_cast<int>(iconCount);
	result.folder = directory;
	return result;
}

std::vector<IconPacks::Package> discoverPackages() {
	std::vector<IconPacks::Package> packages;
	auto loadDirectory = [&packages](const std::string& directory) {
		if(directory.empty()) {
			return;
		}
		for(const auto& path: File::findFiles(directory, "*.dcico")) {
			try {
				auto package = readManifest(path, nullptr).package;
				auto existing = std::find_if(packages.begin(), packages.end(), [&path](const IconPacks::Package& item) {
					return Util::stricmp(Util::getFileName(ss(item.path)), Util::getFileName(path)) == 0;
				});
				if(existing == packages.end()) {
					packages.push_back(std::move(package));
				} else {
					*existing = std::move(package);
				}
			} catch(const Exception&) {
			}
		}
	};

	const auto shipped = shippedDirectory();
	const auto user = userDirectory();
	File::ensureDirectory(user);
	loadDirectory(shipped);
	if(Util::stricmp(shipped, user) != 0) {
		loadDirectory(user);
	}
	std::sort(packages.begin(), packages.end(), [](const IconPacks::Package& lhs, const IconPacks::Package& rhs) {
		const auto nameOrder = Util::stricmp(ss(lhs.name), ss(rhs.name));
		return nameOrder == 0 ? Util::stricmp(ss(lhs.path), ss(rhs.path)) < 0 : nameOrder < 0;
	});
	return packages;
}

std::string resolvePack(const std::string& configured, bool darkMode) {
	if(configured == IconPacks::embedded()) {
		return std::string();
	}
	if(!configured.empty() && File::getSize(configured) > 0) {
		return configured;
	}
	const std::string wanted = configured.empty() ? (darkMode ? darkPackFile : "") : Util::getFileName(configured);
	if(wanted.empty()) {
		return std::string();
	}
	// As discoverPackages finds it, a valid copy in the user's folder before the bundled one, but without reading (and so
	// extracting) every other package.
	for(const auto& directory: { userDirectory(), shippedDirectory() }) {
		if(directory.empty()) {
			continue;
		}
		const auto path = directory + wanted;
		if(File::getSize(path) <= 0) {
			continue;
		}
		try {
			readManifest(path, nullptr);
			return path;
		} catch(const Exception&) {
		}
	}
	return std::string();
}

void resolveActivePack(State& current) {
	if(current.resolved) {
		return;
	}
	current.resolved = true;
	current.activePack = resolvePack(SettingsManager::getInstance()->get(SettingsManager::ICON_PACK), current.darkMode);
	current.entries.clear();
	current.activeFolder.clear();
	if(current.activePack.empty()) {
		return;
	}
	try {
		current.activeFolder = readManifest(current.activePack, &current.entries).folder;
	} catch(const Exception&) {
		current.activePack.clear();
		current.activeFolder.clear();
		current.entries.clear();
	}
}

void clearState(State& current) {
	current.icons.clear();
	current.entries.clear();
	current.activePack.clear();
	current.activeFolder.clear();
	current.resolved = false;
	++current.generation;
}

QIcon packIcon(const std::string& folder, const std::string& entry) {
	return IconPacks::fromFile(qs(folder + nativePath(entry)));
}

}

void IconPacks::setDarkMode(bool dark) {
	auto& current = state();
	if(current.darkMode != dark) {
		current.darkMode = dark;
		clearState(current);
	}
}

void IconPacks::reload() {
	clearState(state());
}

int IconPacks::generation() {
	return state().generation;
}

QIcon IconPacks::fromFile(const QString& path) {
	// An .ico file holds the icon in several sizes; the icon takes each of them as a size of its own. (All of a real one together have half as many
	// pixels as this allows.)
	QIcon icon;
	PictureReader reader(path, PictureReader::ICON);
	qint64 room = 4 * 256 * 256;
	for(int i = 0; i < reader.count(); ++i) {
		const auto image = reader.read(i);
		const auto pixels = static_cast<qint64>(image.width()) * image.height();
		if(!image.isNull() && pixels <= room) {
			icon.addPixmap(QPixmap::fromImage(image));
			room -= pixels;
		}
	}
	return icon;
}

QIcon IconPacks::icon(const QString& fileName) {
	// Before the settings exist (the start of the program) nothing is looked up, and nothing is remembered.
	if(!SettingsManager::getInstance()) {
		return QIcon();
	}
	auto& current = state();
	const auto key = fileName.toLower();
	const auto found = current.icons.constFind(key);
	if(found != current.icons.constEnd()) {
		return found.value();
	}
	resolveActivePack(current);
	QIcon result;
	if(!current.activePack.empty()) {
		const auto entry = current.entries.find(ss(key));
		if(entry != current.entries.end()) {
			result = packIcon(current.activeFolder, entry->second);
		}
	}
	current.icons.insert(key, result);
	return result;
}

QList<IconPacks::Package> IconPacks::packages() {
	// Packages removed or replaced since they were last listed leave their extracted copies.
	PackageCache::clean("IconPacks");
	QList<Package> list;
	for(const auto& package: discoverPackages()) {
		list.push_back(package);
	}
	return list;
}

bool IconPacks::inspect(const QString& path, Package& package, QString* error) {
	try {
		package = readManifest(ss(path), nullptr).package;
		return true;
	} catch(const Exception& e) {
		if(error) {
			*error = qs(e.getError());
		}
		return false;
	}
}

QString IconPacks::resolvePackage(const QString& setting) {
	return qs(resolvePack(ss(setting), state().darkMode));
}

QString IconPacks::directory() {
	const auto folder = userDirectory();
	File::ensureDirectory(folder);
	return qs(folder);
}

QStringList IconPacks::iconFiles() {
	return QDir(QStringLiteral(":/ico")).entryList(QStringList(QStringLiteral("*.ico")), QDir::Files, QDir::Name | QDir::IgnoreCase);
}

struct IconPacks::Preview::Data {
	bool package = false;
	std::string folder;
	std::unordered_map<std::string, std::string> entries;
};

IconPacks::Preview::Preview(const QString& package) : d(std::make_unique<Data>()) {
	if(package.isEmpty() || package == QLatin1String(embedded())) {
		return;
	}
	try {
		d->folder = readManifest(ss(package), &d->entries).folder;
		d->package = true;
	} catch(const Exception&) {
		d->entries.clear();
		d->folder.clear();
	}
}

IconPacks::Preview::~Preview() = default;

bool IconPacks::Preview::isPackage() const {
	return d->package;
}

QIcon IconPacks::Preview::load(const QString& fileName) const {
	if(d->package) {
		const auto entry = d->entries.find(ss(fileName.toLower()));
		if(entry != d->entries.end()) {
			const auto icon = packIcon(d->folder, entry->second);
			if(!icon.isNull()) {
				return icon;
			}
		}
	}
	return fromFile(QStringLiteral(":/ico/") + fileName);
}

}
