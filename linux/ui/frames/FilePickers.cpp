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

#include "FilePickers.h"

#include "Convert.h"
#include "Paths.h"

#include <QDir>

#include <dcpp/core/io/File.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace filepickers {

namespace {

QStringList& recent() {
	static QStringList list;
	return list;
}

} // namespace

const QStringList& lastDirs() {
	return recent();
}

void addLastDir(const QString& chosen) {
	const auto folder = systemPath(chosen);
	auto& list = recent();
	list.removeAll(folder);
	while(list.size() >= 10) {
		list.removeFirst();
	}
	list.append(folder);
	if(!folder.isEmpty()) {
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::LAST_DOWNLOAD_TO_FOLDER, ss(folder));
	}
}

QString downloadFolder() {
	auto folder = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::DOWNLOAD_DIRECTORY);
	if(folder.empty()) {
		folder = dcpp::Util::getPath(dcpp::Util::PATH_DOWNLOADS);
	}
	return systemFolder(qs(folder));
}

QString downloadToFolder() {
	auto folder = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::LAST_DOWNLOAD_TO_FOLDER);
	if(folder.empty() || !dcpp::File::isDirectory(folder)) {
		return downloadFolder();
	}
	return systemFolder(qs(folder));
}

} // namespace filepickers

} // namespace nox
