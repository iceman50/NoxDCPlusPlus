/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// Builds an emoticon package (win32/settings/EmoticonPackDlg): the emoticons and their shortcuts, each with an image, from
// nothing, from a package or from an XML manifest, saved as a .dcemo file.

#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace nox {

class EmoticonPackDialog : public QDialog {
	Q_OBJECT

public:
	/** `initialImport` is a package or XML manifest to start from (empty for none); `defaultExport` is where the file is
	 * offered to be saved. */
	EmoticonPackDialog(QWidget* parent, const QString& initialImport, const QString& defaultExport);

	/** Where the package was saved once the dialog ended with OK. */
	QString exportedPath() const { return exported; }

	// What the self-test drives.
	QLineEdit* nameEdit() const { return packageName; }
	QLineEdit* versionEdit() const { return packageVersion; }
	QLineEdit* emoticonEdit() const { return emoticonName; }
	QLineEdit* shortcutEdit() const { return shortcut; }
	QLineEdit* imageEdit() const { return iconPath; }
	QTreeWidget* ruleList() const { return rules; }
	QPushButton* addButton() const { return addRuleButton; }
	QPushButton* updateButton() const { return updateRuleButton; }
	QPushButton* removeButton() const { return removeRuleButton; }
	/** Add a rule from the fields (with a message when one is empty). */
	void addRule();
	void updateRule();
	void removeRule();
	/** Fill the dialog from a package or an XML manifest; messages as the buttons give them. */
	void importPackage(const QString& path);
	/** Write the package to a file. False, with a message, when it can't be made. */
	bool exportTo(const QString& path);

private:
	void insertRule(const QString& name, const QString& shortcut, const QString& image);
	void selectRule();
	void browseIcon();
	void importPackage();
	void exportPackage();
	void updateButtons();

	QLineEdit* packageName;
	QLineEdit* packageVersion;
	QLineEdit* emoticonName;
	QLineEdit* shortcut;
	QLineEdit* iconPath;
	QTreeWidget* rules;
	QPushButton* addRuleButton;
	QPushButton* updateRuleButton;
	QPushButton* removeRuleButton;
	QString defaultExport;
	QString exported;
};

}
