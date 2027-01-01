/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The buttons inside a text box. They show a picture only, so a screen reader needs a name for them.

#pragma once

#include <QAction>
#include <QCoreApplication>
#include <QLineEdit>
#include <QToolButton>

namespace nox {

/** The name of the button that stands for `action` in the box. */
inline void nameButton(QLineEdit* edit, const QAction* action, const QString& name) {
	for(auto* button : edit->findChildren<QToolButton*>(Qt::FindDirectChildrenOnly)) {
		if(button->defaultAction() == action) {
			button->setAccessibleName(name);
		}
	}
}

/** A button that empties the box, there while the box has a text. */
inline void addClearButton(QLineEdit* edit) {
	const auto before = edit->findChildren<QToolButton*>(Qt::FindDirectChildrenOnly);
	edit->setClearButtonEnabled(true);
	for(auto* button : edit->findChildren<QToolButton*>(Qt::FindDirectChildrenOnly)) {
		if(!before.contains(button)) {
			button->setAccessibleName(QCoreApplication::translate("nox", "Clear"));
		}
	}
}

} // namespace nox
