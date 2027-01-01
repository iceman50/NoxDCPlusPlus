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

#pragma once

#include <QDialog>

class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

namespace nox {

class Updates;

/** Says that there is a new version, and gets it when the user wants it. It is no question that has to be answered: the program goes on behind it. */
class UpdateDialog : public QDialog {
	Q_OBJECT

public:
	/** `updates` has found one. */
	UpdateDialog(Updates& updates, QWidget* parent);
	~UpdateDialog() override;

Q_SIGNALS:
	/** The user wants it installed now: the program closes for that. */
	void install();
	/** The user wants to read about it. */
	void openPage(const QString& address);

private:
	void start();
	void showProgress(qint64 done, qint64 size);
	void finish(const QString& error);

	Updates& updates;
	QLabel* text;
	QLabel* state;
	QProgressBar* bar;
	QPushButton* go;
	QPushButton* skip;
	QPushButton* later;
};

} // namespace nox
