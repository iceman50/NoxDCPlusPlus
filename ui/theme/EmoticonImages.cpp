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
#include "EmoticonImages.h"

#include "Convert.h"
#include "PictureReader.h"

#include <QGuiApplication>
#include <QHash>
#include <QScreen>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <dcpp/core/io/File.h>
#include <dcpp/message/EmoticonManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

using namespace dcpp;

namespace {

/** The color depths of the pictures in an .ico file, in the order of its directory. */
std::vector<unsigned> readIconBitDepths(const std::string& path) {
	try {
		const auto data = File(path, File::READ, File::OPEN).read();
		const auto byte = [&data](size_t offset) { return static_cast<unsigned char>(data[offset]); };
		if(data.size() < 6 || byte(0) != 0 || byte(1) != 0 || byte(2) != 1 || byte(3) != 0) {
			return {};
		}
		const auto read16 = [&byte](size_t offset) { return static_cast<unsigned>(byte(offset)) | (static_cast<unsigned>(byte(offset + 1)) << 8); };
		const auto count = read16(4);
		if(!count || count > (data.size() - 6) / 16) {
			return {};
		}
		std::vector<unsigned> depths;
		depths.reserve(count);
		for(size_t index = 0; index < count; ++index) {
			const auto depth = read16(6 + index * 16 + 6);
			depths.push_back(depth ? depth : 32);
		}
		return depths;
	} catch(const Exception&) {
		return {};
	}
}

/** The picture of a file that is nearest to what is asked for: for an .ico file the frame closest in height, then in color
 * depth (never one of fewer than 16 bits when another exists), else the only picture. */
QImage bestFrame(const QString& path, int targetHeight, int preferredDepth, bool selectBest) {
	// (What scaled() takes at most needs 64 MB.)
	PictureReader reader(path, selectBest ? PictureReader::ICON : 64);
	const int count = selectBest ? reader.count() : std::min(reader.count(), 1);
	const auto depths = selectBest ? readIconBitDepths(ss(path)) : std::vector<unsigned>();
	QImage best;
	uint64_t bestScore = UINT64_MAX;
	for(int index = 0; index < count; ++index) {
		const auto candidate = reader.read(index);
		if(candidate.isNull() || !candidate.width() || !candidate.height()) {
			continue;
		}
		const auto height = static_cast<unsigned>(candidate.height());
		const auto target = static_cast<unsigned>(targetHeight);
		const auto sizeDistance = height > target ? height - target : target - height;
		const auto depth = static_cast<size_t>(index) < depths.size() ? depths[static_cast<size_t>(index)] : static_cast<unsigned>(preferredDepth);
		const auto preferred = static_cast<unsigned>(preferredDepth);
		const auto depthDistance = depth > preferred ? depth - preferred : preferred - depth;
		const uint64_t score = (depth < 16 ? (uint64_t{1} << 56) : 0) + (static_cast<uint64_t>(depthDistance) << 32) +
			(depth < preferred ? (uint64_t{1} << 31) : 0) + static_cast<uint64_t>(sizeDistance) * 2 + (height < target ? 1 : 0);
		// On ties the later frame wins, as the older Windows program has it: higher depth, then downscaling over upscaling.
		if(score <= bestScore) {
			best = candidate;
			bestScore = score;
		}
	}
	return best;
}

/** `image` scaled to `targetHeight` pixels high; no wider than `maxWidth` (four times the height when 0); not bigger than it
 * is unless `allowUpscale`. A picture too large to be worth decoding is refused. */
QImage scaled(const QImage& image, int targetHeight, int maxWidth, bool allowUpscale) {
	if(image.isNull() || image.width() > 4096 || image.height() > 4096 || static_cast<int64_t>(image.width()) * image.height() > 16LL * 1024 * 1024) {
		return QImage();
	}
	int height = std::max(1, allowUpscale ? targetHeight : std::min(targetHeight, image.height()));
	const int64_t scaledWidth = (static_cast<int64_t>(image.width()) * height + image.height() / 2) / image.height();
	const int64_t widthLimit = maxWidth > 0 ? maxWidth : static_cast<int64_t>(height) * 4;
	int width;
	if(scaledWidth > widthLimit) {
		width = static_cast<int>(std::max<int64_t>(1, widthLimit));
		height = static_cast<int>(std::max<int64_t>(1, (static_cast<int64_t>(image.height()) * width + image.width() / 2) / image.width()));
	} else {
		width = static_cast<int>(std::max<int64_t>(1, scaledWidth));
	}
	return image.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);
}

/** Enough physical pixels for the screen, with the image kept at the logical size, so that a bitmap is not upscaled on a
 * screen that has more pixels. */
int rasterPixels(int logicalPixels) {
	const auto* screen = QGuiApplication::primaryScreen();
	const double ratio = screen ? screen->devicePixelRatio() : 1.0;
	return std::clamp(static_cast<int>(std::lround(logicalPixels * ratio)), logicalPixels, logicalPixels * 4);
}

}

QImage emoticonImage(const std::string& name, int size, int bitDepth) {
	const auto path = EmoticonManager::getIconPath(name);
	if(path.empty()) {
		return QImage();
	}
	size = std::clamp(size, 20, 32);
	const int raster = rasterPixels(size);
	if(bitDepth != 24 && bitDepth != 32) {
		bitDepth = 16;
	}
	static QHash<QString, QImage> cache;
	static uint64_t cacheRevision = 0;
	const auto revision = EmoticonManager::getRevision();
	if(cacheRevision != revision) {
		cache.clear();
		cacheRevision = revision;
	}
	const auto key = qs(path) + QLatin1Char(':') + QString::number(size) + QLatin1Char(':') + QString::number(raster) + QLatin1Char(':') +
		QString::number(bitDepth);
	const auto found = cache.constFind(key);
	if(found != cache.constEnd()) {
		return found.value();
	}
	const auto isIcon = Text::toLower(Util::getFileExt(path)) == ".ico";
	// (A file without a usable picture is remembered as well: a chat asks for it each time.)
	const auto image = scaled(bestFrame(qs(path), raster, bitDepth, isIcon), raster, 0, true);
	if(cache.size() >= 128) {
		cache.erase(cache.begin());
	}
	cache.insert(key, image);
	return image;
}

QImage emoticonFileImage(const std::string& path, int maxPixels) {
	constexpr int64_t maxEncodedBytes = 8LL * 1024 * 1024;
	const auto fileSize = File::getSize(path);
	if(fileSize <= 0 || fileSize > maxEncodedBytes) {
		return QImage();
	}
	maxPixels = std::clamp(maxPixels, 32, 256);
	const auto isIcon = Text::toLower(Util::getFileExt(path)) == ".ico";
	return scaled(bestFrame(qs(path), maxPixels, 32, isIcon), maxPixels, maxPixels, false);
}

}
