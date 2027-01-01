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

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include <QString>

#include <dcpp/connection/http/HttpConnection.h>

namespace nox {

/**
 * Work of a window that takes time (a download), on a thread of its own: one at a time. All of it is used from the thread of the windows, except for what
 * a Task is asked by the work itself.
 */
class BackgroundWork {
public:
	class Task : public std::enable_shared_from_this<Task> {
	public:
		/** The work should end: nobody waits for it. */
		bool cancelled() const { return stopped; }
		/** Calls this in the thread of the windows, unless the work was stopped by then. */
		void say(std::function<void ()> what);
		/** The same, and the work is over: running() is false from there on. */
		void end(std::function<void ()> what);
		/** What a download over https:// needs: it ends with the work. */
		dcpp::HttpConnection::Options transport(const std::string& proxy);

	private:
		friend class BackgroundWork;
		std::atomic<bool> stopped { false };
		/** The thread has nothing left to do. */
		std::atomic<bool> over { false };
		bool ended = false;
	};

	BackgroundWork() = default;
	~BackgroundWork() { leave(); }
	BackgroundWork(const BackgroundWork&) = delete;
	BackgroundWork& operator=(const BackgroundWork&) = delete;

	/** Stops what is under way, waits for its end and begins this. */
	void start(std::function<void (Task&)> work);
	/** Stops it and waits for its end. */
	void stop();
	/** Stops it and does not wait (it may be at something that can't be cut short, such as asking for an address). It must not use anything of the window then
	 * but through Task::say(). */
	void leave();
	bool running() const { return task && !task->ended; }

	/** Waits for all that was left: before the core goes. */
	static void finish();

	/** Does this, and says what went wrong: what an exception of the core says (a library can throw others), or nothing. */
	template<typename Work>
	static QString attempt(Work work) {
		try {
			work();
			return QString();
		} catch(const std::exception& e) {
			return QString::fromUtf8(e.what());
		}
	}

private:
	std::shared_ptr<Task> task;
	std::thread thread;
};

} // namespace nox
