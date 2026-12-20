/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "PrivateSendSource.h"

#include "Convert.h"

#include <dcpp/hub/ClientManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/user/User.h>

namespace nox {

namespace privatesend {

namespace {

std::function<std::vector<View> (const dcpp::HintedUser&)>& source() {
	static std::function<std::vector<View> (const dcpp::HintedUser&)> value;
	return value;
}

} // namespace

std::vector<View> snapshot(const dcpp::HintedUser& peer) {
	if(source()) {
		return source()(peer);
	}
	if(!dcpp::DirectTransferManager::available()) {
		return std::vector<View>();
	}
	return dcpp::DirectTransferManager::getInstance()->snapshot(peer);
}

void setSnapshotSource(std::function<std::vector<View> (const dcpp::HintedUser&)> value) {
	source() = std::move(value);
}

dcpp::HintedUser peerOf(const QString& cid, const QString& hub) {
	return dcpp::HintedUser(dcpp::ClientManager::getInstance()->getUser(dcpp::CID(ss(cid))), ss(hub));
}

} // namespace privatesend

} // namespace nox
