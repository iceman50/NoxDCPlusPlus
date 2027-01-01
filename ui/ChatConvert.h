/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What a chat message of the core is, as a line of a window. The core's ChatMessage lives only for the length of the
// call that hands it out, and carries the text the way a log would have it ("<nick> text"); the windows keep the
// nick and the text apart.

#pragma once

#include "HubTypes.h"

#include <string>

namespace dcpp { struct ChatMessage; }

namespace nox {

/** The line a message makes: its time, who wrote it, and what, without the "<nick> " or "* nick " the core puts
before the text. `mine` is whether the user wrote it. */
ChatLine chatLine(const dcpp::ChatMessage& message, bool mine);

/** A private message as an event: who it is with (the other party, whoever wrote it), and the line. `hub` is the
hub it came through; `direct` says it came over a direct channel. The nick is filled in by PrivateChats::complete().
The CID is empty for a message that names no other party. */
PmEvent pmEvent(const dcpp::ChatMessage& message, const std::string& hub, bool direct);

} // namespace nox
