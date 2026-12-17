/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "stdinc.h"
#include <dcpp/protocol/PeerProtocol.h>

namespace dcpp {

string PeerProtocols::tidy(const string& text, size_t max) {
	string ret;
	for(unsigned char c: text) {
		if(ret.size() >= max) {
			break;
		}
		ret += (c >= 0x20 && c < 0x7f) ? static_cast<char>(c) : '?';
	}
	return ret;
}

PeerProtocol& PeerProtocols::entry(const CID& cid, bool adc) {
	auto i = peers.find(cid);
	if(i == peers.end()) {
		if(peers.size() >= maxPeers) {
			// Forget the one that has been quiet the longest.
			auto oldest = peers.begin();
			for(auto j = peers.begin(); j != peers.end(); ++j) {
				if(j->second.seen < oldest->second.seen) {
					oldest = j;
				}
			}
			peers.erase(oldest);
		}
		i = peers.emplace(cid, PeerProtocol()).first;
	}
	auto& peer = i->second;
	if(peer.adc != adc) {
		// The same user over the other protocol (an NMDC one never has the CID of an ADC one, but be safe): start over.
		peer = PeerProtocol();
		peer.adc = adc;
	}
	peer.seen = std::time(nullptr);
	return peer;
}

void PeerProtocols::setLock(const CID& cid, const string& lock, const string& pk) {
	string name = pk, referrer;
	const auto ref = pk.find("Ref=");
	if(ref != string::npos) {
		name = pk.substr(0, ref);
		referrer = pk.substr(ref + 4);
	}

	std::lock_guard<std::mutex> l(mutex);
	auto& peer = entry(cid, false);
	peer.lock = tidy(lock);
	peer.pk = tidy(name);
	peer.referrer = tidy(referrer);
	// A new connection starts with the lock; what it supports comes after it, and a client that is not an
	// extended one says nothing.
	peer.supports.clear();
}

void PeerProtocols::setSupports(const CID& cid, bool adc, const vector<string>& supports) {
	vector<string> kept;
	for(const auto& feature: supports) {
		if(kept.size() >= maxSupports) {
			break;
		}
		auto tidied = tidy(feature, maxSupport);
		if(!tidied.empty()) {
			kept.push_back(std::move(tidied));
		}
	}

	std::lock_guard<std::mutex> l(mutex);
	entry(cid, adc).supports = std::move(kept);
}

bool PeerProtocols::get(const CID& cid, PeerProtocol& peer) const {
	std::lock_guard<std::mutex> l(mutex);
	auto i = peers.find(cid);
	if(i == peers.end()) {
		return false;
	}
	peer = i->second;
	return true;
}

size_t PeerProtocols::size() const {
	std::lock_guard<std::mutex> l(mutex);
	return peers.size();
}

void PeerProtocols::clear() {
	std::lock_guard<std::mutex> l(mutex);
	peers.clear();
}

} // namespace dcpp
