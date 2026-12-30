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

// The finished downloads and the finished uploads (win32/frames/finished): what the core remembers of the
// transfers that are over, once grouped by files and once grouped by users. One class is both windows.

#pragma once

#include "Frame.h"

#include <QString>

#include <memory>

class QCheckBox;
class QMenu;
class QTabWidget;
class QTreeView;

namespace nox {

class StatusCell;
class StatusMessage;

class FinishedModel;
class FinishedProxy;
struct FinishedRow;

class FinishedFrame : public Frame {
	Q_OBJECT

public:
	/** "FinishedDL" or "FinishedUL". */
	static const char* idOf(bool upload);

	explicit FinishedFrame(bool upload, QWidget* parent = nullptr);
	~FinishedFrame() override;

	bool isUpload() const { return upload; }
	QTabWidget* tabWidget() const { return tabs; }
	QTreeView* filesView() const { return files; }
	QTreeView* usersView() const { return users; }
	/** The switch of the downloads ("Only show fully downloaded files"); null for the uploads. */
	QCheckBox* onlyFullBox() const { return onlyFull; }
	/** The files and the users listed (what the filter lets through). */
	int fileCount() const;
	int userCount() const;
	/** The text of a status item for what the window shows now: 0 the count, 1 the bytes, 2 the speed. */
	QString statusText(int item) const;
	/** Shows the grouping by files with a file chosen; false when the file is not listed. */
	bool focusFile(const QString& file);
	/** The menu the right button gives on the chosen files, on the chosen users; null when nothing is chosen. The caller deletes it. */
	QMenu* makeFilesMenu();
	QMenu* makeUsersMenu();

	/** What the menus do. */
	void viewAsText();
	void openChosen();
	void openFolder();
	void removeChosenFiles();
	void removeChosenUsers();
	void removeAll();

	// What the core tells (on the thread of the window): a file or a user is new, changed or gone. `key` is the path
	// of a file, the CID of a user.
	void onAdded(bool byUser, const std::shared_ptr<FinishedRow>& row);
	void onUpdated(bool byUser, const QString& key);
	void onRemoved(bool byUser, const QString& key);
	void onRemovedAll();

Q_SIGNALS:
	/** A file is to be read in a text window. */
	void textRequested(const QString& file);
	/** A saved file list is to be browsed (its owner is known). */
	void listFileRequested(const QString& file, const QString& cid, const QString& hub, const QString& nick);
	/** Our own file list is to be browsed. */
	void ownListRequested();
	void privateChatRequested(const QString& cid, const QString& hub, const QString& nick);

private:
	class Listener;

	void updateStatus();
	QMenu* makeMenu(bool byUser);

	bool upload;
	QTabWidget* tabs;
	QTreeView* files;
	QTreeView* users;
	FinishedModel* fileModel;
	FinishedModel* userModel;
	FinishedProxy* fileProxy;
	FinishedProxy* userProxy;
	QCheckBox* onlyFull = nullptr;
	StatusCell* countLabel;
	StatusCell* bytesLabel;
	StatusCell* speedLabel;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
