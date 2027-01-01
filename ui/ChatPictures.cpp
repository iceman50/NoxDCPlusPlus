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
#include "ChatPictures.h"

#include "AnimatedPicture.h"
#include "Convert.h"
#include "PictureDownloads.h"
#include "theme/EmoticonImages.h"

#include <algorithm>

#include <QCache>
#include <QDateTime>
#include <QFileInfo>

#include <dcpp/core/io/File.h>
#include <dcpp/message/RichText.h>
#include <dcpp/modules/FinishedItem.h>
#include <dcpp/modules/FinishedManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>

namespace nox {

namespace {

/** Where the file of an attachment can be on this computer. */
dcpp::StringList placesOf(const dcpp::RichText::Attachment& attachment, const std::string& hubUrl, const dcpp::CID& recipient) {
	dcpp::StringList places;
	const auto add = [&places, &attachment](const std::string& path) {
		if(dcpp::File::getSize(path) == attachment.size && std::find(places.begin(), places.end(), path) == places.end()) {
			places.push_back(path);
		}
	};
	const dcpp::TTHValue root(attachment.tth);
	auto* share = dcpp::ShareManager::getInstance();
	try {
		if(!hubUrl.empty()) {
			if(share->validateChatAttachment(root, attachment.size, hubUrl, recipient)) {
				add(share->resolveFile("TTH/" + attachment.tth, hubUrl, recipient).realPath);
			}
		} else if(share->isTTHShared(root)) {
			add(share->toRealWithSize("TTH/" + attachment.tth).first);
		}
	} catch(const dcpp::Exception&) {
		// It is not shared any more.
	}
	for(const auto& target: dcpp::QueueManager::getInstance()->getTargets(root)) {
		add(target);
	}
	// One that the user asked for in a chat, also when the finished downloads were cleared since.
	if(const auto* downloads = PictureDownloads::instance()) {
		if(const auto file = downloads->file(attachment.tth); !file.isEmpty()) {
			add(ss(file));
		}
	}
	auto* finished = dcpp::FinishedManager::getInstance();
	const auto lock = finished->lock();
	for(const auto& [path, item]: finished->getMapByFile(false)) {
		if(item->isFull() && item->getFileSize() == attachment.size && item->getTTH() == attachment.tth) {
			add(path);
		}
	}
	return places;
}

}

ChatPicture chatPicture(const std::string& uri, const std::string& hubUrl, const dcpp::CID& recipient) {
	dcpp::RichText::Attachment attachment;
	if(!dcpp::RichText::parseMagnetUri(uri, static_cast<size_t>(std::max(1, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CHAT_LINK_MAX_LENGTH))), attachment)) {
		return ChatPicture();
	}
	// 16 MB of them: a chat that is drawn again asks for all of its pictures.
	static QCache<QString, ChatPicture> pictures(16 * 1024);
	for(const auto& path: placesOf(attachment, hubUrl, recipient)) {
		const auto key = qs(path) + QLatin1Char(':') + QString::number(attachment.size) + QLatin1Char(':') + QString::number(QFileInfo(qs(path)).lastModified().toMSecsSinceEpoch());
		if(const auto* known = pictures.object(key)) {
			return *known;
		}
		ChatPicture picture { emoticonFileImage(path, 256), QString() };
		if(!picture.image.isNull()) {
			if(AnimatedPicture::isAnimated(qs(path))) {
				picture.animation = qs(path);
			}
			pictures.insert(key, new ChatPicture(picture), static_cast<qsizetype>(picture.image.sizeInBytes() / 1024 + 1));
			return picture;
		}
	}
	return ChatPicture();
}

} // namespace nox
