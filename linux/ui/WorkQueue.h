/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the threads of the core hand to the thread of the interface, done there one after the other. With an event of Qt for each piece
// the window would stand still, and the memory would fill, for as long as a hub sends more than can be shown. This works for a few
// hundredths of a second at a time and lets the keys, the mouse and the drawing have their turn in between, and it keeps only so many lines.

#pragma once

#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>

#include <QObject>
#include <QString>

namespace nox {

class WorkQueue : public QObject {
	Q_OBJECT

public:
	/** The lines of one sender that may wait (a chat keeps fewer than that), and the characters in them. */
	static constexpr size_t MaxLines = 10000, MaxText = 16 * 1024 * 1024;
	/** How long the work goes on at a time, in milliseconds. */
	static constexpr int Slice = 25;

	explicit WorkQueue(QObject* parent) : QObject(parent) { }

	/** From any thread: `work` is done in the thread of this object, after everything that was added before it. */
	void add(std::function<void ()> work);
	/** The same for what only has to be done once, as it was last: while a piece with this name waits, `work` takes its place. */
	void addLast(const std::string& name, std::function<void ()> work);
	/** The same for what others can send without end: a line of a chat, with so many characters. When too much of one sender waits, what follows
	from there is left out until half of it is done. */
	void addLine(const std::string& sender, size_t characters, std::function<void ()> work);
	/** Whether something waits. */
	bool busy();

Q_SIGNALS:
	/** So many lines of this sender were left out here, between those that were done before and those that come now. */
	void linesLeftOut(const QString& sender, quint64 count);

private:
	struct Piece {
		std::function<void ()> work;
		/** The name of addLast(), or the sender of a line. */
		std::string name;
		bool last = false, line = false;
		size_t characters = 0;
	};
	struct Waiting {
		size_t lines = 0, characters = 0;
		quint64 leftOut = 0;
	};

	void push(Piece piece, std::unique_lock<std::mutex>& lock);
	/** Goes on in the next round of the event loop. */
	void plan();
	void run();

	std::mutex mutex;
	std::deque<Piece> pieces;
	std::map<std::string, std::function<void ()>> latest;
	std::map<std::string, Waiting> senders;
	bool planned = false;
};

} // namespace nox
