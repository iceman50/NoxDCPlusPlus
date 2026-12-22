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

/** What the program tells plugins (events, in PluginManager's typed entry points), how interceptors may
change what passes, and the commands and menu items plugins register. */

#include "stdinc.h"
#include <dcpp/plugins/PluginManager.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <ctime>
#include <thread>

#include <dcpp/connection/UserConnection.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/hub/AdcHub.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/plugins/PluginViews.h>
#include <dcpp/queue/QueueItem.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/util/Util.h>

namespace dcpp {

namespace {

constexpr size_t MaxChatText = 256 * 1024;
constexpr size_t MaxNetBytes = 1024 * 1024;
constexpr uint32_t DefaultNetCap = 64 * 1024;
constexpr size_t MaxDecorateOps = 512;
constexpr size_t MaxUserIds = 1000000;

thread_local int suppressDepth = 0;
thread_local const PluginSub* currentIntercept = nullptr;
thread_local const void* currentCallback = nullptr;

// ---- credentials -----------------------------------------------------------------------------------------

/** Remove what must not reach a plugin that only watches the traffic: the password of the hub, the private ID
(PD) and the key of encrypted UDP replies (KY). Returns true if the line holds such a thing; `out` is the line
without it. */
bool redactNetLine(bool nmdc, const char* data, size_t length, string& out) {
	if(nmdc) {
		static const char prefix[] = "$MyPass ";
		if(length >= sizeof(prefix) - 1 && memcmp(data, prefix, sizeof(prefix) - 1) == 0) {
			out = "$MyPass *";
			return true;
		}
		return false;
	}
	// ADC: parameters are separated by spaces (a space inside a value is written \s).
	const bool password = length >= 5 && memcmp(data, "HPAS ", 5) == 0;
	bool changed = false;
	string result;
	size_t i = 0;
	bool first = true;
	for(;;) {
		size_t j = i;
		while(j < length && data[j] != ' ') ++j;
		const char* token = data + i;
		const size_t size = j - i;
		if(!first && size > 0 && password) {
			result += '*';
			changed = true;
		} else if(!first && size > 2 && ((token[0] == 'P' && token[1] == 'D') || (token[0] == 'K' && token[1] == 'Y'))) {
			result.append(token, 2);
			result += '*';
			changed = true;
		} else {
			result.append(token, size);
		}
		if(j >= length) break;
		result += ' ';
		i = j + 1;
		first = false;
	}
	if(changed) out = std::move(result);
	return changed;
}

// ---- interceptor context ---------------------------------------------------------------------------------

bool allowedLink(const string& url) {
	if(url.empty() || url.size() > 2048 || !validPluginText(url.data(), url.size())) return false;
	for(const auto c: url) {
		if(c == ' ' || c == '"' || c == '\'' || c == '<' || c == '>' || c == '\\' || c == '\t' || c == '\r' || c == '\n') return false;
	}
	const auto colon = url.find(':');
	if(colon == string::npos || colon == 0 || colon > 8) return false;
	string scheme;
	for(size_t i = 0; i < colon; ++i) scheme += static_cast<char>(tolower(static_cast<unsigned char>(url[i])));
	static const char* const allowed[] = { "http", "https", "magnet", "dchub", "nmdcs", "adc", "adcs" };
	for(const auto a: allowed) if(scheme == a) return true;
	return false;
}

bool boundary(const string& text, uint32_t position) noexcept {
	return position == 0 || position >= text.size() || (static_cast<unsigned char>(text[position]) & 0xC0) != 0x80;
}

struct DecorateOp {
	enum Type { Style, Link, Replace } type;
	uint32_t start, end;
	int32_t style;
	uint32_t arg;
	string text;
};

struct InterceptContext : dcapi2_intercept_ctx {
	enum class Kind { Chat, Net, Decorate };

	explicit InterceptContext(Kind kind_, const string* original_ = nullptr, vector<DecorateOp>* ops_ = nullptr) :
		kind(kind_), original(original_), ops(ops_)
	{
		size = sizeof(dcapi2_intercept_ctx);
		reserved = 0;
		set_text = &InterceptContext::setText;
		set_bytes = &InterceptContext::setBytes;
		style = &InterceptContext::setStyle;
		link = &InterceptContext::setLink;
		replace_range = &InterceptContext::replaceRange;
	}

	Kind kind;
	const string* original;
	vector<DecorateOp>* ops;
	string text, bytes;
	bool hasText = false, hasBytes = false;

	static InterceptContext* self(dcapi2_intercept_ctx* ctx) noexcept { return static_cast<InterceptContext*>(ctx); }

	static dcapi2_status setText(dcapi2_intercept_ctx* ctx, dcapi2_str value) {
		try {
			auto* x = self(ctx);
			if(!x || x->kind != Kind::Chat) return DCAPI2_E_TYPE;
			if(value.len && !value.data) return DCAPI2_E_ARG;
			if(value.len > MaxChatText) return DCAPI2_E_LIMIT;
			if(!validPluginText(value.data, value.len)) return DCAPI2_E_ARG;
			x->text.assign(value.data ? value.data : "", value.len);
			x->hasText = true;
			return DCAPI2_OK;
		} catch(...) { return DCAPI2_E_FAIL; }
	}

	static dcapi2_status setBytes(dcapi2_intercept_ctx* ctx, dcapi2_bytes value) {
		try {
			auto* x = self(ctx);
			if(!x || x->kind != Kind::Net) return DCAPI2_E_TYPE;
			if(value.len && !value.data) return DCAPI2_E_ARG;
			if(value.len > MaxNetBytes) return DCAPI2_E_LIMIT;
			x->bytes.assign(reinterpret_cast<const char*>(value.data), value.len);
			x->hasBytes = true;
			return DCAPI2_OK;
		} catch(...) { return DCAPI2_E_FAIL; }
	}

	dcapi2_status checkRange(uint32_t start, uint32_t end) const {
		if(kind != Kind::Decorate || !original || !ops) return DCAPI2_E_TYPE;
		if(start >= end || end > original->size()) return DCAPI2_E_ARG;
		if(!boundary(*original, start) || !boundary(*original, end)) return DCAPI2_E_ARG;
		if(ops->size() >= MaxDecorateOps) return DCAPI2_E_LIMIT;
		return DCAPI2_OK;
	}

	static dcapi2_status setStyle(dcapi2_intercept_ctx* ctx, uint32_t start, uint32_t end, int32_t style, uint32_t arg) {
		try {
			auto* x = self(ctx);
			if(!x) return DCAPI2_E_ARG;
			if(const auto status = x->checkRange(start, end)) return status;
			if(style < DCAPI2_STYLE_BOLD || style > DCAPI2_STYLE_BACKGROUND) return DCAPI2_E_ARG;
			if((style == DCAPI2_STYLE_COLOR || style == DCAPI2_STYLE_BACKGROUND) && arg > 0xFFFFFFu) return DCAPI2_E_ARG;
			x->ops->push_back({ DecorateOp::Style, start, end, style, arg, string() });
			return DCAPI2_OK;
		} catch(...) { return DCAPI2_E_FAIL; }
	}

	static dcapi2_status setLink(dcapi2_intercept_ctx* ctx, uint32_t start, uint32_t end, dcapi2_str url) {
		try {
			auto* x = self(ctx);
			if(!x) return DCAPI2_E_ARG;
			if(const auto status = x->checkRange(start, end)) return status;
			if(url.len && !url.data) return DCAPI2_E_ARG;
			string target(url.data ? url.data : "", url.len);
			if(!allowedLink(target)) return DCAPI2_E_ARG;
			x->ops->push_back({ DecorateOp::Link, start, end, 0, 0, std::move(target) });
			return DCAPI2_OK;
		} catch(...) { return DCAPI2_E_FAIL; }
	}

	static dcapi2_status replaceRange(dcapi2_intercept_ctx* ctx, uint32_t start, uint32_t end, dcapi2_str value) {
		try {
			auto* x = self(ctx);
			if(!x) return DCAPI2_E_ARG;
			if(const auto status = x->checkRange(start, end)) return status;
			if(value.len && !value.data) return DCAPI2_E_ARG;
			if(value.len > 4096 || !validPluginText(value.data, value.len)) return DCAPI2_E_ARG;
			for(const auto& op: *x->ops) {
				if(op.type == DecorateOp::Replace && start < op.end && op.start < end) return DCAPI2_E_ARG;   // overlaps another replacement
			}
			x->ops->push_back({ DecorateOp::Replace, start, end, 0, 0, string(value.data ? value.data : "", value.len) });
			return DCAPI2_OK;
		} catch(...) { return DCAPI2_E_FAIL; }
	}
};

/** Call an interceptor: nothing is held by the host, a plugin that throws is ignored for this call. */
int32_t callIntercept(const PluginInterceptorRef& ref, int32_t event, const void* payload, dcapi2_intercept_ctx* ctx) noexcept {
	const auto* previous = currentIntercept;
	currentIntercept = ref.sub;
	int32_t verdict = DCAPI2_PASS;
	try {
		verdict = ref.fn(ref.session, ref.user, event, payload, ctx);
	} catch(...) {
		verdict = DCAPI2_PASS;
	}
	currentIntercept = previous;
	return verdict;
}

// ---- observers -------------------------------------------------------------------------------------------

/** Give a packed event to every observer of it. */
void deliverBlob(PluginEventTable& table, int32_t event, PluginBlob* blob) noexcept {
	table.forEachObserver(event, [&](PluginSub& sub) {
		if(sub.session->running()) sub.session->queue.push(blob, sub);
	});
}

/** Pack the event once (and only if somebody observes it), and give it to the observers. */
void deliver(PluginEventTable& table, int32_t event, const void* payload, size_t size, const PluginField* fields, size_t count) noexcept {
	if(!table.wants(event)) return;
	PluginBlob* blob = nullptr;
	table.forEachObserver(event, [&](PluginSub& sub) {
		if(!sub.session->running()) return;
		if(!blob) {
			blob = PluginBlob::create(payload, size, fields, count);
			if(!blob) return;
		}
		sub.session->queue.push(blob, sub);
	});
	if(blob) blob->unref();
}

/** Network events: every observer gets as much of the payload as it asked for, and without credentials unless it
holds the capability for them. */
void deliverNet(PluginEventTable& table, int32_t event, const dcapi2_net_event& base, const string& ip,
	const string& encoding, bool nmdc, const char* data, size_t length) noexcept
{
	static const PluginField fields[] = {
		{ static_cast<uint32_t>(offsetof(dcapi2_net_event, ip)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_net_event, encoding)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_net_event, payload)) },
	};
	struct Variant { uint32_t cap; bool raw; PluginBlob* blob; };
	std::vector<Variant> variants;
	string redacted;
	int redaction = 0;     // 0: not looked at yet, 1: nothing to remove, 2: `redacted` holds the line without credentials
	table.forEachObserver(event, [&](PluginSub& sub) {
		if(!sub.session->running()) return;
		const uint32_t cap = sub.maxPayload ? sub.maxPayload : DefaultNetCap;
		if(redaction == 0) redaction = redactNetLine(nmdc, data, length, redacted) ? 2 : 1;
		const bool raw = redaction == 1 || sub.session->has(DCAPI2_CAP_NET_TAP_CREDENTIALS);
		Variant* found = nullptr;
		for(auto& variant: variants) if(variant.cap == cap && variant.raw == raw) { found = &variant; break; }
		if(!found) {
			const char* source = raw ? data : redacted.data();
			const size_t sourceLength = raw ? length : redacted.size();
			const size_t take = std::min<size_t>(sourceLength, cap);
			dcapi2_net_event ev = base;
			if(!raw) ev.flags |= DCAPI2_NETF_REDACTED;
			if(take < sourceLength) ev.flags |= DCAPI2_NETF_TRUNCATED;
			ev.original_len = sourceLength;
			ev.ip = pluginStr(ip);
			ev.encoding = pluginStr(encoding);
			ev.payload = { reinterpret_cast<const uint8_t*>(source), take };
			auto* blob = PluginBlob::create(&ev, sizeof(ev), fields, 3);
			if(!blob) return;
			try { variants.push_back({ cap, raw, blob }); } catch(...) { blob->unref(); return; }
			found = &variants.back();
		}
		sub.session->queue.push(found->blob, sub);
	});
	for(auto& variant: variants) variant.blob->unref();
}

} // namespace

// ---- suppression -----------------------------------------------------------------------------------------

PluginSuppress::PluginSuppress() noexcept { ++suppressDepth; }
PluginSuppress::~PluginSuppress() { --suppressDepth; }
bool PluginSuppress::active() noexcept { return suppressDepth > 0; }

bool pluginInsideIntercept(const PluginSub* sub) noexcept { return currentIntercept == sub; }

// ---- IDs -------------------------------------------------------------------------------------------------

uint64_t PluginManager::hubId(const Client& hub) noexcept { return hub.pluginId; }
uint64_t PluginManager::peerId(const UserConnection& connection) noexcept { return connection.pluginId; }

uint64_t PluginManager::userId(const OnlineUser& user) {
	const auto& cid = user.getUser()->getCID();
	const auto& hub = user.getClient().getHubUrl();
	std::lock_guard<std::mutex> lock(usersMutex);
	auto found = usersByPointer.find(&user);
	if(found != usersByPointer.end()) {
		auto key = usersById.find(found->second);
		if(key != usersById.end() && key->second.cid == cid && key->second.hub == hub) return found->second;
		// The address belongs to another user now (or the entry is gone): forget the old one.
		if(key != usersById.end()) usersById.erase(key);
		usersByPointer.erase(found);
	}
	const auto id = newPluginId(PluginIdKind::User);
	if(usersById.size() < MaxUserIds) {
		usersById.emplace(id, UserKey { cid, hub });
		usersByPointer.emplace(&user, id);
		userIdCount.store(usersById.size(), std::memory_order_relaxed);
	}
	return id;
}

uint64_t PluginManager::userIdOf(const CID& cid, const string& hubUrl) {
	auto* clients = ClientManager::getInstance();
	auto lock = clients->lock();
	const auto* online = clients->findOnlineUserHint(cid, hubUrl);
	return online ? userId(*online) : 0;
}

bool PluginManager::resolveUser(uint64_t id, CID& cid, string& hub) const {
	if(pluginIdKind(id) != PluginIdKind::User) return false;
	std::lock_guard<std::mutex> lock(usersMutex);
	const auto found = usersById.find(id);
	if(found == usersById.end()) return false;
	cid = found->second.cid;
	hub = found->second.hub;
	return true;
}

void PluginManager::forgetUser(const OnlineUser& user) {
	if(userIdCount.load(std::memory_order_relaxed) == 0) return;
	std::lock_guard<std::mutex> lock(usersMutex);
	const auto found = usersByPointer.find(&user);
	if(found == usersByPointer.end()) return;
	usersById.erase(found->second);
	usersByPointer.erase(found);
	userIdCount.store(usersById.size(), std::memory_order_relaxed);
}

// ---- chat ------------------------------------------------------------------------------------------------

bool PluginManager::chatEvent(int32_t event, uint64_t hub, uint64_t user, const string& nick, string& text, uint32_t flags) {
	if(text.size() > MaxChatText) return false;
	dcapi2_chat_event ev {};
	ev.size = sizeof(ev);
	ev.flags = flags;
	ev.hub = hub;
	ev.user = user;
	ev.nick = pluginStr(nick);
	ev.text = pluginStr(text);
	static const PluginField fields[] = {
		{ static_cast<uint32_t>(offsetof(dcapi2_chat_event, nick)) },
		{ static_cast<uint32_t>(offsetof(dcapi2_chat_event, text)) },
	};
	deliver(table, event, &ev, sizeof(ev), fields, 2);

	if(PluginSuppress::active() || !table.wantsInterceptors(event)) return false;
	PluginInterceptorRef refs[PluginEventTable::MaxInterceptors];
	const auto count = table.collectInterceptors(event, refs, PluginEventTable::MaxInterceptors);
	bool consumed = false;
	for(size_t i = 0; i < count; ++i) {
		if(!consumed) {
			InterceptContext ctx(InterceptContext::Kind::Chat);
			ev.text = pluginStr(text);
			const auto verdict = callIntercept(refs[i], event, &ev, &ctx);
			if(verdict == DCAPI2_CONSUME) consumed = true;
			else if(verdict == DCAPI2_REPLACE && ctx.hasText) text = std::move(ctx.text);
		}
		PluginEventTable::release(refs[i]);
	}
	return consumed;
}

bool PluginManager::chat(int32_t event, const Client* hub, const OnlineUser* user, string& text, uint32_t flags) {
	if(shutdown.load(std::memory_order_relaxed) || !table.wants(event)) return false;
	const uint64_t hubValue = hub ? hub->pluginId : (user ? user->getClient().pluginId : 0);
	const uint64_t userValue = user ? userId(*user) : 0;
	const string nick = user ? user->getIdentity().getNick() : (hub ? hub->getMyNick() : string());
	return chatEvent(event, hubValue, userValue, nick, text, flags);
}

bool PluginManager::pm(int32_t event, const HintedUser& user, string& text, uint32_t flags) {
	if(shutdown.load(std::memory_order_relaxed) || !table.wants(event)) return false;
	uint64_t hubValue = 0, userValue = 0;
	string nick;
	{
		auto* manager = ClientManager::getInstance();
		auto lock = manager->lock();
		auto* online = user.hint.empty() ? manager->findOnlineUser(user) : manager->findOnlineUserHint(user);
		if(online) {
			hubValue = online->getClient().pluginId;
			userValue = userId(*online);
			nick = online->getIdentity().getNick();
		}
	}
	return chatEvent(event, hubValue, userValue, nick, text, flags);
}

void PluginManager::decorate(Tagger& tagger, const OnlineUser* from, bool system) {
	if(shutdown.load(std::memory_order_relaxed) || !table.wantsInterceptors(DCAPI2_EV_CHAT_DECORATE) || PluginSuppress::active()) return;
	const string text = tagger.getText();
	if(text.empty() || text.size() > MaxChatText) return;

	PluginInterceptorRef refs[PluginEventTable::MaxInterceptors];
	const auto count = table.collectInterceptors(DCAPI2_EV_CHAT_DECORATE, refs, PluginEventTable::MaxInterceptors);
	if(!count) return;

	const string nick = from ? from->getIdentity().getNick() : string();
	dcapi2_decorate_event ev {};
	ev.size = sizeof(ev);
	ev.flags = system ? DCAPI2_CHATF_SYSTEM : 0u;
	ev.hub = from ? from->getClient().pluginId : 0;
	ev.user = from ? userId(*from) : 0;
	ev.nick = pluginStr(nick);
	ev.text = pluginStr(text);

	vector<DecorateOp> ops;
	for(size_t i = 0; i < count; ++i) {
		InterceptContext ctx(InterceptContext::Kind::Decorate, &text, &ops);
		callIntercept(refs[i], DCAPI2_EV_CHAT_DECORATE, &ev, &ctx);
		PluginEventTable::release(refs[i]);
	}

	// Tags first, at the offsets of the original text; replacements last, the last one first, so that the
	// offsets of the others stay right (the tagger moves the tags that are behind them).
	string tmp;
	for(const auto& op: ops) {
		if(op.type == DecorateOp::Link) {
			tagger.addTag(op.start, op.end, "a", "href=\"" + SimpleXML::escape(op.text, tmp, true) + "\"");
		} else if(op.type == DecorateOp::Style) {
			char color[16];
			switch(op.style) {
			case DCAPI2_STYLE_BOLD: tagger.addTag(op.start, op.end, "b", string()); break;
			case DCAPI2_STYLE_ITALIC: tagger.addTag(op.start, op.end, "i", string()); break;
			case DCAPI2_STYLE_STRIKE: tagger.addTag(op.start, op.end, "span", "id=\"rtfStrike\""); break;
			case DCAPI2_STYLE_CODE: tagger.addTag(op.start, op.end, "span", "id=\"rtfCode\""); break;
			case DCAPI2_STYLE_COLOR:
				snprintf(color, sizeof(color), "%06x", op.arg & 0xFFFFFFu);
				tagger.addTag(op.start, op.end, "span", string("style=\"color: #") + color + ";\"");
				break;
			case DCAPI2_STYLE_BACKGROUND:
				snprintf(color, sizeof(color), "%06x", op.arg & 0xFFFFFFu);
				tagger.addTag(op.start, op.end, "span", string("style=\"background-color: #") + color + ";\"");
				break;
			default: break;
			}
		}
	}
	vector<const DecorateOp*> replacements;
	for(const auto& op: ops) if(op.type == DecorateOp::Replace) replacements.push_back(&op);
	std::sort(replacements.begin(), replacements.end(), [](const DecorateOp* a, const DecorateOp* b) { return a->start > b->start; });
	for(const auto* op: replacements) tagger.replaceText(op->start, op->end, op->text);
}

// ---- network ---------------------------------------------------------------------------------------------

PluginNetVerdict PluginManager::netEvent(int32_t event, dcapi2_net_event& base, const string& ip, const string& encoding,
	const char* data, size_t length, bool nmdc)
{
	deliverNet(table, event, base, ip, encoding, nmdc, data, length);

	PluginNetVerdict verdict;
	if(PluginSuppress::active() || !table.wantsInterceptors(event) || length > MaxNetBytes) return verdict;

	PluginInterceptorRef refs[PluginEventTable::MaxInterceptors];
	const auto count = table.collectInterceptors(event, refs, PluginEventTable::MaxInterceptors);
	if(!count) return verdict;
	string scratch;
	const bool sensitive = redactNetLine(nmdc, data, length, scratch);
	string current;
	const char* bytes = data;
	size_t size = length;
	for(size_t i = 0; i < count; ++i) {
		const bool skip = verdict.action == PluginNetVerdict::Consume ||
			(sensitive && !refs[i].session->has(DCAPI2_CAP_NET_TAP_CREDENTIALS));   // it cannot see credentials, so it cannot change the line
		if(!skip) {
			dcapi2_net_event ev = base;
			ev.original_len = size;
			ev.ip = pluginStr(ip);
			ev.encoding = pluginStr(encoding);
			ev.payload = { reinterpret_cast<const uint8_t*>(bytes), size };
			InterceptContext ctx(InterceptContext::Kind::Net);
			const auto answer = callIntercept(refs[i], event, &ev, &ctx);
			if(answer == DCAPI2_CONSUME) {
				verdict.action = PluginNetVerdict::Consume;
			} else if(answer == DCAPI2_REPLACE && ctx.hasBytes) {
				current = std::move(ctx.bytes);
				bytes = current.data();
				size = current.size();
				verdict.action = PluginNetVerdict::Replace;
			}
		}
		PluginEventTable::release(refs[i]);
	}
	if(verdict.action == PluginNetVerdict::Replace) verdict.data = std::move(current);
	return verdict;
}

PluginNetVerdict PluginManager::hubLine(Client& hub, bool out, const char* data, size_t length, bool binary) {
	const int32_t event = out ? DCAPI2_EV_NET_HUB_OUT : DCAPI2_EV_NET_HUB_IN;
	if(shutdown.load(std::memory_order_relaxed) || !table.wants(event)) return PluginNetVerdict();
	const bool adc = dynamic_cast<const AdcHub*>(&hub) != nullptr;
	const char separator = hub.getSeparator();
	size_t size = length;
	// The terminator of an outgoing message is not part of the line; a replacement gets it back.
	const bool terminated = out && !binary && size > 0 && data[size - 1] == separator;
	if(terminated) --size;

	dcapi2_net_event base {};
	base.size = sizeof(base);
	base.flags = (out ? DCAPI2_NETF_OUT : 0u) | (binary ? DCAPI2_NETF_BINARY : 0u) | (hub.isSecure() ? DCAPI2_NETF_TLS : 0u);
	base.channel = DCAPI2_NET_HUB;
	base.protocol = adc ? DCAPI2_PROTO_ADC : DCAPI2_PROTO_NMDC;
	base.hub = hub.pluginId;
	base.port = static_cast<uint32_t>(std::max(0, Util::toInt(hub.getPort())));
	const string ip = hub.getIp();
	const string encoding = adc ? string("utf-8") : hub.getEncoding();
	auto verdict = netEvent(event, base, ip, encoding, data, size, !adc);
	if(verdict.replaced() && terminated) verdict.data.push_back(separator);
	return verdict;
}

PluginNetVerdict PluginManager::peerLine(UserConnection& connection, bool out, const char* data, size_t length) {
	const int32_t event = out ? DCAPI2_EV_NET_PEER_OUT : DCAPI2_EV_NET_PEER_IN;
	if(shutdown.load(std::memory_order_relaxed) || !table.wants(event)) return PluginNetVerdict();
	const bool nmdc = connection.isSet(UserConnection::FLAG_NMDC);
	const char separator = nmdc ? '|' : '\n';
	size_t size = length;
	const bool terminated = out && size > 0 && data[size - 1] == separator;
	if(terminated) --size;

	dcapi2_net_event base {};
	base.size = sizeof(base);
	base.flags = (out ? DCAPI2_NETF_OUT : 0u) | (connection.isSecure() ? DCAPI2_NETF_TLS : 0u);
	base.channel = DCAPI2_NET_PEER;
	base.protocol = nmdc ? DCAPI2_PROTO_NMDC : DCAPI2_PROTO_ADC;
	base.peer = connection.pluginId;
	base.port = static_cast<uint32_t>(std::max(0, Util::toInt(connection.getPort())));
	const string ip = connection.getRemoteIp();
	const string encoding = nmdc ? connection.getEncoding() : string("utf-8");
	auto verdict = netEvent(event, base, ip, encoding, data, size, nmdc);
	if(verdict.replaced() && terminated) verdict.data.push_back(separator);
	return verdict;
}

PluginNetVerdict PluginManager::udp(bool out, const string& ip, const string& port, const string& data) {
	const int32_t event = out ? DCAPI2_EV_NET_UDP_OUT : DCAPI2_EV_NET_UDP_IN;
	if(shutdown.load(std::memory_order_relaxed) || !table.wants(event)) return PluginNetVerdict();
	bool binary = false;
	for(const auto c: data) {
		const auto u = static_cast<unsigned char>(c);
		if(u < 0x20 && u != '\t' && u != '\n' && u != '\r') { binary = true; break; }
	}
	const bool nmdc = !data.empty() && data[0] == '$';
	dcapi2_net_event base {};
	base.size = sizeof(base);
	base.flags = (out ? DCAPI2_NETF_OUT : 0u) | (binary ? DCAPI2_NETF_BINARY : 0u);
	base.channel = DCAPI2_NET_UDP;
	base.protocol = binary ? DCAPI2_PROTO_UNKNOWN : (nmdc ? DCAPI2_PROTO_NMDC : DCAPI2_PROTO_ADC);
	base.port = static_cast<uint32_t>(std::max(0, Util::toInt(port)));
	return netEvent(event, base, ip, nmdc ? string(Text::systemCharset) : string("utf-8"), data.data(), data.size(), nmdc);
}

// ---- users, hubs, queue, timers --------------------------------------------------------------------------

void PluginManager::userOnline(OnlineUser* user) {
	if(!user || shutdown.load(std::memory_order_relaxed) || !table.wants(DCAPI2_EV_USER_ONLINE)) return;
	PluginUserView view(*user, userId(*user), user->getClient().pluginId);
	if(auto* blob = pluginBlobOf(view)) {
		deliverBlob(table, DCAPI2_EV_USER_ONLINE, blob);
		blob->unref();
	}
}

void PluginManager::userOffline(OnlineUser* user) {
	if(!user) return;
	if(!shutdown.load(std::memory_order_relaxed) && table.wants(DCAPI2_EV_USER_OFFLINE)) {
		PluginUserView view(*user, userId(*user), user->getClient().pluginId);
		if(auto* blob = pluginBlobOf(view)) {
			deliverBlob(table, DCAPI2_EV_USER_OFFLINE, blob);
			blob->unref();
		}
	}
	forgetUser(*user);
}

void PluginManager::on(ClientManagerListener::ClientConnected, Client* client) noexcept {
	if(!client || shutdown.load(std::memory_order_relaxed) || !table.wants(DCAPI2_EV_HUB_ONLINE)) return;
	try {
		PluginHubView view(*client);
		if(auto* blob = pluginBlobOf(view)) {
			deliverBlob(table, DCAPI2_EV_HUB_ONLINE, blob);
			blob->unref();
		}
	} catch(...) { }
}

void PluginManager::on(ClientManagerListener::ClientDisconnected, Client* client) noexcept {
	if(!client || shutdown.load(std::memory_order_relaxed) || !table.wants(DCAPI2_EV_HUB_OFFLINE)) return;
	try {
		PluginHubView view(*client);
		if(auto* blob = pluginBlobOf(view)) {
			deliverBlob(table, DCAPI2_EV_HUB_OFFLINE, blob);
			blob->unref();
		}
	} catch(...) { }
}

namespace {
void queueEvent(PluginEventTable& table, int32_t event, QueueItem* item, const string& source = string()) noexcept {
	if(!item || !table.wants(event)) return;
	try {
		PluginQueueView view(*item, source);
		if(auto* blob = pluginBlobOf(view)) {
			deliverBlob(table, event, blob);
			blob->unref();
		}
	} catch(...) { }
}
}

void PluginManager::on(QueueManagerListener::Added, QueueItem* item) noexcept {
	if(!shutdown.load(std::memory_order_relaxed)) queueEvent(table, DCAPI2_EV_QUEUE_ADDED, item);
}

void PluginManager::on(QueueManagerListener::Moved, QueueItem* item, const string& source) noexcept {
	if(!shutdown.load(std::memory_order_relaxed)) queueEvent(table, DCAPI2_EV_QUEUE_MOVED, item, source);
}

void PluginManager::on(QueueManagerListener::Removed, QueueItem* item) noexcept {
	if(!shutdown.load(std::memory_order_relaxed)) queueEvent(table, DCAPI2_EV_QUEUE_REMOVED, item);
}

void PluginManager::on(QueueManagerListener::Finished, QueueItem* item, const string&, int64_t) noexcept {
	if(!shutdown.load(std::memory_order_relaxed)) queueEvent(table, DCAPI2_EV_QUEUE_FINISHED, item);
}

void PluginManager::on(TimerManagerListener::Second, uint64_t tick) noexcept {
	if(shutdown.load(std::memory_order_relaxed)) return;
	try { housekeeping(tick); } catch(...) { }
	if(!table.wants(DCAPI2_EV_TIMER_SECOND)) return;
	dcapi2_timer_event ev {};
	ev.size = sizeof(ev);
	ev.tick = tick;
	ev.utc = static_cast<uint64_t>(time(nullptr));
	deliver(table, DCAPI2_EV_TIMER_SECOND, &ev, sizeof(ev), nullptr, 0);
}

void PluginManager::on(TimerManagerListener::Minute, uint64_t tick) noexcept {
	if(shutdown.load(std::memory_order_relaxed) || !table.wants(DCAPI2_EV_TIMER_MINUTE)) return;
	dcapi2_timer_event ev {};
	ev.size = sizeof(ev);
	ev.tick = tick;
	ev.utc = static_cast<uint64_t>(time(nullptr));
	deliver(table, DCAPI2_EV_TIMER_MINUTE, &ev, sizeof(ev), nullptr, 0);
}

void PluginManager::housekeeping(uint64_t tick) {
	const auto* current = snapshot.load(std::memory_order_acquire);
	if(!current) return;
	const bool flush = (seconds.fetch_add(1, std::memory_order_relaxed) + 1) % 5 == 0;
	for(const auto* entry: current->list) {
		auto& session = *const_cast<dcapi2_session*>(entry);
		if(session.currentState() != PluginState::Running) continue;
		// A plugin that has run for 15 seconds did not crash the program while starting.
		if(session.markerWritten.load() && tick - session.startedAt.load() > 15000) {
			session.markerWritten = false;
			try { File::deleteFile(markerPath(session)); } catch(...) { }
		}
		if(flush && session.config && session.config->dirty()) session.config->flush();
	}
}

void PluginManager::notifyConfigChanged(dcapi2_session& session, const vector<string>& keys) {
	if(shutdown.load(std::memory_order_relaxed) || !table.wants(DCAPI2_EV_CONFIG_CHANGED)) return;
	static const PluginField fields[] = { { static_cast<uint32_t>(offsetof(dcapi2_config_event, key)) } };
	// One event per key (up to 16); more than that is told as one change of "" (several keys).
	const bool several = keys.size() > 16;
	const size_t count = several ? 1 : keys.size();
	for(size_t i = 0; i < count; ++i) {
		const string key = several ? string() : keys[i];
		dcapi2_config_event ev {};
		ev.size = sizeof(ev);
		ev.key = pluginStr(key);
		auto* blob = PluginBlob::create(&ev, sizeof(ev), fields, 1);
		if(!blob) return;
		table.forEachObserver(DCAPI2_EV_CONFIG_CHANGED, [&](PluginSub& sub) {
			if(sub.session == &session && session.running()) session.queue.push(blob, sub);
		});
		blob->unref();
	}
}

// ---- the interface ---------------------------------------------------------------------------------------

void PluginManager::replayState(PluginSub& sub) {
	if(sub.interceptor || sub.event != DCAPI2_EV_UI_READY || !uiIsReady.load()) return;
	dcapi2_ui_event ev {};
	ev.size = sizeof(ev);
	ev.flags = uiNativeFlags;
	if(auto* blob = PluginBlob::create(&ev, sizeof(ev), nullptr, 0)) {
		sub.session->queue.push(blob, sub);
		blob->unref();
	}
}

void PluginManager::setUiHost(PluginUiHost* host) {
	uiNativeFlags = host ? host->nativeFlags() : 0;
	uiHost.store(host);
}

void PluginManager::uiReady() {
	if(uiIsReady.exchange(true)) return;
	dcapi2_ui_event ev {};
	ev.size = sizeof(ev);
	ev.flags = uiNativeFlags;
	deliver(table, DCAPI2_EV_UI_READY, &ev, sizeof(ev), nullptr, 0);
}

vector<PluginMenuItem> PluginManager::menuItems(int menu) const {
	vector<PluginMenuItem> items;
	std::lock_guard<std::mutex> lock(menusMutex);
	for(const auto& entry: menus) {
		const auto& record = *entry.second;
		if(record.removed.load() || record.item.menu != menu || !record.session->running()) continue;
		items.push_back(record.item);
	}
	return items;
}

bool PluginManager::activateMenuItem(uint64_t id, uint64_t hub, uint64_t user) {
	std::shared_ptr<MenuRecord> record;
	{
		std::lock_guard<std::mutex> lock(menusMutex);
		const auto found = menus.find(id);
		if(found == menus.end()) return false;
		record = found->second;
	}
	auto* session = record->session;
	// Count the call before looking at the state: a plugin that is stopping waits for the count.
	session->inflight.fetch_add(1, std::memory_order_seq_cst);
	record->running.fetch_add(1, std::memory_order_seq_cst);
	bool ran = false;
	if(session->running() && !record->removed.load()) {
		dcapi2_menu_ctx ctx {};
		ctx.size = sizeof(ctx);
		ctx.item = id;
		ctx.hub = hub;
		ctx.user = user;
		const auto* previous = currentCallback;
		currentCallback = record.get();
		try { record->fn(session, record->user, &ctx); } catch(...) { }
		currentCallback = previous;
		ran = true;
	}
	record->running.fetch_sub(1, std::memory_order_seq_cst);
	session->noteIdle(session->inflight.fetch_sub(1, std::memory_order_seq_cst) == 1);
	return ran;
}

void PluginManager::removeMenuRecord(const std::shared_ptr<MenuRecord>& record, std::chrono::steady_clock::time_point until) {
	record->removed = true;
	{
		std::lock_guard<std::mutex> lock(menusMutex);
		menus.erase(record->item.id);
	}
	// Do not return while the callback is running on another thread: the plugin may free what it uses.
	const int own = currentCallback == record.get() ? 1 : 0;
	while(record->running.load() > own && std::chrono::steady_clock::now() < until) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

// ---- commands --------------------------------------------------------------------------------------------

std::shared_ptr<PluginManager::CommandRecord> PluginManager::findCommand(const string& name) const {
	std::lock_guard<std::mutex> lock(commandsMutex);
	const auto found = commands.find(name);
	return found == commands.end() ? nullptr : found->second;
}

vector<PluginManager::CommandInfo> PluginManager::commandList() const {
	vector<CommandInfo> list;
	std::lock_guard<std::mutex> lock(commandsMutex);
	for(const auto& entry: commands) {
		if(entry.second->removed.load()) continue;
		list.push_back({ entry.second->name, entry.second->help, entry.second->session->name });
	}
	return list;
}

void PluginManager::removeCommandRecord(const std::shared_ptr<CommandRecord>& record, std::chrono::steady_clock::time_point until) {
	record->removed = true;
	{
		std::lock_guard<std::mutex> lock(commandsMutex);
		const auto found = commands.find(record->name);
		if(found != commands.end() && found->second == record) commands.erase(found);
	}
	const int own = currentCallback == record.get() ? 1 : 0;
	while(record->running.load() > own && std::chrono::steady_clock::now() < until) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

bool PluginManager::runCommand(const string& line, uint64_t hub, uint64_t user) {
	if(shutdown.load(std::memory_order_relaxed) || line.size() < 2 || line[0] != '/') return false;
	{
		std::lock_guard<std::mutex> lock(commandsMutex);
		if(commands.empty()) return false;
	}
	size_t end = 1;
	while(end < line.size() && line[end] != ' ' && line[end] != '\t' && line[end] != '\r' && line[end] != '\n') ++end;
	string name = line.substr(1, end - 1);
	if(name.empty() || name.size() > 32) return false;
	for(auto& c: name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
	auto record = findCommand(name);
	if(!record || record->removed.load()) return false;

	size_t begin = end;
	while(begin < line.size() && (line[begin] == ' ' || line[begin] == '\t')) ++begin;
	size_t last = line.size();
	while(last > begin && (line[last - 1] == ' ' || line[last - 1] == '\t' || line[last - 1] == '\r' || line[last - 1] == '\n')) --last;
	const string args = line.substr(begin, last - begin);

	auto* session = record->session;
	session->inflight.fetch_add(1, std::memory_order_seq_cst);
	record->running.fetch_add(1, std::memory_order_seq_cst);
	bool ran = false;
	if(session->running() && !record->removed.load()) {
		dcapi2_command_ctx ctx {};
		ctx.size = sizeof(ctx);
		ctx.hub = hub;
		ctx.user = user;
		ctx.name = pluginStr(name);
		ctx.args = pluginStr(args);
		const auto* previous = currentCallback;
		currentCallback = record.get();
		try { record->fn(session, record->user, &ctx); } catch(...) { }
		currentCallback = previous;
		ran = true;
	}
	record->running.fetch_sub(1, std::memory_order_seq_cst);
	session->noteIdle(session->inflight.fetch_sub(1, std::memory_order_seq_cst) == 1);
	return ran;
}

bool PluginManager::onChatCommand(Client* client, const string& line) {
	return runCommand(line, client ? client->pluginId : 0, 0);
}

bool PluginManager::onChatCommandPM(const HintedUser& user, const string& line) {
	{
		std::lock_guard<std::mutex> lock(commandsMutex);
		if(commands.empty()) return false;
	}
	uint64_t hub = 0, id = 0;
	{
		auto* manager = ClientManager::getInstance();
		auto lock = manager->lock();
		auto* online = user.hint.empty() ? manager->findOnlineUser(user) : manager->findOnlineUserHint(user);
		if(online) {
			hub = online->getClient().pluginId;
			id = userId(*online);
		}
	}
	return runCommand(line, hub, id);
}

} // namespace dcpp
