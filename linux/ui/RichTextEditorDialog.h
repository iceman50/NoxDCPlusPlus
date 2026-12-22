/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// The editor of rich text (win32/dialog/RichTextEditorDlg): the Markdown source of an RTF0 message, buttons that write the
// Markdown for bold, lists, tables and so on, attachments (a file the hub or the user can fetch by its hash), and a preview of
// what the reader will see, with the check that tells whether the text can be sent.

#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QWidget;

namespace nox {

class ChatInput;

class ChatView;

class RichTextEditorDialog : public QDialog {
	Q_OBJECT

public:
	/** `hubUrl` is the hub the text is for; `recipientCid` is the user of a private chat (empty for the chat of a hub): the
	attachments are shared with that user only. `useCaption` is what the button that takes the text says. */
	RichTextEditorDialog(QWidget* parent, const QString& hubUrl, const QString& initialText, const QString& useCaption = QString(),
		const QString& recipientCid = QString());
	~RichTextEditorDialog() override;

	/** The text as it was when "Use" was clicked. */
	QString text() const { return acceptedText; }

	/** Where the text goes when the button is clicked, for a chat that sends it itself: false, with the reason, keeps the editor
	open with the draft. Without one the editor only hands the text back (text()). */
	using SendHandler = std::function<bool (const QString& text, QString& reason)>;
	void setSendHandler(SendHandler handler) { sender = std::move(handler); }

	/** The "RTF..." button of a chat: opens the editor with what is typed in `input` (without the /rtf), and sends what the user
	finishes with, through `send`. What was typed is taken out of the box once it is sent. False when the editor was canceled. */
	static bool editAndSend(QWidget* parent, ChatInput* input, const QString& hubUrl, const QString& recipientCid, SendHandler send);

	/** What the dialog asks and says: a file to attach (empty when canceled), and a problem with an attachment. The real ones
	are the system's dialogs; the self-test puts its own. */
	struct Prompts {
		std::function<QString (QWidget* parent)> chooseFile;
		std::function<void (QWidget* parent, const QString& text)> error;
	};
	static void setPrompts(Prompts prompts);

	QPlainTextEdit* sourceEdit() const { return source; }
	ChatView* previewView() const { return preview; }
	QLabel* validationLabel() const { return validation; }
	QPushButton* useButton() const { return use; }
	/** The button of the builder with this caption ("Bold", "Table", ...); null for none. */
	QPushButton* builderButton(const QString& caption) const;
	/** The text can be sent. */
	bool isReady() const { return ready; }
	/** The attachments that are being prepared (the share hashes them). */
	int pendingAttachments() const;

	/** The button's work, for the self-test too. */
	void useText();
	void attach(bool inlineMedia);
	/** Files that were dropped on the source box. False when they are not taken (no hub, or temporary shares are off). */
	bool dropFiles(const QStringList& files);

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	struct Data;

	void updatePreview();
	void wrapSelection(const QString& before, const QString& after, const QString& placeholder);
	void insertBlock(const QString& block);
	QString selection() const;
	void prepareAttachments(const QStringList& paths, const std::vector<bool>& inlineMedia);
	void showAttachmentError(const QString& message);

	std::unique_ptr<Data> data;
	QPlainTextEdit* source;
	ChatView* preview;
	QLabel* validation;
	QPushButton* use;
	QString acceptedText;
	SendHandler sender;
	bool ready = false;
};

} // namespace nox
