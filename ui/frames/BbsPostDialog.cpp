/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "BbsPostDialog.h"

#include "Convert.h"
#include "RichTextEditorDialog.h"
#include "settings/Icons.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

#include <dcpp/bbs/BBSManager.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/message/RichText.h>

namespace nox {

BbsPostDialog::BbsPostDialog(QWidget* parent, const QString& hubUrl, const QString& board, const QString& parentTth,
	const QString& initialSubject, qint64 maxSize) :
	QDialog(parent), hubUrl(hubUrl), board(board), parentTth(parentTth), maxSize(maxSize)
{
	setObjectName(QStringLiteral("BbsPostDialog"));
	setWindowTitle(parentTth.isEmpty() ? tr("New BBS thread") : tr("Reply to BBS post"));
	resize(660, 480);

	auto* layout = new QVBoxLayout(this);
	auto* form = new QFormLayout;
	boardName = new QLabel(qs(dcpp::BBSManager::sanitizeDisplayText(ss(board), 128)), this);
	boardName->setTextFormat(Qt::PlainText);
	boardName->setObjectName(QStringLiteral("board"));
	form->addRow(tr("Board:"), boardName);
	subjectBox = new QLineEdit(this);
	subjectBox->setObjectName(QStringLiteral("subject"));
	subjectBox->setMaxLength(4096);
	form->addRow(tr("Subject:"), subjectBox);
	layout->addLayout(form);

	layout->addWidget(new QLabel(tr("Body"), this));
	bodyBox = new QPlainTextEdit(this);
	bodyBox->setObjectName(QStringLiteral("body"));
	bodyBox->setMinimumHeight(200);
	layout->addWidget(bodyBox, 1);

	auto* options = new QHBoxLayout;
	richBox = new QCheckBox(tr("RTF0 Markdown"), this);
	richBox->setObjectName(QStringLiteral("richText"));
	editRich = new QPushButton(resIcon("Chat"), tr("Edit rich text..."), this);
	editRich->setObjectName(QStringLiteral("editRichText"));
	options->addWidget(richBox);
	options->addStretch(1);
	options->addWidget(editRich);
	layout->addLayout(options);

	validation = new QLabel(this);
	validation->setObjectName(QStringLiteral("validation"));
	validation->setWordWrap(true);
	layout->addWidget(validation);

	auto* buttons = new QHBoxLayout;
	buttons->addStretch(1);
	post = new QPushButton(tr("Post"), this);
	post->setObjectName(QStringLiteral("post"));
	post->setDefault(true);
	post->setEnabled(false);
	auto* cancel = new QPushButton(tr("Cancel"), this);
	buttons->addWidget(post);
	buttons->addWidget(cancel);
	layout->addLayout(buttons);

	connect(post, &QPushButton::clicked, this, &BbsPostDialog::postNow);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	connect(subjectBox, &QLineEdit::textChanged, this, &BbsPostDialog::updateState);
	connect(bodyBox, &QPlainTextEdit::textChanged, this, &BbsPostDialog::updateState);
	connect(richBox, &QCheckBox::clicked, this, &BbsPostDialog::updateState);
	connect(editRich, &QPushButton::clicked, this, &BbsPostDialog::editRichText);

	subjectBox->setText(initialSubject);
	updateState();
	if(parentTth.isEmpty()) {
		subjectBox->setFocus();
	} else {
		bodyBox->setFocus();
	}
}

void BbsPostDialog::updateState() {
	ready = false;
	post->setEnabled(false);
	editRich->setEnabled(richBox->isChecked());

	const auto subjectText = ss(subjectBox->text());
	auto bodyText = ss(bodyBox->toPlainText());
	const bool isRichText = richBox->isChecked();
	if(isRichText) {
		auto prepared = bodyText;
		if(!dcpp::RichText::prepareOutgoingMessage(prepared, true, ss(hubUrl))) {
			validation->setText(tr("The rich-text body is invalid, unsafe, too large, or references an unavailable attachment."));
			return;
		}
		bodyText = std::move(prepared);
	}

	std::string raw, error;
	dcpp::BBSDocument document;
	if(!dcpp::BBSManager::composeDocument(std::string(39, 'A'), ss(parentTth), subjectText, bodyText, isRichText, dcpp::TimerManager::getTime(), raw, document, error)) {
		validation->setText(qs(error));
		return;
	}
	if(maxSize < 0 || document.size > maxSize) {
		validation->setText(tr("The post is %1 bytes; this board accepts at most %2 bytes").arg(document.size).arg(maxSize));
		return;
	}
	ready = true;
	post->setEnabled(true);
	validation->setText(tr("Ready: %1 of %2 bytes").arg(document.size).arg(maxSize));
}

void BbsPostDialog::editRichText() {
	RichTextEditorDialog editor(this, hubUrl, bodyBox->toPlainText(), tr("Use in post"));
	if(editor.exec() != QDialog::Accepted) {
		return;
	}
	bodyBox->setPlainText(editor.text());
	richBox->setChecked(true);
	updateState();
}

void BbsPostDialog::postNow() {
	updateState();
	if(!ready) {
		return;
	}
	resultSubject = subjectBox->text();
	resultBody = bodyBox->toPlainText();
	resultRichText = richBox->isChecked();
	accept();
}

} // namespace nox
