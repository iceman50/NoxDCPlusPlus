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

// The file list of a user (win32/frames/filelist/DirectoryListingFrame): the folders on the left, what the chosen
// one holds on the right, and what can be done with it (download, find, match the queue, ...). The list is read from
// a file on another thread, or arrives in parts (partial lists) as folders are opened. The window of our own share
// is the same window.

#pragma once

#include "Frame.h"

#include <QString>
#include <QStringList>

#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QMenu;
class QModelIndex;
class QSplitter;
class QStackedLayout;
class QTimer;
class QToolBar;
class QTreeView;
class QWidget;

namespace nox {

class StatusCell;
class StatusMessage;

class FileListDirModel;
class FileListFilesModel;
class FileListFilesProxy;
struct FileListItem;

class FileListFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	/** The list of the user `cid` (the CID of ours for our own list), seen in the hub `hub` (may be empty); `nick` is
	what to call the user when the core knows no nick; `speed` is how fast the list came (bytes a second, 0 when it did
	not come). */
	FileListFrame(const QString& cid, const QString& hub, const QString& nick, qint64 speed, QWidget* parent = nullptr);
	~FileListFrame() override;

	QString cid() const { return userCid; }
	QString hub() const { return userHub; }
	/** How fast the list came, in bytes a second (0 when it did not come). */
	qint64 listSpeed() const { return speed; }
	/** Whether this is the list of our own share. */
	bool isOwn() const;

	/** Reads the list from a file (a list the core saved, or any list with such a name) and shows the folder `directory`
	(the top for none). The reading goes on in the background. With `later` it waits until the window is first shown. */
	void loadFile(const QString& path, const QString& directory, bool later = false);
	/** A partial list of the user came: `xml` is what was asked for. */
	void loadPartial(const QString& xml);
	void setSpeed(qint64 bytesPerSecond);

	bool isLoaded() const { return loaded; }
	bool isLoading() const { return loading; }
	QString errorText() const { return error; }
	/** The path the list was read from. */
	QString listPath() const;

	/** The folder chosen in the tree as the core writes it ("a\b\"; "" for the top). */
	QString currentDir() const;
	/** Chooses a folder of the tree by such a path; false when there is no such folder. */
	bool selectDir(const QString& path);
	/** The rows of the right side now, and the names in them. */
	int rowCount() const;
	QStringList names() const;
	/** The text of a status bar item: 0 the message, 1 speed, 2 total files, 3 total size, 4 chosen files, 5 chosen size. */
	QString statusText(int item) const;

	QTreeView* dirsView() const { return dirs; }
	QTreeView* filesView() const { return files; }
	QToolBar* toolBar() const { return navigation; }
	QToolBar* actionBar() const { return operations; }
	QComboBox* pathBox() const { return path; }
	QComboBox* findBox() const { return searchBox; }
	QComboBox* findMethodBox() const { return searchMethod; }
	QCheckBox* showTreeBox() const { return showTree; }
	bool findShown() const;

	/** The menu of the chosen files, of the chosen folder (the one chosen in the tree); null when nothing is chosen. The caller deletes it. */
	QMenu* makeFilesMenu();
	QMenu* makeDirMenu();

	void back();
	void forward();
	void up();
	/** Shows or hides the find bar. */
	void toggleFind();
	/** Looks for the next (previous) name that matches the text of the find bar, from the chosen row on, through all
	the folders that are loaded; false when there is none. */
	bool find(bool reverse);
	/** Matches the queue with this list. */
	void matchQueue();
	/** Asks for the whole list of the user, keeping the folder. */
	void downloadFullList();
	/** Removes from this list what another list holds. */
	void subtractList(const QString& file);

	/** The same as the menu items: what is chosen on the right (or in the tree) goes to a folder (the download folder for none). */
	void downloadChosen(const QString& target = QString(), bool tree = false);
	/** One file saved as `target` (a path with the name of the file). */
	void downloadTo(const QString& target);
	void viewChosenAsText();
	/** Shows (selects in the tree) the folder where a search of the ADL search found something. */
	void goToDirectory();

	/** The core tells (on the thread of the window) that the user came, went or changed. */
	void userChanged();

Q_SIGNALS:
	/** A search is wanted for a name or a hash (a SearchManager::TypeModes). */
	void searchRequested(const QString& text, int type, const QString& hub);
	void privateChatRequested(const QString& cid, const QString& hub, const QString& nick);
	/** A file of our own share is to be read in a text window (a file that was fetched goes through the queue). */
	void textRequested(const QString& file);
	/** The list is read (or could not be read: see errorText). */
	void finishedLoading();

protected:
	void showEvent(QShowEvent* event) override;
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	struct Data;
	class Listener;

	void finishLoad(bool ok, const QString& message, const QString& directory);
	void applyPartial(const QString& xml);
	void dirChosen();
	void updateTitle();
	void updateStatus();
	void initStatusText();
	void setMessage(const QString& text);
	void filesMenu(const QPoint& position);
	void dirsMenu(const QPoint& position);
	QMenu* makeMenu(bool tree);
	void openChosenRow(const QModelIndex& index);

	QString userCid, userHub, userNick;
	qint64 speed;
	bool loaded = false, loading = false, updating = false, searching = false;
	QString error;

	QWidget* content;
	QWidget* loadingPage;
	QStackedLayout* pages;
	QToolBar* navigation;
	QToolBar* operations;
	QComboBox* path;
	QWidget* findBar;
	QComboBox* searchBox;
	QComboBox* searchMethod;
	QSplitter* splitter;
	QTreeView* dirs;
	QTreeView* files;
	FileListDirModel* dirModel;
	FileListFilesModel* filesModel;
	FileListFilesProxy* proxy;
	QCheckBox* showTree;
	StatusMessage* messageLabel;
	StatusCell* speedLabel;
	StatusCell* totalFilesLabel;
	StatusCell* totalSizeLabel;
	StatusCell* chosenFilesLabel;
	StatusCell* chosenSizeLabel;
	QTimer* refresh;
	std::unique_ptr<Data> data;
};

} // namespace nox
