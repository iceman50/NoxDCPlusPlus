/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef DCPLUSPLUS_DCPP_PEER_PROTOCOL_H
#define DCPLUSPLUS_DCPP_PEER_PROTOCOL_H

#include <ctime>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <dcpp/user/CID.h>

namespace dcpp {

using std::string;
using std::vector;

/** What a user's client told us about itself when it last connected to us, or we to it. It is kept while the
 * program runs. Everything in it is the other side's word, so it is shortened and made printable. */
struct PeerProtocol {
	/** True for the ADC protocol, false for NMDC. */
	bool adc = false;
	/** The $Lock and the Pk of an NMDC user's client, which is often the name of the client and its version. */
	string lock;
	string pk;
	/** The hub that the user's client says sent it to us (the Ref= that clients add to the Pk), if it says. */
	string referrer;
	/** The features of the user's SUP, without the "AD" that adds each, or of its $Supports. */
	vector<string> supports;
	/** When it was last heard. */
	time_t seen = 0;
};

/** The PeerProtocol of every user whose client has connected to us. A small number is kept: the oldest go first. */
class PeerProtocols {
public:
	static constexpr size_t maxPeers = 2048;
	static constexpr size_t maxText = 128;
	static constexpr size_t maxSupports = 64;
	static constexpr size_t maxSupport = 32;

	/** The $Lock and the Pk of an NMDC connection. A "Ref=" at the end of the Pk is the hub that sent the user. */
	void setLock(const CID& cid, const string& lock, const string& pk);
	/** The features that a connection announced; replaces the earlier ones of that protocol. */
	void setSupports(const CID& cid, bool adc, const vector<string>& supports);

	/** False when nothing is known about the user. */
	bool get(const CID& cid, PeerProtocol& peer) const;
	size_t size() const;
	void clear();

	/** Printable ASCII only and at most `max` characters; the rest is cut off. */
	static string tidy(const string& text, size_t max = maxText);

private:
	PeerProtocol& entry(const CID& cid, bool adc);

	mutable std::mutex mutex;
	std::unordered_map<CID, PeerProtocol> peers;
};

} // namespace dcpp

#endif
