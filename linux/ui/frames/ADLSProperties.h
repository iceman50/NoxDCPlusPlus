/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The properties of one ADL search (win32/frames/adl_search/ADLSProperties): what to look for in the file lists that are
// opened, and what to do with what is found.

#pragma once

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLineEdit;

namespace dcpp { class ADLSearch; }

namespace nox {

class ADLSProperties : public QDialog {
	Q_OBJECT

public:
	/** The dialog changes `search` only when it is closed with OK. */
	ADLSProperties(QWidget* parent, dcpp::ADLSearch& search);

	void done(int code) override;

private:
	dcpp::ADLSearch& search;
	QLineEdit* searchString;
	QCheckBox* regex;
	QComboBox* sourceType;
	QLineEdit* minSize;
	QLineEdit* maxSize;
	QComboBox* sizeType;
	QLineEdit* destDir;
	QCheckBox* active;
	QCheckBox* autoQueue;
};

} // namespace nox
