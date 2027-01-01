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

#ifndef NOX_LINUX_UI_PICTURE_READER_H
#define NOX_LINUX_UI_PICTURE_READER_H

#include <QByteArray>
#include <QImage>
#include <QImageReader>
#include <QList>
#include <QString>

#include <algorithm>

namespace nox {

/** What a picture may take when it is decoded, in megabytes, as long as this lives. Only for the thread of the window: Qt has one limit for the
 * whole program. */
class AllocationLimit {
public:
	explicit AllocationLimit(int megabytes) : usual(QImageReader::allocationLimit()) { QImageReader::setAllocationLimit(megabytes); }
	~AllocationLimit() { QImageReader::setAllocationLimit(usual); }
	AllocationLimit(const AllocationLimit&) = delete;
	AllocationLimit& operator=(const AllocationLimit&) = delete;

private:
	const int usual;
};

/**
 * Reads the pictures of a file that can come from anybody, such as an icon of a package. A small file can say that it has 65,535 pictures, and one of a
 * few KiB can take gigabytes when it is decoded. Only for the thread of the window, as AllocationLimit is.
 */
class PictureReader {
public:
	/** @param megabytes What a picture may take when it is decoded. */
	PictureReader(const QString& path, int megabytes) : limit(megabytes), reader(path) {
		// Only what people have pictures in: where Qt is a part of the system, it knows many more formats, some of which name other files.
		static const QList<QByteArray> usual { "png", "jpeg", "jpg", "gif", "bmp", "ico", "webp", "tiff", "tif" };
		if(usual.contains(reader.format())) {
			// (An .ico file has a picture for each size and number of colors: two dozen of them at most.)
			pictures = std::clamp(reader.imageCount(), 1, 64);
		}
	}

	int count() const { return pictures; }
	/** A null image when it is damaged or too large. */
	QImage read(int index) {
		// (Not every format can go to a picture by its number, animated GIF for one; the first one is there without that.)
		const bool there = pictures == 1 || reader.jumpToImage(index) || (index == 0 && !started);
		started = true;
		return there ? reader.read() : QImage();
	}

	/** For the pictures of an .ico file, which have 256 x 256 pixels at most. */
	static constexpr int ICON = 1;

private:
	const AllocationLimit limit;
	QImageReader reader;
	int pictures = 0;
	bool started = false;
};

} // namespace nox

#endif // !defined(NOX_LINUX_UI_PICTURE_READER_H)
