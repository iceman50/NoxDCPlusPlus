/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// The Private Send window of one contact (win32/frames/private_transfer/PrivateSendDlg): the files offered to the contact and by
// the contact, with the buttons to send, accept, decline, pause, resume and cancel them, and the details that tell whether the
// contact is the one it claims to be (the fingerprints).

#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;
class QStackedWidget;
class QTreeWidget;
class QWidget;

namespace nox {

class PrivateSendDialog : public QDialog {
	Q_OBJECT

public:
	/** `cid` and `hub` are the contact; `transfer` is the id of the offer to show chosen (the one the status bar was clicked for). */
	PrivateSendDialog(QWidget* parent, const QString& cid, const QString& hub, const QString& transfer = QString());
	~PrivateSendDialog() override;

	/** What the dialog asks and says. The real ones are the system's dialogs; the self-test puts its own. Each returns
	what the user chose: a file, a place to save (empty for none), a yes, or what the two boxes of the fingerprint question hold
	(nothing when canceled). */
	struct Prompts {
		std::function<QString (QWidget* parent)> chooseFile;
		std::function<QString (QWidget* parent, const QString& title, const QString& suggested)> saveAs;
		std::function<bool (QWidget* parent, const QString& title, const QString& text)> confirm;
		std::function<void (QWidget* parent, const QString& text)> error;
		std::function<QStringList (QWidget* parent)> verify;
	};
	static void setPrompts(Prompts prompts);

	QPushButton* sendButton() const { return send; }
	QPushButton* addContactButton() const { return addContact; }
	QPushButton* detailsButton() const { return details; }
	QPushButton* primaryButton() const { return primary; }
	QPushButton* secondaryButton() const { return secondary; }
	QPushButton* clearButton() const { return clear; }
	QPushButton* closeButton() const { return close; }
	QPushButton* compareButton() const { return compare; }
	QPushButton* forgetButton() const { return forget; }
	QTreeWidget* table() const { return list; }
	/** What the list says while it is empty. */
	QLabel* emptyLabel() const { return empty; }
	QLabel* readinessLabel() const { return readiness; }
	QLabel* statisticsLabel() const { return statistics; }
	QLabel* locationLabel() const { return location; }
	QLabel* noteLabel() const { return note; }
	QWidget* detailsWidget() const { return detailsBox; }
	QLineEdit* ownCid() const { return identity; }
	QLineEdit* ownFingerprint() const { return fingerprint; }
	/** The transfers shown: how many, and the id of one (in the order of the table). */
	int rowCount() const;
	QString rowId(int row) const;

	/** Reads the state again: the readiness, the buttons and the table (a timer does it every second). */
	void refresh();
	/** The buttons' work, for the self-test too. */
	void sendFile();
	void primaryAction();
	void secondaryAction();
	void verifyContact();
	void forgetContact();
	void clearFinished();
	void toggleDetails();

private:
	struct Data;

	void act(const std::function<void ()>& action);
	void updateActions();
	void say(const QString& text);

	std::unique_ptr<Data> data;
	QStackedWidget* pages;
	QTreeWidget* list;
	QLabel *note, *readiness, *statistics, *location, *empty;
	QWidget* detailsBox;
	QLineEdit *identity, *fingerprint;
	QPushButton *send, *addContact, *details, *primary, *secondary, *clear, *close, *compare, *forget;
	QTimer* timer;
};

} // namespace nox
