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

// Emoticons in chat: on or off, the package in use (chosen, built or imported here), the size and color depth of the
// pictures, the limits on what a package may extract to, and a preview of the emoticons the package has.

#pragma once

#include "ExperimentalTab.h"

#include <QStringList>

#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QTextEdit;

namespace nox {

class ChatView;

class EmoticonsTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit EmoticonsTab(LiveSettings& live, QWidget* parent = nullptr);
	~EmoticonsTab() override;

	void refresh() override;

	/** The sizes the pictures can have, and the color depths they can prefer. */
	static const QList<int>& displaySizes();
	static const QList<int>& bitDepths();

	// What the self-test drives.
	QCheckBox* enableBox() const { return enable; }
	QComboBox* packageBox() const { return packages; }
	QComboBox* sizeBox() const { return sizes; }
	QComboBox* depthBox() const { return depths; }
	QTextEdit* previewBox() const { return preview; }
	QSpinBox* emojiSizeBox() const { return emojiSize; }
	ChatView* emojiSample() const { return sample; }
	QLabel* statusLabel() const { return previewStatus; }
	/** Whether the packages have been read (that waits until the window is idle). */
	bool isFilled() const { return filled; }
	/** The package paths of the choices (the first choice, "(No package)", has none: ""). */
	QStringList packagePaths() const;
	QString selectedPackagePath() const;
	/** Chooses an entry of the package list as a click in it does. */
	void choosePackage(int index);
	/** Select a package by its path (an external one is added to the list), without applying it. */
	void selectPackage(const QString& path);
	void applyPackage();
	/** List the packages again, selecting the one at this path. */
	void reloadPackages(const QString& selectedPath);
	void updatePreview();

protected:
	void build() override;

private:
	void handlePackageSelection();
	void editSelectedPackage();
	void browse();
	void buildPackage();
	void importXml();
	void runPackageDialog(const QString& initialImport, const QString& defaultExport);

	QCheckBox* enable = nullptr;
	QComboBox* packages = nullptr;
	QComboBox* sizes = nullptr;
	QComboBox* depths = nullptr;
	QTextEdit* preview = nullptr;
	QSpinBox* emojiSize = nullptr;
	ChatView* sample = nullptr;
	QLabel* previewStatus = nullptr;
	struct Choice {
		QString name;
		QString path;
	};
	std::vector<Choice> choices;
	QString retainedPackagePath;
	bool changingSelection = false;
	bool filled = false;
};

}
