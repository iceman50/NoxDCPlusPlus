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

#include <dcpp/user/CID.h>

#include <QImage>
#include <QString>

#include <string>

namespace nox {

struct ChatPicture {
	/** At most 256 pixels high and wide. */
	QImage image;
	/** The file of a picture that moves (an animated GIF), of which the image is the first frame; empty for the others. */
	QString animation;
};

/** The picture that a line of a chat names by its magnet link, when its file is on this computer: shared with that
 * chat, downloaded, or in the queue. A null image otherwise, so that the line has the link. (`inlineMediaRtf` of the older Windows program.)
 * @param recipient The other user of a private chat: what is shared only with that chat is found with it. */
ChatPicture chatPicture(const std::string& uri, const std::string& hubUrl, const dcpp::CID& recipient);

} // namespace nox
