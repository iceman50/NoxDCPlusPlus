/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "LoginPanel.h"

#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

namespace nox {

LoginPanel::LoginPanel(QWidget* parent) : QFrame(parent) {
	setObjectName(QStringLiteral("loginPanel"));
	setFrameStyle(static_cast<int>(QFrame::StyledPanel) | static_cast<int>(QFrame::Raised));
	setAutoFillBackground(true);
	auto* layout = new QGridLayout(this);
	layout->setContentsMargins(14, 12, 14, 12);

	auto* title = new QLabel(tr("Login required"), this);
	auto bold = title->font();
	bold.setBold(true);
	title->setFont(bold);
	layout->addWidget(title, 0, 1);

	nick = new QLineEdit(this);
	nick->setMinimumWidth(220);
	// A nick has no spaces.
	nick->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\S*")), nick));
	auto* nickLabel = new QLabel(tr("&Nick"), this);
	nickLabel->setBuddy(nick);
	layout->addWidget(nickLabel, 1, 0, Qt::AlignRight | Qt::AlignVCenter);
	layout->addWidget(nick, 1, 1);

	password = new QLineEdit(this);
	password->setEchoMode(QLineEdit::Password);
	auto* passwordLabel = new QLabel(tr("&Password"), this);
	passwordLabel->setBuddy(password);
	layout->addWidget(passwordLabel, 2, 0, Qt::AlignRight | Qt::AlignVCenter);
	layout->addWidget(password, 2, 1);

	problem = new QLabel(this);
	problem->setObjectName(QStringLiteral("loginProblem"));
	problem->hide();
	layout->addWidget(problem, 3, 1);

	send = new QPushButton(tr("&Send"), this);
	send->setDefault(true);
	layout->addWidget(send, 4, 1, Qt::AlignRight);
	setTabOrder(nick, password);
	setTabOrder(password, send);

	connect(send, &QPushButton::clicked, this, &LoginPanel::answer);
	connect(nick, &QLineEdit::textEdited, problem, &QWidget::hide);
	connect(password, &QLineEdit::textEdited, problem, &QWidget::hide);
	hide();
}

void LoginPanel::ask(const QString& name, bool focus) {
	nick->setText(name);
	password->clear();
	problem->hide();
	show();
	raise();
	if(focus) {
		(name.isEmpty() ? nick : password)->setFocus();
	}
	nick->selectAll();
}

void LoginPanel::done() {
	password->clear();
	hide();
}

QString LoginPanel::problemText() const {
	return problem->isHidden() ? QString() : problem->text();
}

void LoginPanel::answer() {
	if(nick->text().isEmpty()) {
		problem->setText(tr("Please enter a nick."));
		problem->show();
		nick->setFocus();
		return;
	}
	if(password->text().isEmpty()) {
		problem->setText(tr("Please enter a password."));
		problem->show();
		password->setFocus();
		return;
	}
	Q_EMIT answered(nick->text(), password->text());
}

void LoginPanel::keyPressEvent(QKeyEvent* event) {
	if((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && (event->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
		answer();
		event->accept();
		return;
	}
	QFrame::keyPressEvent(event);
}

} // namespace nox
