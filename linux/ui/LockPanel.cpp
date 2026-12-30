/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "LockPanel.h"

#include "UserStyle.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace nox {

LockPanel::LockPanel(QWidget* parent) : QWidget(parent) {
	// A column, 300 pixels wide at the usual resolution, in the middle of the panel.
	auto* column = new QWidget(this);
	column->setFixedWidth(static_cast<int>(300 * logicalDpiX() / 96.0));
	auto* inner = new QVBoxLayout(column);
	inner->setContentsMargins(0, 0, 0, 0);
	inner->setSpacing(8);

	const auto centered = [column, inner](const QString& text) {
		auto* label = new QLabel(text, column);
		label->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
		label->setWordWrap(true);
		inner->addWidget(label);
		return label;
	};
	title = centered(tr("NoxDC++ is locked"));
	// The theme's font, bold and 60% larger (as the Windows panel has it).
	QFont big = title->font();
	big.setBold(true);
	big.setPointSizeF(pointSize(big) * 1.6);
	title->setFont(big);
	hint = centered(tr("Enter the lock password to use NoxDC++ again."));

	password = new QLineEdit(column);
	password->setEchoMode(QLineEdit::Password);
	password->setAccessibleName(tr("Lock password"));
	inner->addWidget(password);

	unlock = new QPushButton(tr("&Unlock"), column);
	unlock->setDefault(true);
	inner->addWidget(unlock);

	error = centered(QString());
	setFocusProxy(password);

	auto* outer = new QHBoxLayout(this);
	outer->addStretch(1);
	auto* middle = new QVBoxLayout();
	middle->addStretch(1);
	middle->addWidget(column);
	middle->addStretch(1);
	outer->addLayout(middle);
	outer->addStretch(1);

	connect(password, &QLineEdit::returnPressed, this, &LockPanel::submitted);
	connect(unlock, &QPushButton::clicked, this, &LockPanel::submitted);
}

QString LockPanel::takePassword() {
	const auto text = password->text();
	password->clear();
	return text;
}

void LockPanel::showError(const QString& text) {
	error->setText(text);
	password->setFocus();
}

void LockPanel::reset() {
	password->clear();
	error->clear();
}

void LockPanel::focusPassword() {
	password->setFocus();
}

} // namespace nox
