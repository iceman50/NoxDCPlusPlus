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

#include "DataFolder.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace nox {

std::string dataFolder() {
	static const std::string found = [] {
		QStringList candidates;
		const auto asked = qEnvironmentVariable("NOX_DATA_DIR");
		if(!asked.isEmpty()) {
			candidates << asked;
		}
		candidates << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/noxdcpp")
			<< QStringLiteral("/usr/local/share/noxdcpp") << QStringLiteral("/usr/share/noxdcpp");
		for(const auto& candidate: candidates) {
			if(QFileInfo(candidate + QStringLiteral("/Themes")).isDir()) {
				auto path = QDir::cleanPath(QDir(candidate).absolutePath());
				return path.toStdString() + "/";
			}
		}
		return std::string();
	}();
	return found;
}

}
