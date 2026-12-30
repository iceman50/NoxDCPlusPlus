/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "WorkQueue.h"

#include <utility>

#include <QElapsedTimer>
#include <QMetaObject>
#include <QPointer>

namespace nox {

void WorkQueue::add(std::function<void ()> work) {
	std::unique_lock<std::mutex> lock(mutex);
	Piece piece;
	piece.work = std::move(work);
	push(std::move(piece), lock);
}

void WorkQueue::addLast(const std::string& name, std::function<void ()> work) {
	std::unique_lock<std::mutex> lock(mutex);
	if(latest.insert_or_assign(name, std::move(work)).second) {
		Piece piece;
		piece.name = name;
		piece.last = true;
		push(std::move(piece), lock);
	}
}

void WorkQueue::addLine(const std::string& sender, size_t characters, std::function<void ()> work) {
	std::unique_lock<std::mutex> lock(mutex);
	auto& waiting = senders[sender];
	// (A line with more characters than may wait is taken when it is the only one.)
	const bool full = waiting.lines >= MaxLines || (waiting.lines > 0 && waiting.characters + characters > MaxText);
	const bool stillFull = waiting.leftOut > 0 && (waiting.lines > MaxLines / 2 || waiting.characters > MaxText / 2);
	if(full || stillFull) {
		++waiting.leftOut;
		return;
	}
	if(const auto count = std::exchange(waiting.leftOut, 0)) {
		Piece note;
		note.work = [this, from = QString::fromStdString(sender), count] { Q_EMIT linesLeftOut(from, count); };
		pieces.push_back(std::move(note));
	}
	++waiting.lines;
	waiting.characters += characters;
	Piece piece;
	piece.work = std::move(work);
	piece.name = sender;
	piece.line = true;
	piece.characters = characters;
	push(std::move(piece), lock);
}

bool WorkQueue::busy() {
	std::lock_guard<std::mutex> lock(mutex);
	return !pieces.empty();
}

void WorkQueue::push(Piece piece, std::unique_lock<std::mutex>& lock) {
	pieces.push_back(std::move(piece));
	const bool first = !std::exchange(planned, true);
	lock.unlock();
	if(first) {
		plan();
	}
}

void WorkQueue::plan() {
	QMetaObject::invokeMethod(this, [this] { run(); }, Qt::QueuedConnection);
}

void WorkQueue::run() {
	{
		std::lock_guard<std::mutex> lock(mutex);
		planned = false;
	}
	// (The window that this belongs to may be closed by a piece of the work.)
	const QPointer<WorkQueue> alive(this);
	QElapsedTimer spent;
	spent.start();
	do {
		Piece piece;
		quint64 leftOut = 0;
		bool more = false;
		{
			std::lock_guard<std::mutex> lock(mutex);
			if(pieces.empty()) {
				return;
			}
			piece = std::move(pieces.front());
			pieces.pop_front();
			if(piece.last) {
				const auto found = latest.find(piece.name);
				piece.work = std::move(found->second);
				latest.erase(found);
			} else if(piece.line) {
				const auto found = senders.find(piece.name);
				auto& waiting = found->second;
				--waiting.lines;
				waiting.characters -= piece.characters;
				if(waiting.lines == 0) {
					// Nothing more has come since the last ones that were left out.
					leftOut = waiting.leftOut;
					senders.erase(found);
				}
			}
			// The next round is planned before this piece is done: it can open a dialog, whose event loop then goes on with the rest.
			more = !pieces.empty() && !std::exchange(planned, true);
		}
		if(more) {
			plan();
		}
		piece.work();
		if(alive && leftOut > 0) {
			Q_EMIT linesLeftOut(QString::fromStdString(piece.name), leftOut);
		}
	} while(alive && !spent.hasExpired(Slice));
}

} // namespace nox
