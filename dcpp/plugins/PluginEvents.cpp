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
#include <dcpp/plugins/PluginEvents.h>

#include <algorithm>
#include <cstring>
#include <new>

#include <dcpp/plugins/PluginSession.h>

namespace dcpp {

namespace {
constexpr size_t align8(size_t n) noexcept { return (n + 7) & ~static_cast<size_t>(7); }

// A block is: this header, then the struct (8-aligned), then the data of the strings.
constexpr size_t blobHeader = 16;

// Event table: the capabilities an event needs, and whether it can be intercepted.
const PluginEventInfo eventInfos[DCAPI2_EV_COUNT] = {
	{ "none", 0, 0, false },
	{ "chat.in", DCAPI2_CAP_CHAT_READ, DCAPI2_CAP_CHAT_INTERCEPT, false },
	{ "chat.out", DCAPI2_CAP_CHAT_READ, DCAPI2_CAP_CHAT_INTERCEPT, false },
	{ "pm.in", DCAPI2_CAP_CHAT_READ, DCAPI2_CAP_CHAT_INTERCEPT, false },
	{ "pm.out", DCAPI2_CAP_CHAT_READ, DCAPI2_CAP_CHAT_INTERCEPT, false },
	{ "chat.decorate", 0, DCAPI2_CAP_CHAT_INTERCEPT, true },
	{ "net.hub.in", DCAPI2_CAP_NET_TAP, DCAPI2_CAP_NET_INTERCEPT, false },
	{ "net.hub.out", DCAPI2_CAP_NET_TAP, DCAPI2_CAP_NET_INTERCEPT, false },
	{ "net.peer.in", DCAPI2_CAP_NET_TAP, DCAPI2_CAP_NET_INTERCEPT, false },
	{ "net.peer.out", DCAPI2_CAP_NET_TAP, DCAPI2_CAP_NET_INTERCEPT, false },
	{ "net.udp.in", DCAPI2_CAP_NET_TAP, DCAPI2_CAP_NET_INTERCEPT, false },
	{ "net.udp.out", DCAPI2_CAP_NET_TAP, DCAPI2_CAP_NET_INTERCEPT, false },
	{ "hub.online", DCAPI2_CAP_HUB_READ, 0, false },
	{ "hub.offline", DCAPI2_CAP_HUB_READ, 0, false },
	{ "user.online", DCAPI2_CAP_HUB_READ, 0, false },
	{ "user.offline", DCAPI2_CAP_HUB_READ, 0, false },
	{ "queue.added", DCAPI2_CAP_QUEUE_READ, 0, false },
	{ "queue.moved", DCAPI2_CAP_QUEUE_READ, 0, false },
	{ "queue.removed", DCAPI2_CAP_QUEUE_READ, 0, false },
	{ "queue.finished", DCAPI2_CAP_QUEUE_READ, 0, false },
	{ "timer.second", 0, 0, false },
	{ "timer.minute", 0, 0, false },
	{ "ui.ready", 0, 0, false },
	{ "config.changed", 0, 0, false },
	{ "dropped", 0, 0, false },
};
}

// ---- PluginBlob ----------------------------------------------------------------------------------

size_t PluginBlob::bodySize(const void* payload, size_t payloadSize, const PluginField* fields, size_t count) noexcept {
	size_t total = align8(payloadSize);
	for(size_t i = 0; i < count; ++i) {
		// A dcapi2_str and a dcapi2_bytes both start with the pointer, followed by the length.
		const auto* base = static_cast<const char*>(payload) + fields[i].offset;
		size_t length;
		memcpy(&length, base + sizeof(void*), sizeof(length));
		total += length + 1; // the data and a NUL
	}
	return align8(total);
}

size_t PluginBlob::packedSize(const void* payload, size_t payloadSize, const PluginField* fields, size_t count) noexcept {
	return blobHeader + bodySize(payload, payloadSize, fields, count);
}

void PluginBlob::packInto(void* storage, const void* payload, size_t payloadSize, const PluginField* fields,
	size_t count) noexcept
{
	packBody(static_cast<char*>(storage) + blobHeader, payload, payloadSize, fields, count);
}

void PluginBlob::packBody(void* bodyStorage, const void* payload, size_t payloadSize, const PluginField* fields,
	size_t count) noexcept
{
	auto* body = static_cast<char*>(bodyStorage);
	memcpy(body, payload, payloadSize);
	auto* cursor = body + align8(payloadSize);
	for(size_t i = 0; i < count; ++i) {
		auto* field = body + fields[i].offset;
		const void* source;
		size_t length;
		memcpy(&source, field, sizeof(source));
		memcpy(&length, field + sizeof(void*), sizeof(length));
		if(length) memcpy(cursor, source, length);
		cursor[length] = 0;
		const void* target = cursor;
		memcpy(field, &target, sizeof(target));
		cursor += length + 1;
	}
}

PluginBlob* PluginBlob::create(const void* payload, size_t payloadSize, const PluginField* fields, size_t count) noexcept {
	const auto size = packedSize(payload, payloadSize, fields, count);
	void* storage = ::operator new(size, std::nothrow);
	if(!storage) return nullptr;
	auto* blob = new (storage) PluginBlob();
	blob->total = static_cast<uint32_t>(std::min<size_t>(size, UINT32_MAX));
	packInto(storage, payload, payloadSize, fields, count);
	return blob;
}

void PluginBlob::unref() noexcept {
	if(refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
		this->~PluginBlob();
		::operator delete(this);
	}
}

const void* PluginBlob::payload() const noexcept {
	return reinterpret_cast<const char*>(this) + blobHeader;
}

// ---- events --------------------------------------------------------------------------------------

const PluginEventInfo* pluginEventInfo(int32_t event) noexcept {
	return event > 0 && event < DCAPI2_EV_COUNT ? &eventInfos[event] : nullptr;
}

// ---- epoch ---------------------------------------------------------------------------------------

uint32_t PluginEpoch::enter() noexcept {
	for(;;) {
		const auto slot = index.load(std::memory_order_seq_cst) & 1;
		readers[slot].fetch_add(1, std::memory_order_seq_cst);
		// If a writer flipped the epoch in between, it may have missed this reader: step out and retry.
		if((index.load(std::memory_order_seq_cst) & 1) == slot) return slot;
		readers[slot].fetch_sub(1, std::memory_order_release);
	}
}

void PluginEpoch::synchronize() noexcept {
	const auto old = index.fetch_add(1, std::memory_order_seq_cst) & 1;
	unsigned spins = 0;
	while(readers[old].load(std::memory_order_seq_cst) != 0) {
		if(++spins < 64) std::this_thread::yield();
		else std::this_thread::sleep_for(std::chrono::microseconds(50));
	}
}

// ---- table ---------------------------------------------------------------------------------------

PluginEventTable::PluginEventTable() = default;

PluginEventTable::~PluginEventTable() {
	for(auto& slot: slots) delete slot.list.load();
}

void PluginEventTable::publish(int32_t event, List* replacement) {
	auto& slot = slots[event];
	const auto* old = slot.list.exchange(replacement, std::memory_order_acq_rel);
	size_t interceptors = 0;
	if(replacement) for(auto sub: replacement->subs) if(sub->interceptor) ++interceptors;
	slot.interceptors.store(static_cast<uint32_t>(interceptors), std::memory_order_relaxed);
	slot.count.store(replacement ? static_cast<uint32_t>(replacement->subs.size()) : 0, std::memory_order_relaxed);
	epoch.synchronize();
	delete old;
}

void PluginEventTable::add(PluginSub* sub) {
	std::lock_guard<std::mutex> lock(writers);
	const auto* old = slots[sub->event].list.load(std::memory_order_acquire);
	auto* replacement = new List();
	if(old) replacement->subs = old->subs;
	// Plugins are called in the order they are listed in; within a plugin, in the order it subscribed.
	const auto before = [](const PluginSub* a, const PluginSub* b) {
		return a->session->order != b->session->order ? a->session->order < b->session->order : a->id < b->id;
	};
	replacement->subs.insert(std::upper_bound(replacement->subs.begin(), replacement->subs.end(), sub, before), sub);
	publish(sub->event, replacement);
}

void PluginEventTable::remove(PluginSub* sub) {
	std::lock_guard<std::mutex> lock(writers);
	const auto* old = slots[sub->event].list.load(std::memory_order_acquire);
	if(!old) return;
	auto* replacement = new List();
	for(auto other: old->subs) if(other != sub) replacement->subs.push_back(other);
	if(replacement->subs.size() == old->subs.size()) { delete replacement; return; }
	if(replacement->subs.empty()) { delete replacement; replacement = nullptr; }
	publish(sub->event, replacement);
}

size_t PluginEventTable::collectInterceptors(int32_t event, PluginInterceptorRef* out, size_t capacity) noexcept {
	if(!wantsInterceptors(event)) return 0;
	PluginEpoch::Guard guard(epoch);
	const auto* list = slots[event].list.load(std::memory_order_acquire);
	size_t n = 0;
	if(!list) return 0;
	for(auto sub: list->subs) {
		if(!sub->interceptor || n >= capacity) continue;
		// Announce the call first, then look at the state: a plugin that is stopping sets the state and
		// then waits for the count to reach zero, so one of the two always sees the other.
		sub->running.fetch_add(1, std::memory_order_seq_cst);
		sub->session->inflight.fetch_add(1, std::memory_order_seq_cst);
		if(sub->session->state.load(std::memory_order_seq_cst) != static_cast<int>(PluginState::Running)) {
			sub->running.fetch_sub(1, std::memory_order_seq_cst);
			sub->session->noteIdle(sub->session->inflight.fetch_sub(1, std::memory_order_seq_cst) == 1);
			continue;
		}
		out[n++] = { sub, sub->session, sub->intercept, sub->user };
	}
	return n;
}

void PluginEventTable::release(const PluginInterceptorRef& ref) noexcept {
	ref.sub->running.fetch_sub(1, std::memory_order_acq_rel);
	ref.session->noteIdle(ref.session->inflight.fetch_sub(1, std::memory_order_acq_rel) == 1);
}

// ---- observer queue ------------------------------------------------------------------------------

PluginObserverQueue::PluginObserverQueue(dcapi2_session* owner) : session(owner), shared(std::make_shared<Shared>()) { }

PluginObserverQueue::~PluginObserverQueue() {
	close();
	join(std::chrono::milliseconds(2000));
}

void PluginObserverQueue::setLimits(size_t maxItems, size_t maxBytes) {
	std::lock_guard<std::mutex> lock(shared->m);
	shared->maxItems = maxItems;
	shared->maxBytes = maxBytes;
}

bool PluginObserverQueue::push(PluginBlob* blob, const PluginSub& sub) {
	std::unique_lock<std::mutex> lock(shared->m);
	auto& s = *shared;
	if(s.closed) return false;
	if(s.items.size() >= s.maxItems || s.bytes + blob->size() > s.maxBytes) {
		++s.dropped;
		++s.droppedTotal;
		s.dropFn = sub.observer;
		s.dropUser = sub.user;
		s.dropSub = sub.id;
		// The report is made when the thread next wakes up; make sure it does.
		s.cv.notify_one();
		return false;
	}
	if(!s.started) {
		s.started = true;
		s.done = false;
		auto shared_ = shared;
		auto owner = session;
		try { thread = std::thread([shared_, owner] { run(shared_, owner); }); }
		catch(...) { s.started = false; s.done = true; return false; }
	}
	blob->ref();
	s.bytes += blob->size();
	const bool wake = s.items.empty();
	s.items.push_back({ blob, sub.id, sub.event, sub.observer, sub.user, nullptr });
	lock.unlock();            // the thread would wake up only to wait for this lock
	if(wake) s.cv.notify_one();
	return true;
}

bool PluginObserverQueue::pushTask(std::function<void()> task) {
	std::unique_lock<std::mutex> lock(shared->m);
	auto& s = *shared;
	if(s.closed || s.items.size() >= s.maxItems) return false;
	if(!s.started) {
		s.started = true;
		s.done = false;
		auto shared_ = shared;
		auto owner = session;
		try { thread = std::thread([shared_, owner] { run(shared_, owner); }); }
		catch(...) { s.started = false; s.done = true; return false; }
	}
	const bool wake = s.items.empty();
	s.items.push_back({ nullptr, 0, 0, nullptr, nullptr, std::move(task) });
	lock.unlock();
	if(wake) s.cv.notify_one();
	return true;
}

void PluginObserverQueue::removeSubscription(uint64_t subscriptionId, bool wait) {
	std::unique_lock<std::mutex> lock(shared->m);
	auto& s = *shared;
	for(auto i = s.items.begin(); i != s.items.end();) {
		if(i->blob && i->sub == subscriptionId) {
			s.bytes -= i->blob->size();
			i->blob->unref();
			i = s.items.erase(i);
		} else ++i;
	}
	// A report of lost events goes to the observer that lost one: not to one that has been unsubscribed since
	// (its owner may have freed what the callback uses).
	if(s.dropSub == subscriptionId) {
		s.dropFn = nullptr;
		s.dropUser = nullptr;
		s.dropSub = 0;
	}
	// Not from the callback of that very subscription (a plugin may unsubscribe inside a callback).
	if(wait && std::this_thread::get_id() != s.worker.load()) s.idle.wait_for(lock, std::chrono::seconds(5), [&] { return s.running != subscriptionId; });
}

void PluginObserverQueue::close() {
	std::lock_guard<std::mutex> lock(shared->m);
	auto& s = *shared;
	s.closed = true;
	for(auto& item: s.items) if(item.blob) item.blob->unref();
	s.items.clear();
	s.bytes = 0;
	s.cv.notify_all();
}

void PluginObserverQueue::reopen() {
	std::unique_lock<std::mutex> lock(shared->m);
	auto& s = *shared;
	if(s.started && s.done) {
		// The thread of the last run has ended: collect it, so the next event starts a new one.
		lock.unlock();
		if(thread.joinable()) thread.join();
		lock.lock();
		s.started = false;
	}
	if(s.done) s.closed = false;
}

bool PluginObserverQueue::stuck() const noexcept {
	std::lock_guard<std::mutex> lock(shared->m);
	return shared->closed && shared->started && !shared->done;
}

bool PluginObserverQueue::join(std::chrono::milliseconds timeout) {
	std::unique_lock<std::mutex> lock(shared->m);
	auto& s = *shared;
	if(!s.started) return true;
	if(std::this_thread::get_id() == s.worker.load()) { // called from a callback: the thread ends by itself
		if(thread.joinable()) thread.detach();
		return false;
	}
	if(!s.exited.wait_for(lock, timeout, [&] { return s.done; })) {
		// The callback does not return. The thread keeps the shared state alive; it stays closed, so the
		// plugin cannot be started again in this run.
		if(thread.joinable()) thread.detach();
		return false;
	}
	lock.unlock();
	if(thread.joinable()) thread.join();
	lock.lock();
	s.started = false;
	return true;
}

bool PluginObserverQueue::onDispatcherThread() const noexcept {
	return std::this_thread::get_id() == shared->worker.load();
}

uint64_t PluginObserverQueue::totalDropped() const noexcept {
	std::lock_guard<std::mutex> lock(shared->m);
	return shared->droppedTotal;
}

uint64_t PluginObserverQueue::totalDelivered() const noexcept {
	std::lock_guard<std::mutex> lock(shared->m);
	return shared->delivered;
}

size_t PluginObserverQueue::pending() const noexcept {
	std::lock_guard<std::mutex> lock(shared->m);
	return shared->items.size();
}

void PluginObserverQueue::run(std::shared_ptr<Shared> shared, dcapi2_session* owner) {
	auto& s = *shared;
	std::unique_lock<std::mutex> lock(s.m);
	s.worker.store(std::this_thread::get_id());
	for(;;) {
		s.cv.wait(lock, [&] { return s.closed || !s.items.empty() || s.dropped; });
		if(s.closed) break;
		if(s.dropped && s.items.size() <= s.maxItems / 2) {
			// Events were lost and the queue has room again: tell the plugin.
			dcapi2_dropped_event report {};
			report.size = sizeof(report);
			report.dropped = s.dropped;
			report.total = s.droppedTotal;
			const auto fn = s.dropFn;
			auto* user = s.dropUser;
			s.running = s.dropSub;
			s.dropped = 0;
			lock.unlock();
			if(fn) {
				owner->inflight.fetch_add(1, std::memory_order_acq_rel);
				fn(owner, user, DCAPI2_EV_DROPPED, &report);
				owner->noteIdle(owner->inflight.fetch_sub(1, std::memory_order_acq_rel) == 1);
			}
			lock.lock();
			s.running = 0;
			s.idle.notify_all();
			continue;
		}
		auto item = std::move(s.items.front());
		s.items.pop_front();
		if(item.blob) s.bytes -= item.blob->size();
		s.running = item.sub;
		lock.unlock();
		owner->inflight.fetch_add(1, std::memory_order_acq_rel);
		if(item.task) {
			item.task();
			item.task = nullptr;
		} else {
			item.fn(owner, item.user, item.event, item.blob->payload());
		}
		owner->noteIdle(owner->inflight.fetch_sub(1, std::memory_order_acq_rel) == 1);
		if(item.blob) item.blob->unref();
		lock.lock();
		++s.delivered;
		s.running = 0;
		s.idle.notify_all();
	}
	s.done = true;
	s.worker.store(std::thread::id());
	s.exited.notify_all();
}

} // namespace dcpp
