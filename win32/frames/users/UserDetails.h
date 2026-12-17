/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef DCPLUSPLUS_WIN32_USER_DETAILS_H
#define DCPLUSPLUS_WIN32_USER_DETAILS_H

#include <dcpp/user/User.h>
#include <dwt/tstring.h>

#include <vector>

/** What the Users window tells about a user, as lines for a two-column list. */
namespace UserDetails {

struct Line {
	enum Kind {
		/** A title that spans both columns: the user, a hub, what the user's client told. */
		SECTION,
		/** A bold line inside a section. */
		SUBHEADING,
		/** A label and its value. */
		FIELD,
		/** A protocol feature and what it means; the meaning is empty for one that isn't known. */
		FEATURE
	};

	Kind kind = FIELD;
	dwt::tstring label;
	dwt::tstring value;

	bool operator==(const Line& other) const {
		return kind == other.kind && label == other.label && value == other.value;
	}
};

typedef std::vector<Line> Lines;

/** Everything known about the user: who they are, what each hub says, what their client said when it
 * connected, and what is waiting between you. Empty when no hub has the user and nothing is queued. */
Lines collect(const dcpp::UserPtr& user);

/** The lines at these positions as plain text, a line each. */
dwt::tstring toText(const Lines& lines, const std::vector<size_t>& positions);

}

#endif
