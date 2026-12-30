/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "ChatDrops.h"

#include "ChatInput.h"
#include "ChatView.h"
#include "Convert.h"
#include "Paths.h"

#include <algorithm>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include <QCoreApplication>
#include <QDropEvent>
#include <QMimeData>
#include <QPointer>
#include <QUrl>
#include <QWidget>

#include <dcpp/message/RichText.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/util/Util.h>

namespace nox {

/** The files of one drop. */
struct ChatDrops::Batch {
	std::string hub;
	dcpp::CID recipient;
	bool richText = false;
	std::vector<std::string> names;
	std::vector<bool> inlineMedia;
	std::vector<std::optional<dcpp::ShareManager::ChatAttachmentResult>> results;
	size_t remaining = 0;
	int inserted = 0;
	int failed = 0;
};

struct ChatDrops::Data {
	std::string hub;
	dcpp::CID recipient;
	bool sharing = false;
	bool richText = false;
	std::vector<uint64_t> requests;
	/** False once the window is gone: the answers come from the thread that computes the hashes. */
	std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};

ChatDrops::ChatDrops(QWidget* window, ChatView* chat, ChatInput* input) :
	QObject(window), data(std::make_unique<Data>()), window(window), chat(chat), input(input)
{
	for(auto* target: { window, chat->viewport(), input->viewport() }) {
		target->setAcceptDrops(true);
		target->installEventFilter(this);
	}
}

ChatDrops::~ChatDrops() {
	data->alive->store(false);
	cancelAll();
}

int ChatDrops::pending() const {
	return static_cast<int>(data->requests.size());
}

void ChatDrops::cancelAll() {
	for(const auto request: data->requests) {
		dcpp::ShareManager::getInstance()->cancelChatAttachment(request);
	}
	data->requests.clear();
}

bool ChatDrops::takesFiles() const {
	return data->sharing && !data->hub.empty() && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ENABLE_RTF_TEMP_SHARES);
}

void ChatDrops::setRoute(const QString& hubUrl, const QString& recipientCid, bool sharing, bool richText) {
	const auto hub = ss(hubUrl);
	const auto recipient = recipientCid.isEmpty() ? dcpp::CID() : dcpp::CID(ss(recipientCid));
	const bool changed = dcpp::Util::stricmp(data->hub, hub) != 0 || !(data->recipient == recipient);
	data->hub = hub;
	data->recipient = recipient;
	data->sharing = sharing;
	data->richText = richText;
	if((changed || !takesFiles()) && !data->requests.empty()) {
		cancelAll();
		Q_EMIT status(tr("Dropped attachment preparation canceled: the chat route is unavailable or changed."));
	}
}

QStringList ChatDrops::filesOf(const QMimeData* mime) {
	QStringList files;
	if(mime && mime->hasUrls()) {
		for(const auto& url: mime->urls()) {
			if(url.isLocalFile()) {
				files << systemPath(url.toLocalFile());
			}
		}
	}
	return files;
}

bool ChatDrops::eventFilter(QObject* watched, QEvent* event) {
	const auto type = event->type();
	if(type != QEvent::DragEnter && type != QEvent::DragMove && type != QEvent::Drop) {
		return QObject::eventFilter(watched, event);
	}
	auto* drop = static_cast<QDropEvent*>(event);
	const auto files = filesOf(drop->mimeData());
	if(!files.isEmpty()) {
		// The message box would write the path of a file it is given, which is of no use to anybody and nobody's business.
		const bool taken = type == QEvent::Drop ? dropFiles(files) : takesFiles();
		if(taken) {
			// The file stays where it is, whatever the file manager proposes.
			drop->setDropAction(Qt::CopyAction);
			drop->accept();
		} else {
			drop->ignore();
		}
		return true;
	}
	// The message box takes a text by itself, at the place it is dropped.
	if(watched != input->viewport() && drop->mimeData()->hasText() && drop->source() != chat && drop->source() != chat->viewport()) {
		if(type != QEvent::Drop || dropText(drop->mimeData()->text())) {
			drop->setDropAction(Qt::CopyAction);
			drop->accept();
			return true;
		}
	}
	return QObject::eventFilter(watched, event);
}

bool ChatDrops::dropText(const QString& text) {
	if(text.isEmpty()) {
		return false;
	}
	insert(text, false);
	Q_EMIT status(tr("Dropped text added to the message. Ready to send."));
	return true;
}

bool ChatDrops::dropFiles(const QStringList& paths) {
	if(paths.isEmpty() || !takesFiles()) {
		return false;
	}
	// The core takes the name of a file from its path, with the separator of the system.
	QStringList files;
	for(const auto& path: paths) {
		files << systemPath(path);
	}
	auto* settings = dcpp::SettingsManager::getInstance();
	auto batch = std::make_shared<Batch>();
	batch->hub = data->hub;
	batch->recipient = data->recipient;
	batch->richText = data->richText;
	batch->remaining = static_cast<size_t>(files.size());
	batch->results.resize(static_cast<size_t>(files.size()));
	for(const auto& file: files) {
		batch->names.push_back(dcpp::Util::getFileName(ss(file)));
		batch->inlineMedia.push_back(batch->richText && settings->get(dcpp::SettingsManager::RTF_DROPPED_IMAGES_INLINE) && dcpp::RichText::isInlineMediaFile(ss(file)));
	}
	Q_EMIT status(files.size() == 1 ? tr("Preparing dropped attachment...") : tr("Preparing %1 dropped attachments...").arg(files.size()));
	const auto alive = data->alive;
	const QPointer<ChatDrops> self(this);
	for(size_t index = 0; index < batch->names.size(); ++index) {
		const auto request = dcpp::ShareManager::getInstance()->prepareChatAttachment(ss(files[static_cast<qsizetype>(index)]), batch->hub, batch->recipient,
			[alive, self, batch, index](dcpp::ShareManager::ChatAttachmentResult done) mutable {
				// Maybe on the thread that computes the hash, while the window may be going: the program takes the answer to its
				// own thread, where the window is looked for.
				if(!alive->load()) {
					return;
				}
				QMetaObject::invokeMethod(QCoreApplication::instance(), [alive, self, batch, index, done = std::move(done)]() mutable {
					if(!alive->load() || !self) {
						return;
					}
					auto& requests = self->data->requests;
					const auto request = std::find(requests.begin(), requests.end(), done.requestId);
					if(request == requests.end()) {
						// Given up meanwhile.
						return;
					}
					requests.erase(request);
					batch->results[index] = std::move(done);
					--batch->remaining;
					self->finish(batch);
				}, Qt::QueuedConnection);
			});
		data->requests.push_back(request);
	}
	return true;
}

void ChatDrops::finish(const std::shared_ptr<Batch>& batch) {
	if(!takesFiles() || dcpp::Util::stricmp(data->hub, batch->hub) != 0 || !(data->recipient == batch->recipient)) {
		return;
	}
	for(size_t i = 0; i < batch->results.size(); ++i) {
		if(!batch->results[i]) {
			continue;
		}
		const auto result = std::move(*batch->results[i]);
		batch->results[i].reset();
		if(!result.attachment) {
			++batch->failed;
			Q_EMIT status(tr("Unable to prepare dropped attachment: %1 (%2)").arg(qs(batch->names[i]), qs(result.error)));
			continue;
		}
		const auto& attachment = *result.attachment;
		if(!dcpp::ShareManager::getInstance()->validateChatAttachment(attachment.tth, attachment.size, batch->hub, batch->recipient)) {
			++batch->failed;
			Q_EMIT status(tr("The dropped attachment is no longer available: %1").arg(qs(batch->names[i])));
			continue;
		}
		if(batch->richText && data->richText) {
			insert(qs(dcpp::RichText::makeAttachmentMarkdown(batch->names[i], attachment.tth.toBase32(), attachment.size, batch->inlineMedia[i])), true);
		} else {
			insert(qs(dcpp::RichText::makeAttachmentMagnet(batch->names[i], attachment.tth.toBase32(), attachment.size)), false);
		}
		++batch->inserted;
	}
	if(batch->remaining) {
		Q_EMIT status(tr("%1 attachment(s) added to the message; preparing %2 more...").arg(batch->inserted).arg(batch->remaining));
	} else if(batch->failed == 0) {
		Q_EMIT status(batch->inserted == 1 ? tr("Attachment added to the message. Ready to send.")
			: tr("%1 attachments added to the message. Ready to send.").arg(batch->inserted));
	} else if(batch->inserted) {
		Q_EMIT status(tr("%1 attachment(s) added to the message; %2 could not be prepared.").arg(batch->inserted).arg(batch->failed));
	}
}

void ChatDrops::insert(const QString& text, bool richText) {
	auto message = input->text();
	if(richText) {
		const bool hasCommand = message.startsWith(QLatin1String("/rtf"), Qt::CaseInsensitive) && (message.size() == 4 || message.at(4).isSpace());
		if(!hasCommand) {
			message.prepend(QStringLiteral("/rtf "));
		} else if(message.size() == 4) {
			message += QLatin1Char(' ');
		}
	}
	if(!message.isEmpty() && !message.back().isSpace()) {
		message += QLatin1Char('\n');
	}
	input->setText(message + text);
	input->setFocus();
}

} // namespace nox
