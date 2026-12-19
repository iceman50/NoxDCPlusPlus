/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The dialogs of the favorite hubs: the properties of one hub (win32/frames/favorites/FavHubProperties) and the
// groups of hubs (FavHubGroupsDlg).

#pragma once

#include "Core.h"

#include <QDialog>

#include <map>
#include <optional>
#include <set>
#include <string>

#include <dcpp/favorites/FavoriteManager.h>

class QComboBox;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace nox {

class ShareProfileBox;

/** Fields a hub and a group of hubs both have: the user's identification, and four settings that may be left to the
default. */
struct HubSettingsFields {
	QLineEdit *nick = nullptr, *description = nullptr, *email = nullptr, *userIp = nullptr, *userIp6 = nullptr;
	QComboBox *showJoins = nullptr, *favShowJoins = nullptr, *logMainChat = nullptr, *allowPrivatePeers = nullptr;

	void read(const dcpp::HubSettings& settings);
	void write(dcpp::HubSettings& settings) const;
};

class FavHubProperties : public QDialog {
	Q_OBJECT

public:
	/** Changes `entry` (a new entry that is not stored yet, or one that is) when OK is clicked. */
	FavHubProperties(QWidget* parent, dcpp::FavoriteHubEntry* entry);

	void done(int code) override;

private:
	void manageGroups();
	void fillGroups();
	void updateInheritedShare();

	dcpp::FavoriteHubEntry* entry;
	QLineEdit *name, *tabText, *address, *hubDescription, *password;
	QComboBox *encoding = nullptr, *groups, *userIconSize;
	HubSettingsFields fields;
	ShareProfileBox* shareProfile;
};

class FavHubGroupsDialog : public QDialog {
	Q_OBJECT

public:
	/** `parentEntry` is the hub whose dialog this was opened from: removing a group removes its hubs but not this one. */
	FavHubGroupsDialog(QWidget* parent, dcpp::FavoriteHubEntry* parentEntry = nullptr);

	void done(int code) override;

private:
	void selectionChanged();
	void add();
	void update();
	void removeSelected();
	dcpp::FavHubGroupSettings settings() const;
	bool addable(const QString& name, const QTreeWidgetItem* ignore = nullptr);
	void addRow(const QString& name, const dcpp::FavHubGroupSettings& group);
	void select(const QString& name);
	std::optional<std::set<std::string>> shareOf(const dcpp::FavoriteHubEntry& entry) const;

	dcpp::FavoriteHubEntry* parentEntry;
	QTreeWidget* list;
	QPushButton *updateButton, *removeButton;
	QLineEdit* name;
	HubSettingsFields fields;
	ShareProfileBox* shareProfile;
	/** The groups as the dialog has them now; the rows of the list show their names. */
	std::map<std::string, dcpp::FavHubGroupSettings> groups;
	std::map<dcpp::FavoriteHubEntry*, std::optional<std::set<std::string>>> initialProfiles;
};

} // namespace nox
