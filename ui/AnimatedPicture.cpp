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

#include "AnimatedPicture.h"

#include "theme/PictureReader.h"

#include <algorithm>

#include <QElapsedTimer>

namespace nox {

namespace {

/** The pixels of a frame before it is made smaller: each one is decoded, some of them twenty times a second. */
constexpr qint64 maxPixels = 1024 * 1024;
/** What Qt may take for a frame, in megabytes. */
constexpr int maxMegabytes = 8;

/** The time a frame says it is shown, as browsers take it: next to nothing means that the maker did not care. */
int delayOf(const QImageReader& reader) {
	const int wanted = reader.nextImageDelay();
	return wanted < 20 ? 100 : std::min(wanted, 60 * 1000);
}

std::unique_ptr<QImageReader> open(const QString& path) {
	auto reader = std::make_unique<QImageReader>(path);
	const auto format = reader->format();
	if((format != "gif" && format != "webp") || !reader->supportsAnimation()) {
		return nullptr;
	}
	const auto size = reader->size();
	if(!size.isValid() || size.isEmpty() || static_cast<qint64>(size.width()) * size.height() > maxPixels) {
		return nullptr;
	}
	return reader;
}

}

bool AnimatedPicture::isAnimated(const QString& path) {
	const AllocationLimit limit(maxMegabytes);
	const auto reader = open(path);
	return reader && !reader->read().isNull() && !reader->read().isNull();
}

AnimatedPicture::AnimatedPicture(const QString& path, const QSize& size, QObject* parent) : QObject(parent), path(path), size(size) {
	timer.setSingleShot(true);
	connect(&timer, &QTimer::timeout, this, &AnimatedPicture::advance);
}

void AnimatedPicture::painted() {
	if(finished || timer.isActive()) {
		return;
	}
	if(!reader && read().isNull()) {
		// (The first frame is the picture that is there already.)
		finished = true;
		return;
	}
	timer.start(delay);
}

QImage AnimatedPicture::read() {
	const AllocationLimit limit(maxMegabytes);
	if(!reader) {
		reader = open(path);
	}
	if(!reader) {
		return QImage();
	}
	const auto frame = reader->read();
	delay = delayOf(*reader);
	return frame;
}

void AnimatedPicture::advance() {
	QElapsedTimer clock;
	clock.start();
	auto frame = read();
	if(frame.isNull()) {
		// The end: from the start again, as often as the file says (less than 0 is always).
		const int repeats = reader ? reader->loopCount() : 0;
		reader.reset();
		if(repeats >= 0 && ++rounds > repeats) {
			finished = true;
			return;
		}
		frame = read();
		if(frame.isNull()) {
			finished = true;
			reader.reset();
			return;
		}
	}
	frame = frame.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32_Premultiplied);
	// No more than a fourth of the time of the window goes into one picture.
	delay = std::max(delay, static_cast<int>(3 * clock.elapsed()));
	Q_EMIT frameReady(frame);
}

} // namespace nox
