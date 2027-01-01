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

#include "BackgroundWork.h"

#include <algorithm>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QMetaObject>

namespace nox {

namespace {

struct Left {
	std::shared_ptr<BackgroundWork::Task> task;
	std::thread thread;
};

/** What was not waited for. */
std::vector<Left>& left() {
	static std::vector<Left> all;
	return all;
}

} // unnamed namespace

void BackgroundWork::Task::say(std::function<void ()> what) {
	QMetaObject::invokeMethod(QCoreApplication::instance(), [task = shared_from_this(), what = std::move(what)] {
		if(!task->stopped) {
			what();
		}
	}, Qt::QueuedConnection);
}

void BackgroundWork::Task::end(std::function<void ()> what) {
	say([task = shared_from_this(), what = std::move(what)] {
		task->ended = true;
		what();
	});
}

dcpp::HttpConnection::Options BackgroundWork::Task::transport(const std::string& proxy) {
	dcpp::HttpConnection::Options options;
	options.httpsOnly = true;
	options.proxy = proxy;
	options.cancelled = [task = shared_from_this()] { return task->cancelled(); };
	return options;
}

void BackgroundWork::start(std::function<void (Task&)> work) {
	stop();
	task = std::make_shared<Task>();
	thread = std::thread([task = task, work = std::move(work)] {
		work(*task);
		task->over = true;
	});
}

void BackgroundWork::stop() {
	if(task) {
		task->stopped = true;
	}
	if(thread.joinable()) {
		thread.join();
	}
	task.reset();
}

void BackgroundWork::leave() {
	auto& all = left();
	all.erase(std::remove_if(all.begin(), all.end(), [](Left& each) {
		if(!each.task->over) {
			return false;
		}
		each.thread.join();
		return true;
	}), all.end());
	if(task && !task->over) {
		task->stopped = true;
		all.push_back({ std::move(task), std::move(thread) });
	}
	stop();
}

void BackgroundWork::finish() {
	for(auto& each: left()) {
		each.thread.join();
	}
	left().clear();
}

} // namespace nox
