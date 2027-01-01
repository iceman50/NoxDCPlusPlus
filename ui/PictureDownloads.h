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

#include <dcpp/message/RichText.h>
#include <dcpp/queue/QueueManagerListener.h>
#include <dcpp/user/HintedUser.h>

#include <QHash>
#include <QObject>
#include <QString>

#include <string>

namespace nox {

/**
 * The pictures of other users that the user asked to see in a chat. Somebody puts the magnet link of a picture into a chat; nothing is downloaded
 * until the user clicks on the offer below the message. The file goes to the download folder, and the chats show it once it is there.
 * For the thread of the window. It ends before the core does (the main window has it).
 */
class PictureDownloads : public QObject, private dcpp::QueueManagerListener {
	Q_OBJECT

public:
	enum class State {
		/** Nobody asked for it. */
		None,
		/** It is in the download queue. */
		Loading,
		/** Its file is on this computer, and the user wants to see it. */
		Here
	};

	PictureDownloads();
	~PictureDownloads() override;
	/** The one there is; null before the main window and after it. */
	static PictureDownloads* instance() { return current; }

	/** Whether the link is of a file that a chat can show: it has the name of a picture, and a size that a chat takes. What is in the file is
	 * looked at when it is here (a file that only has the name of a picture is never shown). */
	static bool canShow(const dcpp::RichText::Attachment& attachment);
	/** The name of the file, as it can be shown in a chat. */
	static QString nameOf(const dcpp::RichText::Attachment& attachment);

	State state(const std::string& tth) const;
	/** Where the file of a picture that is Here was saved; empty for one that was on this computer before. */
	QString file(const std::string& tth) const;

	/** The user wants to see one that is on this computer. */
	void show(const std::string& tth);
	/** Downloads it, from the user who sent the link (who may be unknown) and from others on the hub who have it.
	 * @throw dcpp::Exception when the queue doesn't take it. */
	void fetch(const dcpp::RichText::Attachment& attachment, const dcpp::HintedUser& from, const std::string& hubUrl);

Q_SIGNALS:
	/** The state of a picture is another one: the chats that have its link draw themselves again. */
	void changed(const QString& tth);

private:
	struct Picture {
		State state = State::None;
		QString file;
	};

	void on(dcpp::QueueManagerListener::Finished, dcpp::QueueItem* item, const std::string& folder, int64_t speed) noexcept override;
	void on(dcpp::QueueManagerListener::Removed, dcpp::QueueItem* item) noexcept override;

	void arrived(const QString& tth, const QString& file);
	void removed(const QString& tth);

	static PictureDownloads* current;
	/** By their TTH. */
	QHash<QString, Picture> pictures;
};

} // namespace nox
