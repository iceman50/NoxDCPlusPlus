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

#pragma once

#include <memory>

#include <QImage>
#include <QImageReader>
#include <QObject>
#include <QSize>
#include <QString>
#include <QTimer>

namespace nox {

/** The moving picture of a file (an animated GIF) that can come from anybody, one frame after the other. The next frame is read only after the
 * last one was painted: a picture that nobody sees takes no time, and one that takes long to read is shown more slowly. */
class AnimatedPicture : public QObject {
	Q_OBJECT

public:
	/** Whether the file has more than one frame, and is small enough to be played. */
	static bool isAnimated(const QString& path);

	/** @param size The size of the frames that are given out. */
	AnimatedPicture(const QString& path, const QSize& size, QObject* parent = nullptr);

	/** The current frame is on the screen: the next one comes when its time is over. */
	void painted();
	/** Whether the next frame is on its way. */
	bool isWaiting() const { return timer.isActive(); }

Q_SIGNALS:
	void frameReady(const QImage& frame);

private:
	void advance();
	/** The next frame; a null image at the end of the file, or when it is damaged. */
	QImage read();

	const QString path;
	const QSize size;
	std::unique_ptr<QImageReader> reader;
	QTimer timer;
	/** For how many milliseconds the current frame is shown. */
	int delay = 0;
	int rounds = 0;
	bool finished = false;
};

} // namespace nox
