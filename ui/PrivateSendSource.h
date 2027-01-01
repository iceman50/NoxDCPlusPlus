/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// Where the interface reads the Private Send transfers from: the core's list, or one that the self-test puts in its place (the
// core's is empty until a contact is on the other side). Shared by the status bar and the Private Send window.

#pragma once

#include <QString>

#include <functional>
#include <vector>

#include <dcpp/transfer/private/DirectTransferManager.h>
#include <dcpp/user/HintedUser.h>

namespace nox {

namespace privatesend {

using View = dcpp::DirectTransferManager::View;

/** The transfers of a contact, or all of them for an empty contact. Nothing when Private Send is not running. */
std::vector<View> snapshot(const dcpp::HintedUser& peer = dcpp::HintedUser());

/** Puts a list in the place of the core's (an empty function brings the core's back). */
void setSnapshotSource(std::function<std::vector<View> (const dcpp::HintedUser&)> source);

/** The contact of a user's CID and the hub that is hinted. */
dcpp::HintedUser peerOf(const QString& cid, const QString& hub);

} // namespace privatesend

} // namespace nox
