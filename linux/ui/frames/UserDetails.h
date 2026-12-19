/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the Users window tells about a user, as lines for a two-column list (win32/frames/users/UserDetails).

#pragma once

#include <QList>
#include <QString>

namespace nox {

namespace userdetails {

struct Line {
	enum Kind {
		/** A title that spans both columns: the user, a hub, what the user's client told. */
		Section,
		/** A bold line inside a section. */
		Subheading,
		/** A label and its value. */
		Field,
		/** A protocol feature and what it means; the meaning is empty for one that is not known. */
		Feature
	};

	Kind kind = Field;
	QString label;
	QString value;

	bool operator==(const Line& other) const {
		return kind == other.kind && label == other.label && value == other.value;
	}
};

typedef QList<Line> Lines;

/** Everything known about the user (by CID in base 32): who they are, what each hub says, what their client said when
it connected, and what is waiting between you. Empty when no hub has the user and nothing is queued. */
Lines collect(const QString& cid);

/** The lines at these positions as plain text, a line each. */
QString toText(const Lines& lines, const QList<int>& positions);

} // namespace userdetails

} // namespace nox
