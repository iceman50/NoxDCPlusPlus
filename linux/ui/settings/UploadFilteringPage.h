/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "SettingsPage.h"

class QCheckBox;
class QLineEdit;

namespace nox {

/** Which files are shared: hidden files, sizes, and filters on names, extensions and paths. */
class UploadFilteringPage : public SettingsPage {
	Q_OBJECT

public:
	explicit UploadFilteringPage(QWidget* parent);

	void write() override;

private:
	bool isModified() const;
	void modify(const QString& name, QLineEdit* box);
	QLineEdit* addFilter(int row, const QString& group, const QString& hint, int setting, const char* helpId, const QString& dialogName);

	Items items;
	QCheckBox* shareHiddenCheckBox;
	QLineEdit* minSizeControl;
	QLineEdit* maxSizeControl;
	QLineEdit* regexTextBox;
	QLineEdit* extensionsTextBox;
	QLineEdit* pathsTextBox;
};

}
