/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The two lines at the top of the window of a hub or a private chat, in the middle of it: what it is, in bold, and how it
// is. Each ends with an ellipsis when the window is too narrow, and shows the rest in its tool tip.

#pragma once

#include "StatusRow.h"

#include <QVBoxLayout>
#include <QWidget>

namespace nox {

class PageHeader : public QWidget {
public:
	explicit PageHeader(QWidget* parent = nullptr) : QWidget(parent), titleLabel(new ElidedLabel(this)), detailLabel(new ElidedLabel(this)) {
		auto* layout = new QVBoxLayout(this);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(1);
		titleLabel->setObjectName(QStringLiteral("headerTitle"));
		detailLabel->setObjectName(QStringLiteral("headerDetail"));
		for(auto* label: { titleLabel, detailLabel }) {
			label->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
			label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
			layout->addWidget(label);
		}
		embolden();
	}

	void setTexts(const QString& title, const QString& detail) {
		if(titleLabel->text() != title) {
			titleLabel->setText(title);
		}
		if(detailLabel->text() != detail) {
			detailLabel->setText(detail);
		}
	}

	ElidedLabel* title() const { return titleLabel; }
	ElidedLabel* detail() const { return detailLabel; }

protected:
	void changeEvent(QEvent* event) override {
		QWidget::changeEvent(event);
		if(event->type() == QEvent::FontChange) {
			embolden();
		}
	}

private:
	void embolden() {
		auto bold = font();
		bold.setBold(true);
		titleLabel->setFont(bold);
	}

	ElidedLabel* titleLabel;
	ElidedLabel* detailLabel;
};

} // namespace nox
