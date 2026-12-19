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

// The message outbox (win32/frames/private_chat/MessageOutboxDlg): the private messages that are saved on this computer
// to be sent when the user is back in the hub they were written for, or the direct channel to the user is open. They can
// be canceled, and one that may have been sent can be sent again.

#pragma once

#include <QDialog>
#include <QVector>

#include <functional>

class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTimer;

namespace nox {

class MessageOutboxDialog : public QDialog {
	Q_OBJECT

public:
	explicit MessageOutboxDialog(QWidget* parent = nullptr);
	~MessageOutboxDialog() override;

	/** The queue and the settings as they are now (done every two seconds as well). */
	void refresh();
	/** What the message with this number is called: Pending, Sending, ... */
	static QString stateText(int state);

	/** For the self-test: the number of messages shown, what a cell shows, and the messages asked to be sent again. */
	int rows() const;
	QString cell(int row, int column) const;
	QString status() const;
	QString preview() const;
	void select(qint64 id);
	bool canRemove() const;
	bool canRetry() const;
	QCheckBox* enableBox() const { return enable; }
	/** What the "retry" question is answered with, in place of asking (for the self-test). */
	void setRetryAnswer(std::function<bool()> answer) { retryAnswer = std::move(answer); }
	void remove() { act(false); }
	void retry() { act(true); }

private:
	void selectionChanged();
	qint64 selectedId() const;
	void act(bool retryMessage);

	struct Row {
		qint64 id = 0;
		int state = 0;
		qint64 expires = 0;
		QString text;
	};

	QCheckBox* enable;
	QLabel* statusLabel;
	QTableWidget* list;
	QPlainTextEdit* previewBox;
	QPushButton* removeButton;
	QPushButton* retryButton;
	QTimer* timer;
	QVector<Row> entries;
	bool refreshing = false;
	std::function<bool()> retryAnswer;
};

} // namespace nox
