/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// The window that writes a bulletin board post (win32/frames/bbs/BBSPostDlg): the subject and the body of a new thread or of a
// reply, plain or RTF0 Markdown, with the check that the post fits what the board accepts.

#pragma once

#include <QDialog>
#include <QString>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

namespace nox {

class BbsPostDialog : public QDialog {
	Q_OBJECT

public:
	/** `parentTth` is the post that is answered (empty for a new thread); `maxSize` is what the board accepts of a post, in
	bytes. */
	BbsPostDialog(QWidget* parent, const QString& hubUrl, const QString& board, const QString& parentTth, const QString& initialSubject,
		qint64 maxSize);

	/** What was written, once Post was clicked. */
	QString subject() const { return resultSubject; }
	QString body() const { return resultBody; }
	bool richText() const { return resultRichText; }

	QLineEdit* subjectEdit() const { return subjectBox; }
	QPlainTextEdit* bodyEdit() const { return bodyBox; }
	QCheckBox* richTextBox() const { return richBox; }
	QPushButton* editButton() const { return editRich; }
	QPushButton* postButton() const { return post; }
	QLabel* validationLabel() const { return validation; }
	QLabel* boardLabel() const { return boardName; }
	bool isReady() const { return ready; }

	/** The button's work, for the self-test too. */
	void postNow();
	void editRichText();

private:
	void updateState();

	QString hubUrl;
	QString board;
	QString parentTth;
	qint64 maxSize;
	QLabel *boardName, *validation;
	QLineEdit* subjectBox;
	QPlainTextEdit* bodyBox;
	QCheckBox* richBox;
	QPushButton *editRich, *post;
	QString resultSubject, resultBody;
	bool resultRichText = false;
	bool ready = false;
};

} // namespace nox
