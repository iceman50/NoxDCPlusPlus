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

// What is done with a magnet link: the dialog that asks (the Windows MagnetDlg) and the small helpers that make and
// check magnet links and hashes.

#pragma once

#include "Core.h"

#include <QDialog>
#include <QString>

#include <dcpp/core/classes/Magnet.h>

class QCheckBox;
class QLineEdit;
class QPushButton;

namespace nox {

namespace magnet {

/** magnet:?xt=urn:tree:tiger:HASH&xl=SIZE&dn=NAME (the size is left out for a negative one). */
QString make(const QString& hash, const QString& file, qint64 size);
/** Whether the text is the 39 letters of a TTH. */
bool isTth(const QString& text);

} // namespace magnet

class MagnetDialog : public QDialog {
	Q_OBJECT

public:
	enum class Action { None, Search, Download };

	/** `hubOnly`: the search is for one hub. `target` is where the file would be saved. */
	MagnetDialog(QWidget* parent, const dcpp::Magnet::Metadata& metadata, const QString& target, bool hubOnly);

	Action action() const { return chosen; }
	QString target() const;
	bool remembered() const;

private:
	void choose(Action action);

	QLineEdit* destination;
	QCheckBox* remember;
	Action chosen = Action::None;
};

} // namespace nox
