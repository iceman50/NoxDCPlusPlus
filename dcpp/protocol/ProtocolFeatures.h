/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef DCPLUSPLUS_DCPP_PROTOCOL_FEATURES_H
#define DCPLUSPLUS_DCPP_PROTOCOL_FEATURES_H

#include <string>
#include <vector>

namespace dcpp {

using std::string;
using std::vector;

/** What this program says it supports, to hubs and to other users, in one place: what is sent and what the chat
 * reports tell about it can't differ. The lists follow the current settings. Names of the ADC protocol come
 * without the "AD" that adds each of them in a SUP. */
class ProtocolFeatures {
public:
	typedef vector<string> List;

	/** The SUP that goes to an ADC hub. */
	static List adcHub();
	/** The SU of our INF to an ADC hub, for a connection with these properties. */
	static List adcInfo(bool secureHub, bool activeV4, bool activeV6, bool natTraversal);
	/** The same as it is for a hub that the settings give no reason to treat in a special way. */
	static List adcInfoTypical();
	/** The SUP that goes to an ADC user. */
	static List adcClient(bool privateTransferSecure);
	/** The $Supports that goes to an NMDC hub. */
	static List nmdcHub();
	/** The $Supports that goes to an NMDC user; `channel` is a connection for private messages. */
	static List nmdcClient(bool channel);

	/** The $Lock and the Pk of this program, as NMDC users get them (the Pk without what a connection adds). */
	static string nmdcLock();
	static string nmdcPk();

	/** What a feature of the protocols means, in a few words; empty for one that is not known. */
	static string describe(const string& feature);

	static string join(const List& list, const char* separator = " ");
};

} // namespace dcpp

#endif
