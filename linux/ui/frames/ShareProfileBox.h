/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The "Shared folders" box of the favorite hub dialogs: which of the shared virtual folders a hub, or a group of
// hubs, shares (win32/components/ShareProfileBox). Without a profile of its own a hub shares what its group
// shares, or else the default share.

#pragma once

#include <QGroupBox>
#include <QHash>
#include <QString>

#include <optional>
#include <set>
#include <string>

class QCheckBox;
class QTreeWidget;
class QTreeWidgetItem;

namespace nox {

class ShareProfileBox : public QGroupBox {
	Q_OBJECT

public:
	explicit ShareProfileBox(QWidget* parent = nullptr);

	/** What "use the share this hub would have without a profile" says, and the folders that share is (none for the
	default share). */
	void setInherited(const QString& text, const std::optional<std::set<std::string>>& folders);
	/** A profile of its own, or none. */
	void setProfile(const std::optional<std::set<std::string>>& profile);
	std::optional<std::set<std::string>> profile() const;

private:
	void fill(const std::optional<std::set<std::string>>& profile);
	void onItemChanged(QTreeWidgetItem* item);

	QCheckBox* inherit;
	QTreeWidget* folders;
	QHash<QTreeWidgetItem*, std::set<std::string>> folderPaths;
	std::set<std::string> selected;
	std::optional<std::set<std::string>> inherited;
	bool updating = false;
};

} // namespace nox
