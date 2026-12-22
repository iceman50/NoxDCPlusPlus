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

#include "stdinc.h"
#include <dcpp/plugins/PluginHttp.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include <dcpp/connection/http/HttpConnection.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/thread/Thread.h>
#include <dcpp/core/version.h>
#include <dcpp/plugins/PluginSession.h>
#include <dcpp/settings/SettingsManager.h>

namespace dcpp {

namespace {

constexpr size_t MaxWorkers = 3;
constexpr uint64_t TimeoutMs = 60000;

struct Canceled { };
struct TooLarge { };

struct Job {
	PluginHttp::Request request;
	std::atomic<bool> cancelled { false };
	std::atomic<bool> silent { false };       // the plugin is stopping: nobody wants the result
};

struct Service {
	std::mutex mutex;
	std::condition_variable ready;
	std::deque<std::shared_ptr<Job>> queued;
	std::vector<std::shared_ptr<Job>> active;
	std::vector<std::thread> workers;
	size_t idle = 0;
	bool stopping = false;
	string testPort;             // tests only: one more port URLs may use

	~Service() { stop(); }

	/** End the workers. The service can be used again afterwards (a program ends once, but tests start many times). */
	void stop() {
		std::vector<std::thread> threads;
		{
			std::lock_guard<std::mutex> lock(mutex);
			stopping = true;
			queued.clear();
			for(auto& job: active) { job->cancelled = true; job->silent = true; }
			threads.swap(workers);
		}
		ready.notify_all();
		for(auto& thread: threads) if(thread.joinable()) thread.join();
		std::lock_guard<std::mutex> lock(mutex);
		active.clear();
		idle = 0;
		stopping = false;
	}
};

Service& service() {
	static Service value;
	return value;
}

bool sameSession(const Job& job, const dcapi2_session* session) { return job.request.session == session; }

/** The port of a URL is the standard one (or the one port a test asked for). */
bool allowedPort(const string& port) {
	if(port.empty() || port == "443") return true;
	auto& state = service();
	std::lock_guard<std::mutex> lock(state.mutex);
	return !state.testPort.empty() && port == state.testPort;
}

/** Download to memory or to a file. Fills the status; throws Canceled, TooLarge or Exception. */
void download(Job& job, string& body, int32_t& status, uint64_t& total) {
	const auto& request = job.request;
	const auto cancelled = [&] { return job.cancelled.load() || service().stopping; };

	HttpConnection connection(APPNAME " Plugin API");
	HttpConnection::Options options;
	options.maxBody = request.maxBytes;
	options.timeoutMs = TimeoutMs;
	options.httpsOnly = options.sameOrigin = true;
#ifdef _WIN32
	options.checkRevocation = true;
#endif
	options.proxy = SETTING(HTTP_PROXY);
	options.cancelled = cancelled;
	options.allowedUrl = [&](const HttpConnection::Url& url) {
		return url.scheme == "https" && allowedPort(url.port) &&
			std::find(request.hosts.begin(), request.hosts.end(), Text::toLower(url.host)) != request.hosts.end();
	};

	const bool toFile = !request.savePath.empty();
	const auto partial = request.savePath + ".part";
	unique_ptr<File> file;
	try {
		if(toFile) file = std::make_unique<File>(partial, File::WRITE, File::CREATE | File::TRUNCATE);
		connection.downloadBlocking(request.url, options, [&](const HttpConnection&, const uint8_t* data, size_t count) {
			if(cancelled()) throw Canceled();
			total += count;
			if(total > request.maxBytes) throw TooLarge();
			if(file) file->write(data, count);
			else body.append(reinterpret_cast<const char*>(data), count);
		});
		status = connection.getStatusCode();
		if(cancelled()) throw Canceled();
		if(status != 200) throw Exception("The server answered with status " + std::to_string(status));
		if(file) {
			file->close();
			file.reset();
			pluginReplaceFile(partial, request.savePath);
		}
	} catch(...) {
		status = connection.getStatusCode();
		file.reset();
		if(toFile) { try { File::deleteFile(partial); } catch(...) { } }
		throw;
	}
}

void run(Job& job) {
	dcapi2_http_result result {};
	result.size = sizeof(result);
	string body, message;
	int32_t status = 0;
	uint64_t total = 0;
	dcapi2_status error = DCAPI2_OK;
	try {
		if(job.cancelled) throw Canceled();
		download(job, body, status, total);
	} catch(const Canceled&) {
		error = DCAPI2_E_STATE;
		message = "The request was canceled";
	} catch(const TooLarge&) {
		error = DCAPI2_E_LIMIT;
		message = "The response is larger than the limit of " + std::to_string(job.request.maxBytes) + " bytes";
	} catch(const Exception& e) {
		error = DCAPI2_E_FAIL;
		message = e.getError();
	} catch(const std::exception& e) {
		error = DCAPI2_E_FAIL;
		message = e.what();
	} catch(...) {
		error = DCAPI2_E_FAIL;
		message = "The request failed";
	}
	if(error != DCAPI2_OK) body.clear();
	if(!validPluginText(message.data(), message.size())) message = "The request failed";
	if(message.size() > 512) message.resize(512);
	if(job.silent) return;

	result.status = status;
	result.error = error;
	result.total = total;

	const auto session = job.request.session;
	const auto done = job.request.done;
	auto* const user = job.request.user;
	const auto id = job.request.id;
	auto shared = std::make_shared<string>(std::move(body));
	// The callback runs on the plugin's dispatcher thread, in order with its events. If the plugin is stopping
	// the queue is closed and the result is dropped.
	session->queue.pushTask([=] {
		dcapi2_http_result out = result;
		out.message = { message.data(), message.size() };
		out.body = { reinterpret_cast<const uint8_t*>(shared->data()), shared->size() };
		try { done(session, user, id, &out); } catch(...) { }
	});
}

void work() {
	// The downloads are HTTPS: OpenSSL keeps state on this thread.
	Thread::ThreadStateRelease release;
	auto& state = service();
	for(;;) {
		std::shared_ptr<Job> job;
		{
			std::unique_lock<std::mutex> lock(state.mutex);
			++state.idle;
			state.ready.wait(lock, [&] { return state.stopping || !state.queued.empty(); });
			--state.idle;
			if(state.stopping) return;
			job = std::move(state.queued.front());
			state.queued.pop_front();
			state.active.push_back(job);
		}
		run(*job);
		std::lock_guard<std::mutex> lock(state.mutex);
		state.active.erase(std::remove(state.active.begin(), state.active.end(), job), state.active.end());
	}
}

} // namespace

bool PluginHttp::validUrl(const string& url) {
	if(url.empty() || url.size() > 2048) return false;
	for(const auto c: url) if(static_cast<unsigned char>(c) <= 0x20 || c == 0x7f || c == '#' || c == '\\') return false;
	try {
		const auto parsed = HttpConnection::parseUrl(url);
		if(parsed.scheme != "https" || parsed.host.empty()) return false;
		if(!allowedPort(parsed.port)) return false;
		if(parsed.host.find('@') != string::npos || parsed.host.find('[') != string::npos) return false;
		return url.find('@') == string::npos || url.find('@') > url.find('/', 8);
	} catch(...) {
		return false;
	}
}

string PluginHttp::hostOf(const string& url) {
	if(!validUrl(url)) return string();
	try { return Text::toLower(HttpConnection::parseUrl(url).host); }
	catch(...) { return string(); }
}

bool PluginHttp::validSaveName(const string& name) noexcept {
	if(name.empty() || name.size() > 128 || name[0] == '.') return false;
	for(const auto c: name) {
		const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
			c == '.' || c == '_' || c == '-' || c == ' ';
		if(!ok) return false;
	}
	// Names Windows reserves, with or without an extension, and a trailing dot or space.
	if(name.back() == '.' || name.back() == ' ') return false;
	auto stem = Text::toLower(name.substr(0, name.find('.')));
	while(!stem.empty() && stem.back() == ' ') stem.pop_back();
	static const char* const reserved[] = { "con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6",
		"com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9" };
	for(const auto r: reserved) if(stem == r) return false;
	return true;
}

dcapi2_status PluginHttp::submit(Request request) {
	if(!request.session || !request.done) return DCAPI2_E_ARG;
	if(!validUrl(request.url)) return DCAPI2_E_ARG;
	const auto host = hostOf(request.url);
	if(host.empty() || std::find(request.hosts.begin(), request.hosts.end(), host) == request.hosts.end()) return DCAPI2_E_DENIED;
	if(request.maxBytes == 0) request.maxBytes = DefaultMaxBytes;
	request.maxBytes = std::min(request.maxBytes, HardMaxBytes);

	auto job = std::make_shared<Job>();
	job->request = std::move(request);

	auto& state = service();
	std::lock_guard<std::mutex> lock(state.mutex);
	if(state.stopping) return DCAPI2_E_STATE;
	size_t mine = 0;
	for(const auto& other: state.queued) if(sameSession(*other, job->request.session)) ++mine;
	for(const auto& other: state.active) if(sameSession(*other, job->request.session)) ++mine;
	if(mine >= MaxPerPlugin || state.queued.size() + state.active.size() >= MaxQueued) return DCAPI2_E_LIMIT;
	if(state.idle == 0 && state.workers.size() < MaxWorkers) {
		try { state.workers.emplace_back(work); }
		catch(...) { if(state.workers.empty()) return DCAPI2_E_FAIL; }
	}
	state.queued.push_back(std::move(job));
	state.ready.notify_one();
	return DCAPI2_OK;
}

dcapi2_status PluginHttp::cancel(dcapi2_session* session, uint64_t id) {
	auto& state = service();
	std::shared_ptr<Job> queuedJob;
	{
		std::lock_guard<std::mutex> lock(state.mutex);
		for(auto it = state.queued.begin(); it != state.queued.end(); ++it) {
			if((*it)->request.id == id && sameSession(**it, session)) {
				queuedJob = *it;
				state.queued.erase(it);
				break;
			}
		}
		if(!queuedJob) {
			for(const auto& job: state.active) {
				if(job->request.id == id && sameSession(*job, session)) { job->cancelled = true; return DCAPI2_OK; }
			}
			return DCAPI2_E_NOTFOUND;
		}
	}
	// It never started: report the cancellation from here.
	queuedJob->cancelled = true;
	run(*queuedJob);
	return DCAPI2_OK;
}

void PluginHttp::cancelSession(dcapi2_session* session) {
	auto& state = service();
	std::lock_guard<std::mutex> lock(state.mutex);
	state.queued.erase(std::remove_if(state.queued.begin(), state.queued.end(),
		[&](const auto& job) { return sameSession(*job, session); }), state.queued.end());
	for(auto& job: state.active) if(sameSession(*job, session)) { job->cancelled = true; job->silent = true; }
}

void PluginHttp::stop() { service().stop(); }

void PluginHttp::allowPortForTests(const string& port) {
	auto& state = service();
	std::lock_guard<std::mutex> lock(state.mutex);
	state.testPort = port;
}

} // namespace dcpp
