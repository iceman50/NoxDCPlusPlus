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

// Icon packages (win32/util/IconManager): .dcico ZIP files with an info.xml and multi-resolution ICO files, found in the
// program's IconPacks folder and the user's. The ICON_PACK setting chooses one; an empty value picks Dark.dcico only for a
// dark appearance, and "@embedded" the icons in the program. A package is extracted once, with limits on its size and
// paths (dcpp::PackageCache), and its icons are read from there; an icon it doesn't have comes from the program.

#pragma once

#include <QIcon>
#include <QList>
#include <QString>
#include <QStringList>

#include <memory>

namespace nox {

class IconPacks {
public:
	/** The ICON_PACK value for the icons in the program. */
	static const char* embedded() { return "@embedded"; }

	struct Package {
		QString name;
		QString version;
		QString scheme;
		QString path;
		int iconCount = 0;
	};

	/** Tell the icons whether the interface is dark (the automatic package follows it). */
	static void setDarkMode(bool dark);
	/** The setting or the packages changed: what is made from now on comes from the package the setting names. */
	static void reload();
	/** Counts the changes of what icons come from: a cache of icons made from the package starts again when it changes. */
	static int generation();

	/** An icon of the package in use, by its file name in the package ("User.ico", "Flags/US.ico"; any case); a null icon
	 * when no package is used or it doesn't have that icon. */
	static QIcon icon(const QString& fileName);
	/** The images of an .ico file (or a resource) as one icon, each size on its own; null when it can't be read. */
	static QIcon fromFile(const QString& path);

	/** The packages found, by name (the extracted copies of packages that are gone are cleaned away first). */
	static QList<Package> packages();
	/** Read the package at a path; false, with the reason, when it isn't a package. */
	static bool inspect(const QString& path, Package& package, QString* error = nullptr);
	/** The package an ICON_PACK value uses with the appearance now: its path, empty for the program's icons. */
	static QString resolvePackage(const QString& setting);
	/** The user's folder for packages (made when it isn't there). */
	static QString directory();
	/** The icons a package can replace: the file names of the program's own. */
	static QStringList iconFiles();

	/** The icons of one package, without switching the program to it. The program's icon stands in for one the package
	 * doesn't have. */
	class Preview {
	public:
		/** `package` is a package path, or empty (or "@embedded") for the program's icons. */
		explicit Preview(const QString& package);
		~Preview();

		QIcon load(const QString& fileName) const;
		/** Whether the package could be read; the program's icons are shown otherwise. */
		bool isPackage() const;

	private:
		struct Data;
		std::unique_ptr<Data> d;
	};
};

}
