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

#include <string>
#include <vector>

class QLabel;
class QPushButton;
class QTimer;
class QTreeWidgetItem;

namespace dcpp {
class FavoriteHubEntry;
}

namespace nox {

/** Sharing: the shared directories (changes are made at once) and the upload slots. */
class UploadPage : public SettingsPage {
	Q_OBJECT

public:
	explicit UploadPage(QWidget* parent);

	void write() override;

	// what the self-test uses
	Table* table() const { return directories; }
	void addDirectory(const QString& path, const QString& virtualName);

private:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void handleDoubleClick();
	void handleSelectionChanged();
	void handleItemChanged(QTreeWidgetItem* item);
	void handleAddClicked();
	void handleRenameClicked();
	void handleRemoveClicked();
	void askAndAdd(QString path);
	void addRow(const std::string& virtualPath, const std::string& realPath);
	void fillList();
	void refreshTotalSize();
	void refreshDefaultShare();
	void refreshSizes();
	void watchScans();
	QString sizeText(const std::string& realPath) const;
	std::vector<std::string> getVirtualFolders(const std::string& virtualName, const std::string& except) const;
	void offerProfileShare(const std::string& virtualName, const std::string& realPath,
		const std::vector<dcpp::FavoriteHubEntry*>& hubs, const std::vector<std::string>& groups);

	Items items;
	Table* directories;
	QLabel* total;
	QPushButton* rename;
	QPushButton* remove;
	QTimer* scanTimer;
	bool updatingChecks;
};

}
