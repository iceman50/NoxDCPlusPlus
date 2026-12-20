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

// The pictures of the emoticons of the package in use (win32/Emoticons): the file the package names for an emoticon, the
// frame of an .ico that suits the size and the color depth asked for, scaled to the height of a line of chat.

#pragma once

#include <QImage>

#include <string>

namespace nox {

/** The picture of an emoticon of the package in use for a display size of `size` pixels (20 to 32) and a preferred color
 * depth (16, 24 or 32 bits), made for the screen's pixel ratio. A null image when the package has no such emoticon or its
 * file can't be read. */
QImage emoticonImage(const std::string& name, int size, int bitDepth);

/** The picture in a file for a preview: at most `maxPixels` high and wide (a picture that is smaller keeps its size). A
 * null image when the file can't be read. */
QImage emoticonFileImage(const std::string& path, int maxPixels);

}
