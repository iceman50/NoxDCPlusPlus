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
#include "PictureDownloads.h"

#include "Convert.h"

#include <QFileInfo>
#include <QMetaObject>

#include <dcpp/core/classes/Magnet.h>
#include <dcpp/core/io/File.h>
#include <dcpp/hash/value/HashValue.h>
#include <dcpp/queue/QueueItem.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include <algorithm>
#include <array>

namespace nox {

namespace {

/** What emoticonFileImage takes. */
constexpr int64_t maxFileSize = 8 * 1024 * 1024;
/** Who sees more of them than this in one run has forgotten the first ones. */
constexpr qsizetype maxPictures = 10000;

bool queued(const std::string& target) {
	bool found = false;
	dcpp::QueueManager::getInstance()->lockedOperation([&](const dcpp::QueueItem::StringMap& queue) { found = queue.contains(const_cast<std::string*>(&target)); });
	return found;
}

/** A file in the download folder that is not there yet, nor in the queue for something else. */
std::string freeTarget(const std::string& name) {
	auto folder = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::DOWNLOAD_DIRECTORY);
	if(folder.empty()) {
		folder = dcpp::Util::getPath(dcpp::Util::PATH_DOWNLOADS);
	}
	folder = dcpp::Util::validateFileName(folder);
	if(!folder.empty() && folder.back() != PATH_SEPARATOR) {
		folder += PATH_SEPARATOR;
	}
	const auto extension = dcpp::Util::getFileExt(name);
	const auto base = name.substr(0, name.size() - extension.size());
	for(int i = 1; ; ++i) {
		const auto target = folder + (i == 1 ? name : base + " (" + std::to_string(i) + ")" + extension);
		if(i == 1000 || (dcpp::File::getSize(target) == -1 && !queued(target))) {
			return target;
		}
	}
}

} // namespace

PictureDownloads* PictureDownloads::current = nullptr;

PictureDownloads::PictureDownloads() {
	current = this;
	dcpp::QueueManager::getInstance()->addListener(this);
}

PictureDownloads::~PictureDownloads() {
	dcpp::QueueManager::getInstance()->removeListener(this);
	current = nullptr;
}

bool PictureDownloads::canShow(const dcpp::RichText::Attachment& attachment) {
	static constexpr std::array extensions { ".gif", ".png", ".jpg", ".jpeg", ".webp", ".bmp" };
	const auto extension = dcpp::Text::toLower(dcpp::Util::getFileExt(attachment.name));
	return attachment.size > 0 && attachment.size <= maxFileSize &&
		std::find(extensions.begin(), extensions.end(), extension) != extensions.end();
}

QString PictureDownloads::nameOf(const dcpp::RichText::Attachment& attachment) {
	auto name = qs(attachment.name);
	// (Nothing that turns the direction of the text: "gpj.exe" would look like "exe.jpg".)
	name.removeIf([](QChar c) { return c.category() == QChar::Other_Format || c.category() == QChar::Other_Control; });
	return name.size() > 60 ? name.left(40) + QStringLiteral("...") + name.right(17) : name;
}

PictureDownloads::State PictureDownloads::state(const std::string& tth) const {
	return pictures.value(qs(tth)).state;
}

QString PictureDownloads::file(const std::string& tth) const {
	const auto found = pictures.constFind(qs(tth));
	return found != pictures.constEnd() && found->state == State::Here ? found->file : QString();
}

void PictureDownloads::show(const std::string& tth) {
	const auto key = qs(tth);
	if(pictures.size() >= maxPictures && !pictures.contains(key)) {
		pictures.clear();
	}
	pictures[key].state = State::Here;
	Q_EMIT changed(key);
}

void PictureDownloads::fetch(const dcpp::RichText::Attachment& attachment, const dcpp::HintedUser& from, const std::string& hubUrl) {
	const auto key = qs(attachment.tth);
	if(state(attachment.tth) == State::Loading) {
		return;
	}
	const dcpp::TTHValue root(attachment.tth);
	auto* queue = dcpp::QueueManager::getInstance();
	// One that is in the queue already, for whatever reason, is shown when it is done.
	const auto targets = queue->getTargets(root);
	std::string target;
	if(!targets.empty()) {
		target = targets.front();
		if(from.user) {
			try {
				queue->add(target, attachment.size, root, from);
			} catch(const dcpp::Exception&) {
				// The user is a source of it.
			}
		}
	} else {
		dcpp::Magnet::Metadata file;
		file.name = attachment.name;
		file.hash = attachment.tth;
		target = freeTarget(file.suggestedName());
		queue->addMagnet(target, attachment.size, root, hubUrl, from);
	}
	if(pictures.size() >= maxPictures) {
		pictures.clear();
	}
	pictures[key] = { State::Loading, QString() };
	Q_EMIT changed(key);
	// (It may have been done before this knew of it.)
	if(dcpp::File::getSize(target) == attachment.size) {
		arrived(key, qs(target));
	}
}

void PictureDownloads::arrived(const QString& tth, const QString& file) {
	const auto picture = pictures.find(tth);
	if(picture == pictures.end() || picture->state != State::Loading) {
		return;
	}
	if(QFileInfo::exists(file)) {
		*picture = { State::Here, file };
	} else {
		// (It could not be moved to its folder; the log says why.)
		pictures.erase(picture);
	}
	Q_EMIT changed(tth);
}

void PictureDownloads::removed(const QString& tth) {
	if(state(ss(tth)) == State::Loading) {
		pictures.remove(tth);
		Q_EMIT changed(tth);
	}
}

void PictureDownloads::on(dcpp::QueueManagerListener::Finished, dcpp::QueueItem* item, const std::string&, int64_t) noexcept {
	// (A file of this size is in its folder by now: only large ones are moved there by another thread.)
	if(!item->isSet(dcpp::QueueItem::FLAG_USER_LIST)) {
		QMetaObject::invokeMethod(this, [this, tth = qs(item->getTTH().toBase32()), file = qs(item->getTarget())] { arrived(tth, file); }, Qt::QueuedConnection);
	}
}

void PictureDownloads::on(dcpp::QueueManagerListener::Removed, dcpp::QueueItem* item) noexcept {
	// (One that is done leaves the queue as well.)
	if(!item->isSet(dcpp::QueueItem::FLAG_USER_LIST) && !item->isFinished()) {
		QMetaObject::invokeMethod(this, [this, tth = qs(item->getTTH().toBase32())] { removed(tth); }, Qt::QueuedConnection);
	}
}

} // namespace nox
