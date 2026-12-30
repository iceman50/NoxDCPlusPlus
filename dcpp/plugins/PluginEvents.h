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

/**
 * The event machinery of the plugin API: packed copies of events, the table of subscriptions that the
 * hub, peer and chat code asks "does anybody listen?", and the queue and thread that deliver events to
 * a plugin's observers.
 */

#ifndef DCPLUSPLUS_DCPP_PLUGIN_EVENTS_H
#define DCPLUSPLUS_DCPP_PLUGIN_EVENTS_H

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <dcpp/core/thread/ThreadId.h>
#include <dcpp/plugins/dcapi2.h>

namespace dcpp {

using std::string;

/** Where a dcapi2_str or dcapi2_bytes sits in an event struct, so a copy can be packed into one block. */
struct PluginField {
	uint32_t offset;
};

/** An immutable, reference-counted copy of an event: the struct and the data its strings point to, in one
allocation. Several observers share one copy; the pointers inside stay valid for as long as it lives. */
class PluginBlob {
public:
	/** Bytes the struct and the data of its fields need (what a plugin's buffer must hold). */
	static size_t bodySize(const void* payload, size_t payloadSize, const PluginField* fields, size_t count) noexcept;
	/** Pack the struct and the data of its fields into storage (8-aligned, bodySize bytes) the caller provides;
	the pointers in the copy point into that storage. */
	static void packBody(void* body, const void* payload, size_t payloadSize, const PluginField* fields,
		size_t count) noexcept;
	/** Bytes needed for a block with its header (bodySize plus the header). */
	static size_t packedSize(const void* payload, size_t payloadSize, const PluginField* fields, size_t count) noexcept;
	/** Pack into storage the caller provides (at least packedSize bytes, 8-aligned). The pointers in the
	copy point into that storage. */
	static void packInto(void* storage, const void* payload, size_t payloadSize, const PluginField* fields,
		size_t count) noexcept;
	/** Pack into a new reference-counted block (one reference). Returns null if memory is short. */
	static PluginBlob* create(const void* payload, size_t payloadSize, const PluginField* fields, size_t count) noexcept;

	void ref() noexcept { refs.fetch_add(1, std::memory_order_relaxed); }
	void unref() noexcept;
	const void* payload() const noexcept;
	size_t size() const noexcept { return total; }

private:
	PluginBlob() = default;
	std::atomic<uint32_t> refs { 1 };
	uint32_t total = 0;
};

/** The event kinds as the dispatcher sees them. */
struct PluginEventInfo {
	const char* name;
	uint64_t observeCapability;     // needed to observe (0: none)
	uint64_t interceptCapability;   // needed to intercept (0: the event cannot be intercepted)
	bool interceptOnly;             // chat.decorate
};
const PluginEventInfo* pluginEventInfo(int32_t event) noexcept;

/** One subscription of a plugin to an event. */
struct PluginSub {
	uint64_t id = 0;
	dcapi2_session* session = nullptr;
	int32_t event = 0;
	bool interceptor = false;
	dcapi2_observer_fn observer = nullptr;
	dcapi2_intercept_fn intercept = nullptr;
	void* user = nullptr;
	uint32_t maxPayload = 0;          // observers of network events: the bytes of payload they want
	std::atomic<int> running { 0 };   // interceptor calls in progress
};

/** Whether the calling thread is inside a call of this interceptor (a plugin may unsubscribe from within it). */
bool pluginInsideIntercept(const PluginSub* sub) noexcept;

/** A grace period for readers, so a subscription list can be replaced without a lock on the reading side.
A reader announces itself in one of two counters chosen by the current epoch; a writer flips the epoch and
waits for the old counter to drain. Readers that start later use the new list. */
class PluginEpoch {
public:
	class Guard {
	public:
		explicit Guard(PluginEpoch& owner) noexcept : epoch(owner), slot(owner.enter()) { }
		~Guard() { epoch.readers[slot].fetch_sub(1, std::memory_order_release); }
		Guard(const Guard&) = delete;
		Guard& operator=(const Guard&) = delete;
	private:
		PluginEpoch& epoch;
		uint32_t slot;
	};
	/** Wait until every reader that might still see data published before this call has left. */
	void synchronize() noexcept;

private:
	uint32_t enter() noexcept;
	std::atomic<uint32_t> index { 0 };
	std::atomic<int64_t> readers[2] { { 0 }, { 0 } };
};

/** What an interceptor call needs to be made after the epoch guard is gone. */
struct PluginInterceptorRef {
	PluginSub* sub;
	dcapi2_session* session;
	dcapi2_intercept_fn fn;
	void* user;
};

/** The subscriptions of all plugins, indexed by event. Asking whether anybody listens is one atomic load. */
class PluginEventTable {
public:
	static constexpr size_t MaxInterceptors = 16;

	PluginEventTable();
	~PluginEventTable();

	/** Somebody (observer or interceptor) listens. */
	bool wants(int32_t event) const noexcept {
		return event > 0 && event < DCAPI2_EV_COUNT && slots[event].count.load(std::memory_order_relaxed) != 0;
	}
	bool wantsInterceptors(int32_t event) const noexcept {
		return event > 0 && event < DCAPI2_EV_COUNT && slots[event].interceptors.load(std::memory_order_relaxed) != 0;
	}
	size_t interceptorCount(int32_t event) const noexcept {
		return event > 0 && event < DCAPI2_EV_COUNT ? slots[event].interceptors.load(std::memory_order_relaxed) : 0;
	}

	/** Publish a subscription. The caller keeps ownership of the object, which must stay alive until remove(). */
	void add(PluginSub* sub);
	/** Unpublish. When it returns no reader can reach the subscription any more. */
	void remove(PluginSub* sub);

	/** Call f(sub) for every observer of the event. f runs inside the grace period: it must not call into a
	plugin or wait for anything. */
	template<class F> void forEachObserver(int32_t event, F&& f) {
		if(!wants(event)) return;
		PluginEpoch::Guard guard(epoch);
		const auto* list = slots[event].list.load(std::memory_order_acquire);
		if(!list) return;
		for(auto sub: list->subs) if(!sub->interceptor) f(*sub);
	}

	/** Collect the interceptors of an event, in order, and mark each one running (and its plugin busy) so that
	a plugin stopping waits for the call. The caller calls each, then release()s it. */
	size_t collectInterceptors(int32_t event, PluginInterceptorRef* out, size_t capacity) noexcept;
	static void release(const PluginInterceptorRef& ref) noexcept;

private:
	struct List { std::vector<PluginSub*> subs; };
	struct Slot {
		std::atomic<uint32_t> count { 0 };
		std::atomic<uint32_t> interceptors { 0 };
		std::atomic<const List*> list { nullptr };
	};
	void publish(int32_t event, List* replacement);

	Slot slots[DCAPI2_EV_COUNT];
	PluginEpoch epoch;
	std::mutex writers;
};

/** The events waiting for the observers of one plugin, and the thread that delivers them one at a time. */
class PluginObserverQueue {
public:
	explicit PluginObserverQueue(dcapi2_session* owner);
	~PluginObserverQueue();

	void setLimits(size_t maxItems, size_t maxBytes);
	/** Queue an event for an observer. Takes a reference of the blob. False if it was dropped (queue full or closed). */
	bool push(PluginBlob* blob, const PluginSub& sub);
	/** Queue work to run on the dispatcher thread, in order with the events (HTTP results). It does not count
	against the byte limit. False if the queue is closed or has too many items. */
	bool pushTask(std::function<void()> task);
	/** Discard what is queued for a subscription. With wait, also wait for a call of it that is running (not from its
	own callback): a plugin that unsubscribes is held until its callback has returned, for at most five seconds. The host
	does not wait here when it stops a plugin: it waits for every callback together, and only for a limited time. */
	void removeSubscription(uint64_t subscriptionId, bool wait = true);
	/** Stop accepting, drop what is queued, let the running callback finish. */
	void close();
	/** Wait for the thread to end. After the timeout the thread is detached and false is returned. */
	bool join(std::chrono::milliseconds timeout);
	/** Accept events again after close() (a plugin started again). */
	void reopen();
	/** The queue was closed but its thread is still inside a callback (it was detached): the plugin cannot be
	started again in this run. */
	bool stuck() const noexcept;

	bool onDispatcherThread() const noexcept;
	uint64_t totalDropped() const noexcept;
	uint64_t totalDelivered() const noexcept;
	size_t pending() const noexcept;

private:
	struct Item { PluginBlob* blob; uint64_t sub; int32_t event; dcapi2_observer_fn fn; void* user; std::function<void()> task; };
	struct Shared {
		std::mutex m;
		std::condition_variable cv, idle, exited;
		std::deque<Item> items;
		size_t bytes = 0, maxItems = 20000, maxBytes = 8u << 20;
		uint64_t running = 0;                 // the subscription whose callback is running (0: none)
		std::atomic<ThreadId> worker { ThreadId() };   // the dispatcher thread; read by other threads without the lock
		bool closed = false, started = false, done = true;
		uint64_t dropped = 0, droppedTotal = 0, delivered = 0;
		dcapi2_observer_fn dropFn = nullptr;  // where to report drops: the observer that lost an event
		void* dropUser = nullptr;
		uint64_t dropSub = 0;
	};
	static void run(std::shared_ptr<Shared> shared, dcapi2_session* owner);

	dcapi2_session* session;
	std::shared_ptr<Shared> shared;
	std::thread thread;
};

} // namespace dcpp

#endif
