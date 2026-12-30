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

// The download queue (win32/frames/queue/QueueFrame): the folders the files go to on the left, the files of the
// chosen folder on the right, and what can be done with them (priority, move, remove, sources, ...).

#pragma once

#include "Frame.h"

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

class QAction;
class QCheckBox;
class QMenu;
class QSplitter;
class QTimer;
class QToolBar;
class QTreeView;

namespace nox {

class StatusCell;
class StatusMessage;

class QueueDirModel;
class QueueFilesModel;
class QueueFilesProxy;
struct QueueEntry;

class QueueFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	explicit QueueFrame(QWidget* parent = nullptr);
	~QueueFrame() override;

	/** The files in the queue, and the sizes of the ones that are not file lists (the counters of the status bar). */
	int itemCount() const { return totalItems; }
	qint64 totalSize() const { return totalBytes; }
	/** The files shown on the right now. */
	int shownCount() const;
	/** The text of a status bar item ("Items: 1", "Size: 2 KiB", "Files: 3", "Size: 4 KiB", then the message), for the self-test. */
	QString statusText(int item) const;
	QTreeView* filesView() const { return files; }
	QTreeView* dirsView() const { return dirs; }
	QToolBar* toolBar() const { return toolbar; }
	QCheckBox* showTreeBox() const { return showTree; }
	/** The folder chosen in the tree (what it holds is on the right), "" for none. */
	QString currentDir() const { return curDir; }
	/** Chooses a folder of the tree; false when there is no such. */
	bool selectDir(const QString& dir);
	/** The folders of the tree, as the nodes show them: the text of the node and its folder, depth first. */
	QStringList dirTexts() const;
	/** The menu the right button gives on the chosen files, on the chosen folder; null when nothing is chosen. The caller deletes it. */
	QMenu* makeFilesMenu();
	QMenu* makeDirMenu();

	/** Moves the chosen files: to the one file name `target` for a single file, to the folder `target` for several. */
	void moveSelectedTo(const QString& target);
	/** Moves the chosen folder with what is under it to the folder `target`. */
	void moveDirTo(const QString& target);
	void changePriority(bool increase);
	void setPriority(int priority);
	/** Removes what is chosen (the folder when the tree has the focus), after asking when the settings say so. */
	void removeChosen();
	/** Applies what is waiting (a changed tree, counters) at once. */
	void flush();

Q_SIGNALS:
	/** Search for alternates of a file, by its hash. */
	void searchRequested(const QString& text, int type, const QString& hub);
	void privateChatRequested(const QString& cid, const QString& hub, const QString& nick);
	void fileListRequested(const QString& cid, const QString& hub, const QString& nick, const QString& directory);

private:
	class Listener;
	friend class Listener;

	void addQueueList(const std::vector<std::shared_ptr<QueueEntry>>& list);
	void addEntry(const std::shared_ptr<QueueEntry>& entry, bool single);
	void onAdded(const std::shared_ptr<QueueEntry>& entry);
	void onRemoved(const QString& target);
	void onUpdated(const std::shared_ptr<QueueEntry>& entry);
	void onMessage(const QString& target, const QString& message);
	QueueEntry* find(const QString& target) const;

	void rebuildTree();
	void scheduleTree();
	void updateFiles();
	void updateStatus();
	void reEvaluateToolbar();
	void setUsingDirs(bool on);
	void treeSelectionChanged();
	void dirsMenu(const QPoint& position);
	void filesMenu(const QPoint& position);
	void moveChosen();
	void removeSelectedFiles();
	void removeSelectedDir();
	bool confirmRemoval();
	void recheckSelected();
	void changeOne(QueueEntry* entry, bool increase);
	QVector<QueueEntry*> selectedFiles() const;
	QVector<QueueEntry*> entriesUnder(const QString& dir) const;
	void moveDirEntries(const QString& dir, const QString& target);
	void addPriorityMenu(QMenu* menu);

	QToolBar* toolbar;
	QSplitter* splitter;
	QTreeView* dirs;
	QTreeView* files;
	QueueDirModel* dirModel;
	QueueFilesModel* filesModel;
	QueueFilesProxy* proxy;
	QCheckBox* showTree;
	StatusMessage* messageLabel;
	StatusCell *partialCount, *partialBytes, *totalCount, *totalBytesLabel;
	QAction *startAction, *pauseAction, *increaseAction, *decreaseAction, *removeAction;
	QTimer* refresh;

	// Every file of the queue by its target, and by the folder it is in.
	QHash<QString, std::shared_ptr<QueueEntry>> entries;
	QHash<QString, QVector<QueueEntry*>> directories;
	QString curDir;
	QString fileListsDir;
	QString visibleDir;
	QSet<QString> expanded;
	QSet<QString> seenRoots;
	bool loading = false;
	bool treeDirty = false;
	bool statusDirty = true;
	bool totalDirty = true;
	bool usingDirs = false;
	int totalItems = 0;
	qint64 totalBytes = 0;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
