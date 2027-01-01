/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "RichTextEditorDialog.h"

#include "ChatInput.h"
#include "ChatView.h"
#include "FileDialogs.h"
#include "theme/Appearance.h"
#include "Convert.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QTextCursor>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <optional>

#include <dcpp/message/RichText.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace {

RichTextEditorDialog::Prompts& prompts() {
	static RichTextEditorDialog::Prompts value;
	return value;
}

QString prefixLines(const QString& text, const QString& prefix, bool numbered = false) {
	QString result;
	int line = 1;
	result += numbered ? QString::number(line++) + QStringLiteral(". ") : prefix;
	for(int i = 0; i < text.size(); ++i) {
		result += text[i];
		if(text[i] == QLatin1Char('\n') && i + 1 < text.size()) {
			result += numbered ? QString::number(line++) + QStringLiteral(". ") : prefix;
		}
	}
	return result;
}

/** ADC has one kind of line end. */
void normalizeAdcLineEndings(std::string& text) {
	for(size_t i = 0; i < text.size(); ++i) {
		if(text[i] != '\r') {
			continue;
		}
		if(i + 1 < text.size() && text[i + 1] == '\n') {
			text.erase(i, 1);
		} else {
			text[i] = '\n';
		}
	}
}

size_t richTextLimit() {
	return static_cast<size_t>(std::max(1024, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::RICH_TEXT_MAX_SIZE)));
}

} // namespace

struct RichTextEditorDialog::Data {
	std::string hubUrl;
	QString recipientCid;
	QString initialText;
	size_t pending = 0;
	std::vector<uint64_t> requests;
	std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);

	dcpp::CID recipient() const {
		return recipientCid.isEmpty() ? dcpp::CID() : dcpp::CID(ss(recipientCid));
	}

	/** The files that are being prepared together, and what became of each. */
	struct Batch {
		std::vector<std::string> names;
		std::vector<bool> inlineMedia;
		std::vector<std::optional<dcpp::ShareManager::ChatAttachmentResult>> results;
		size_t remaining = 0;
	};
};

RichTextEditorDialog::RichTextEditorDialog(QWidget* parent, const QString& hubUrl, const QString& initialText, const QString& useCaption,
	const QString& recipientCid) :
	QDialog(parent), data(new Data)
{
	setObjectName(QStringLiteral("RichTextEditorDialog"));
	data->hubUrl = ss(hubUrl);
	data->recipientCid = recipientCid;
	data->initialText = initialText;
	setWindowTitle(tr("RTF0 Markdown editor"));
	resize(780, 640);

	auto* layout = new QVBoxLayout(this);
	layout->addWidget(new QLabel(tr("Markdown source"), this));

	source = new QPlainTextEdit(this);
	source->setAccessibleName(tr("Markdown source"));
	source->setObjectName(QStringLiteral("source"));
	source->setTabChangesFocus(true);
	source->setMinimumHeight(120);
	source->viewport()->setAcceptDrops(true);
	source->viewport()->installEventFilter(this);
	layout->addWidget(source, 1);

	auto* builder = new QGridLayout;
	layout->addLayout(builder);
	int index = 0;
	const auto addBuilderButton = [this, builder, &index](const QString& caption, const std::function<void ()>& action) {
		auto* button = new QPushButton(caption, this);
		connect(button, &QPushButton::clicked, this, [action] { action(); });
		builder->addWidget(button, index / 7, index % 7);
		++index;
	};
	addBuilderButton(tr("Bold"), [this] { wrapSelection(QStringLiteral("**"), QStringLiteral("**"), tr("bold text")); });
	addBuilderButton(tr("Italic"), [this] { wrapSelection(QStringLiteral("_"), QStringLiteral("_"), tr("italic text")); });
	addBuilderButton(tr("Strike"), [this] { wrapSelection(QStringLiteral("~~"), QStringLiteral("~~"), tr("removed text")); });
	addBuilderButton(tr("Heading"), [this] {
		auto chosen = selection();
		if(chosen.isEmpty()) {
			chosen = tr("Heading");
		}
		insertBlock(prefixLines(chosen, QStringLiteral("## ")));
	});
	addBuilderButton(tr("Link"), [this] { wrapSelection(QStringLiteral("["), QStringLiteral("](https://example.org/)"), tr("link text")); });
	addBuilderButton(tr("Quote"), [this] {
		auto chosen = selection();
		if(chosen.isEmpty()) {
			chosen = tr("Quoted text");
		}
		insertBlock(prefixLines(chosen, QStringLiteral("> ")));
	});
	addBuilderButton(tr("Inline code"), [this] { wrapSelection(QStringLiteral("`"), QStringLiteral("`"), tr("code")); });
	addBuilderButton(tr("Bullets"), [this] {
		auto chosen = selection();
		if(chosen.isEmpty()) {
			chosen = tr("First item") + QLatin1Char('\n') + tr("Second item");
		}
		insertBlock(prefixLines(chosen, QStringLiteral("- ")));
	});
	addBuilderButton(tr("Numbered"), [this] {
		auto chosen = selection();
		if(chosen.isEmpty()) {
			chosen = tr("First item") + QLatin1Char('\n') + tr("Second item");
		}
		insertBlock(prefixLines(chosen, QString(), true));
	});
	addBuilderButton(tr("Code block"), [this] {
		auto chosen = selection();
		if(chosen.isEmpty()) {
			chosen = tr("code");
		}
		insertBlock(QStringLiteral("```\n") + chosen + QStringLiteral("\n```"));
	});
	addBuilderButton(tr("Table"), [this] {
		insertBlock(QStringLiteral("| ") + tr("Left") + QStringLiteral(" | ") + tr("Center") + QStringLiteral(" | ") + tr("Right") +
			QStringLiteral(" |\n| :--- | :---: | ---: |\n| A | B | C |"));
	});
	addBuilderButton(tr("Rule"), [this] { insertBlock(QStringLiteral("---")); });
	addBuilderButton(tr("Attach file..."), [this] { attach(false); });
	addBuilderButton(tr("Inline media..."), [this] { attach(true); });

	layout->addWidget(new QLabel(tr("Live preview"), this));
	preview = new ChatView(this);
	preview->setAccessibleName(tr("Live preview"));
	preview->setObjectName(QStringLiteral("preview"));
	preview->setPalette(Appearance::instance().contentPalette());
	preview->setRoute([hubUrl, recipientCid] { return ChatView::Route { hubUrl, recipientCid }; });
	preview->setMinimumHeight(120);
	layout->addWidget(preview, 1);

	validation = new QLabel(this);
	validation->setObjectName(QStringLiteral("validation"));
	validation->setWordWrap(true);
	layout->addWidget(validation);

	auto* buttons = new QHBoxLayout;
	buttons->addStretch(1);
	use = new QPushButton(useCaption.isEmpty() ? tr("Use in chat") : useCaption, this);
	use->setObjectName(QStringLiteral("use"));
	use->setDefault(true);
	use->setEnabled(false);
	auto* cancel = new QPushButton(tr("Cancel"), this);
	buttons->addWidget(use);
	buttons->addWidget(cancel);
	layout->addLayout(buttons);

	connect(use, &QPushButton::clicked, this, &RichTextEditorDialog::useText);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	connect(source, &QPlainTextEdit::textChanged, this, &RichTextEditorDialog::updatePreview);

	source->setPlainText(initialText);
	source->setFocus();
	auto cursor = source->textCursor();
	cursor.movePosition(QTextCursor::End);
	source->setTextCursor(cursor);
	updatePreview();
}

RichTextEditorDialog::~RichTextEditorDialog() {
	data->alive->store(false);
	for(const auto request : data->requests) {
		dcpp::ShareManager::getInstance()->cancelChatAttachment(request);
	}
}

void RichTextEditorDialog::setPrompts(Prompts value) {
	prompts() = std::move(value);
}

QPushButton* RichTextEditorDialog::builderButton(const QString& caption) const {
	for(auto* button : findChildren<QPushButton*>()) {
		if(button->text() == caption) {
			return button;
		}
	}
	return nullptr;
}

int RichTextEditorDialog::pendingAttachments() const {
	return static_cast<int>(data->pending);
}

QString RichTextEditorDialog::selection() const {
	auto chosen = source->textCursor().selectedText();
	// The selection of a text edit separates its paragraphs with U+2029.
	chosen.replace(QChar(0x2029), QLatin1Char('\n'));
	return chosen;
}

void RichTextEditorDialog::updatePreview() {
	auto text = ss(source->toPlainText());
	normalizeAdcLineEndings(text);
	const auto maxSize = richTextLimit();
	const auto maxTarget = static_cast<size_t>(std::max(1, dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::CHAT_LINK_MAX_LENGTH)));

	ready = false;
	preview->clearChat();

	if(text.empty()) {
		validation->setText(data->pending ? tr("Preparing %1 attachment(s)...").arg(data->pending) : tr("Start typing Markdown or use the builder buttons."));
		use->setEnabled(false);
		return;
	}
	if(text.size() > maxSize) {
		validation->setText(tr("Message is too large: %1 of %2 bytes.").arg(text.size()).arg(maxSize));
		use->setEnabled(false);
		return;
	}

	const auto parsed = dcpp::RichText::parse(text, maxTarget);
	if(parsed.valid) {
		preview->addMarkup(parsed.html);
		preview->verticalScrollBar()->setValue(0);
	}

	if(!parsed.valid) {
		validation->setText(tr("Markdown exceeds the supported nesting depth or could not be parsed."));
	} else if(!parsed.safeToSend) {
		validation->setText(tr("Inline media must use a valid magnet containing a TTH and exact file size."));
	} else if(!parsed.formatted) {
		validation->setText(tr("Add at least one Markdown formatting construct before sending with RTF0."));
	} else {
		auto prepared = text;
		if(!dcpp::RichText::prepareOutgoingMessage(prepared, true, data->hubUrl, data->recipient())) {
			validation->setText(tr("An attachment is unavailable in this hub's share or its declared size does not match."));
		} else {
			ready = true;
			validation->setText(tr("Ready: %1 bytes, %2 attachment(s).").arg(text.size()).arg(parsed.attachments.size()));
		}
	}
	if(data->pending) {
		ready = false;
		validation->setText(tr("Preparing %1 attachment(s)...").arg(data->pending));
	}
	use->setEnabled(ready);
}

void RichTextEditorDialog::useText() {
	if(!ready || data->pending) {
		return;
	}
	auto checked = ss(source->toPlainText());
	normalizeAdcLineEndings(checked);
	if(!dcpp::RichText::prepareOutgoingMessage(checked, true, data->hubUrl, data->recipient())) {
		ready = false;
		use->setEnabled(false);
		validation->setText(tr("The draft changed or an attachment is no longer available for this chat route."));
		return;
	}
	if(sender) {
		QString reason;
		if(!sender(source->toPlainText(), reason)) {
			validation->setText(reason.isEmpty() ? tr("The message was not sent.") : reason);
			return;
		}
	}
	acceptedText = source->toPlainText();
	accept();
}

bool RichTextEditorDialog::editAndSend(QWidget* parent, ChatInput* input, const QString& hubUrl, const QString& recipientCid, SendHandler send) {
	// What was typed may start with the command that sends it as rich text: the editor takes what follows it.
	auto initial = input->text();
	const auto trimmed = initial.trimmed();
	if(trimmed.startsWith(QLatin1String("/rtf"), Qt::CaseInsensitive) && (trimmed.size() == 4 || trimmed.at(4).isSpace())) {
		initial = trimmed.mid(4).trimmed();
	}
	RichTextEditorDialog editor(parent, hubUrl, initial, tr("Send"), recipientCid);
	editor.setSendHandler(std::move(send));
	if(editor.exec() != QDialog::Accepted) {
		return false;
	}
	input->clear();
	return true;
}

void RichTextEditorDialog::wrapSelection(const QString& before, const QString& after, const QString& placeholder) {
	auto cursor = source->textCursor();
	const int first = cursor.selectionStart();
	const int second = cursor.selectionEnd();
	auto chosen = selection();
	const auto text = source->toPlainText();

	const auto select = [this](int from, int to) {
		auto cursor = source->textCursor();
		cursor.setPosition(from);
		cursor.setPosition(to, QTextCursor::KeepAnchor);
		source->setTextCursor(cursor);
	};
	const auto replace = [this, &select](int from, int to, const QString& value) {
		select(from, to);
		source->textCursor().insertText(value);
	};

	if(!chosen.isEmpty() && !before.isEmpty() && !after.isEmpty()) {
		// Toggle when the delimiters themselves are part of the selection.
		if(chosen.size() >= before.size() + after.size() && chosen.startsWith(before) && chosen.endsWith(after)) {
			const auto content = chosen.mid(before.size(), chosen.size() - before.size() - after.size());
			replace(first, second, content);
			select(first, first + static_cast<int>(content.size()));
			source->setFocus();
			return;
		}

		// The builder selects placeholder content between its delimiters. A second click should remove that surrounding pair
		// rather than producing four tildes, asterisks or backticks on each side.
		const int wrappedBegin = first - static_cast<int>(before.size());
		const int wrappedEnd = second + static_cast<int>(after.size());
		if(wrappedBegin >= 0 && wrappedEnd <= static_cast<int>(text.size()) &&
			text.mid(wrappedBegin, static_cast<int>(before.size())) == before && text.mid(second, static_cast<int>(after.size())) == after)
		{
			replace(wrappedBegin, wrappedEnd, chosen);
			select(wrappedBegin, wrappedBegin + static_cast<int>(chosen.size()));
			source->setFocus();
			return;
		}
	}

	const bool usedPlaceholder = chosen.isEmpty();
	if(usedPlaceholder) {
		chosen = placeholder;
	}
	replace(first, second, before + chosen + after);
	const int contentBegin = first + static_cast<int>(before.size());
	if(usedPlaceholder) {
		select(contentBegin, contentBegin + static_cast<int>(chosen.size()));
	} else {
		const int end = first + static_cast<int>(before.size() + chosen.size() + after.size());
		select(end, end);
	}
	source->setFocus();
}

void RichTextEditorDialog::insertBlock(const QString& block) {
	auto cursor = source->textCursor();
	const int first = cursor.selectionStart();
	const int second = cursor.selectionEnd();
	const auto text = source->toPlainText();
	const bool needsLeadingBreak = first > 0 && text[first - 1] != QLatin1Char('\n');
	const bool needsTrailingBreak = second < text.size() && text[second] != QLatin1Char('\n');
	const auto inserted = (needsLeadingBreak ? QStringLiteral("\n\n") : QString()) + block + (needsTrailingBreak ? QStringLiteral("\n\n") : QString());
	cursor.insertText(inserted);
	source->setTextCursor(cursor);
	source->setFocus();
}

void RichTextEditorDialog::attach(bool inlineMedia) {
	const auto file = prompts().chooseFile ? prompts().chooseFile(this) : filedialogs::openFile(this, tr("Attach file"));
	if(file.isEmpty()) {
		return;
	}
	const auto path = ss(file);
	if(inlineMedia && !dcpp::RichText::isInlineMediaFile(path)) {
		showAttachmentError(tr("Inline media must be a supported BMP, GIF, ICO, JPEG, PNG, TIFF, or WebP image."));
		return;
	}
	prepareAttachments({ file }, { inlineMedia });
}

bool RichTextEditorDialog::dropFiles(const QStringList& files) {
	auto* settings = dcpp::SettingsManager::getInstance();
	if(files.isEmpty() || data->hubUrl.empty() || !settings->get(dcpp::SettingsManager::ENABLE_RTF_TEMP_SHARES)) {
		return false;
	}
	QStringList paths;
	std::vector<bool> inlineMedia;
	for(const auto& file : files) {
		inlineMedia.push_back(settings->get(dcpp::SettingsManager::RTF_DROPPED_IMAGES_INLINE) && dcpp::RichText::isInlineMediaFile(ss(file)));
		paths << file;
	}
	prepareAttachments(paths, inlineMedia);
	return true;
}

bool RichTextEditorDialog::eventFilter(QObject* watched, QEvent* event) {
	if(watched != source->viewport()) {
		return QDialog::eventFilter(watched, event);
	}
	const auto acceptable = [this](const QMimeData* mime) {
		return mime && mime->hasUrls() && !data->hubUrl.empty() && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::ENABLE_RTF_TEMP_SHARES);
	};
	switch(event->type()) {
	case QEvent::DragEnter:
	case QEvent::DragMove: {
		auto* drag = static_cast<QDragMoveEvent*>(event);
		if(acceptable(drag->mimeData())) {
			drag->acceptProposedAction();
			return true;
		}
		break;
	}
	case QEvent::Drop: {
		auto* drop = static_cast<QDropEvent*>(event);
		if(acceptable(drop->mimeData())) {
			QStringList files;
			for(const auto& url : drop->mimeData()->urls()) {
				if(url.isLocalFile()) {
					files << systemPath(url.toLocalFile());
				}
			}
			if(dropFiles(files)) {
				drop->acceptProposedAction();
				return true;
			}
		}
		break;
	}
	default:
		break;
	}
	return QDialog::eventFilter(watched, event);
}

void RichTextEditorDialog::prepareAttachments(const QStringList& files, const std::vector<bool>& inlineMedia) {
	if(files.isEmpty() || static_cast<size_t>(files.size()) != inlineMedia.size()) {
		return;
	}
	// The core takes the name of a file from its path, with the separator of the system.
	QStringList paths;
	for(const auto& file: files) {
		paths << systemPath(file);
	}
	auto batch = std::make_shared<Data::Batch>();
	batch->remaining = static_cast<size_t>(paths.size());
	batch->inlineMedia = inlineMedia;
	batch->results.resize(static_cast<size_t>(paths.size()));
	data->pending += static_cast<size_t>(paths.size());

	for(int i = 0; i < paths.size(); ++i) {
		batch->names.push_back(dcpp::Util::getFileName(ss(paths[i])));
	}
	for(size_t index = 0; index < static_cast<size_t>(paths.size()); ++index) {
		const auto alive = data->alive;
		const QPointer<RichTextEditorDialog> self(this);
		const auto id = dcpp::ShareManager::getInstance()->prepareChatAttachment(ss(paths[static_cast<int>(index)]), data->hubUrl, data->recipient(),
			[alive, self, batch, index](dcpp::ShareManager::ChatAttachmentResult done) mutable {
				// Maybe on the thread that hashes the file, while the dialog may be going: the program takes the answer to its own
				// thread, where the dialog is looked for.
				if(!alive->load()) {
					return;
				}
				QMetaObject::invokeMethod(QCoreApplication::instance(), [alive, self, batch, index, done = std::move(done)]() mutable {
					if(!alive->load() || !self) {
						return;
					}
					auto& requests = self->data->requests;
					requests.erase(std::remove(requests.begin(), requests.end(), done.requestId), requests.end());
					batch->results[index] = std::move(done);
					if(--batch->remaining != 0) {
						return;
					}
					auto* dialog = self.data();
					dialog->data->pending = batch->results.size() > dialog->data->pending ? 0 : dialog->data->pending - batch->results.size();
					QString insertion, firstError;
					for(size_t i = 0; i < batch->results.size(); ++i) {
						if(!batch->results[i]) {
							continue;
						}
						auto& one = *batch->results[i];
						if(!one.attachment) {
							if(firstError.isEmpty()) {
								firstError = qs(batch->names[i] + ": " + one.error);
							}
							continue;
						}
						const auto& attachment = *one.attachment;
						if(!dcpp::ShareManager::getInstance()->validateChatAttachment(attachment.tth, attachment.size, dialog->data->hubUrl, dialog->data->recipient())) {
							if(firstError.isEmpty()) {
								firstError = qs(batch->names[i]) + tr(": the temporary attachment is no longer available");
							}
							continue;
						}
						if(!insertion.isEmpty()) {
							insertion += QLatin1Char('\n');
						}
						insertion += qs(dcpp::RichText::makeAttachmentMarkdown(batch->names[i], attachment.tth.toBase32(), attachment.size, batch->inlineMedia[i]));
					}
					if(!insertion.isEmpty()) {
						auto cursor = dialog->source->textCursor();
						cursor.insertText(insertion);
						dialog->source->setTextCursor(cursor);
						dialog->source->setFocus();
					}
					dialog->updatePreview();
					if(!firstError.isEmpty()) {
						dialog->showAttachmentError(firstError);
					}
				}, Qt::QueuedConnection);
			});
		data->requests.push_back(id);
	}
	updatePreview();
}

void RichTextEditorDialog::showAttachmentError(const QString& message) {
	if(prompts().error) {
		prompts().error(this, message);
		return;
	}
	QMessageBox::warning(this, tr("RTF0 attachment"), message);
}

} // namespace nox
