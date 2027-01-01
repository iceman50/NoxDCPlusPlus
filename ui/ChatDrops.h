/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What is dropped on the window of a chat, as in the older Windows program. A file is shared for a while with whom the chat is with
// (the hub, or the one user of a private chat), and a link to it is added to the message; a text is added to it as it is.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

class QMimeData;
class QWidget;

namespace nox {

class ChatInput;
class ChatView;

class ChatDrops : public QObject {
	Q_OBJECT

public:
	/** Takes what is dropped anywhere on `window`, whose child this becomes. */
	ChatDrops(QWidget* window, ChatView* chat, ChatInput* input);
	~ChatDrops() override;

	/** Whom the chat is with now: the hub, and the user of a private chat (empty for the chat of a hub). `sharing` tells whether
	files can be shared with them now, `richText` whether the message can be Markdown, which names the file. Files that are being
	prepared for someone else are given up. */
	void setRoute(const QString& hubUrl, const QString& recipientCid, bool sharing, bool richText);

	/** Files that were dropped; false when the chat takes none now. */
	bool dropFiles(const QStringList& files);
	/** A text that was dropped. */
	bool dropText(const QString& text);
	/** How many files are being prepared (the share computes their hashes). */
	int pending() const;

Q_SIGNALS:
	/** What becomes of the files, for the status row. */
	void status(const QString& text);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	struct Batch;
	struct Data;

	/** The files can be shared with whom the chat is with. */
	bool takesFiles() const;
	/** The files of a drop: what is on this computer. */
	static QStringList filesOf(const QMimeData* mime);
	void finish(const std::shared_ptr<Batch>& batch);
	void cancelAll();
	/** Adds a link or a text to the end of the message. */
	void insert(const QString& text, bool richText);

	std::unique_ptr<Data> data;
	QWidget* window;
	ChatView* chat;
	ChatInput* input;
};

} // namespace nox
