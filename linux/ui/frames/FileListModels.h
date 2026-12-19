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

// What the file list window shows of a DirectoryListing of the core: the tree of folders on the left and the rows of
// the chosen folder on the right. They read the listing as they are asked, so a listing of a hundred thousand files
// costs nothing until a folder is opened. Not a header of a class with signals: it may include the core.

#pragma once

#include "Core.h"

#include <QAbstractItemModel>
#include <QSortFilterProxyModel>
#include <QString>

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <dcpp/filelist/DirectoryListing.h>

namespace nox {

typedef dcpp::DirectoryListing::Directory ListDirectory;
typedef dcpp::DirectoryListing::File ListFile;
/** The size of every folder (what is shown for it: the total of what it holds when it is complete, the size its owner
told when it is not). */
typedef std::unordered_map<const ListDirectory*, int64_t> DirectorySizes;

/** Fills `sizes` for the folder and all under it, adding up the files in one pass. Throws when the listing is aborted. */
int64_t computeSizes(const dcpp::DirectoryListing& listing, ListDirectory* directory, DirectorySizes& sizes);

enum FileListColumn { FileListName, FileListType, FileListSize, FileListExactSize, FileListTth, FileListDate, FileListColumnCount };
extern const bool fileListNumerical[FileListColumnCount];
extern const int fileListWidth[FileListColumnCount];
extern const char* const fileListColumnName[FileListColumnCount];

/** The folders of a listing as a tree. The only top item is the root of the listing, which shows `title`. */
class FileListDirModel : public QAbstractItemModel {
public:
	explicit FileListDirModel(QObject* parent = nullptr);

	void setRoot(ListDirectory* root);
	ListDirectory* root() const { return rootDirectory; }
	void setTitle(const QString& text);
	/** The listing is about to change (folders come or go, or are complete now): the rows are asked for again after.
	endRebuild does nothing when no rebuild was begun. */
	void beginRebuild();
	void endRebuild();
	/** The look of one folder changed (complete now). */
	void refresh(const ListDirectory* directory);

	ListDirectory* dirAt(const QModelIndex& index) const;
	QModelIndex indexOf(const ListDirectory* directory) const;

	QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override;
	QModelIndex parent(const QModelIndex& index) const override;
	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent = QModelIndex()) const override;
	bool hasChildren(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

private:
	const std::vector<ListDirectory*>& kids(const ListDirectory* directory) const;
	int rowOf(const ListDirectory* directory) const;

	ListDirectory* rootDirectory = nullptr;
	bool rebuilding = false;
	QString title;
	mutable std::unordered_map<const ListDirectory*, std::vector<ListDirectory*>> children;
	mutable std::unordered_map<const ListDirectory*, int> rows;
};

/** A row of the right side: a folder or a file, with the text of its columns made when it is first needed. */
struct FileListItem {
	ListFile* file = nullptr;
	ListDirectory* directory = nullptr;
	int64_t size = 0;
	qint64 date = 0;
	mutable bool made = false;
	mutable QString text[FileListColumnCount];

	bool isDirectory() const { return directory != nullptr; }
	/** The name of it as the window shows it (the core's name, made fit to display). */
	QString name() const;
	void make() const;
};

/** What a folder holds: its subfolders and then its files. */
class FileListFilesModel : public QAbstractTableModel {
public:
	explicit FileListFilesModel(QObject* parent = nullptr);

	/** Shows what a folder holds (nothing for null). The sizes of the subfolders come from `sizes`. */
	void setDirectory(ListDirectory* directory, const DirectorySizes* sizes);
	ListDirectory* directory() const { return shown; }
	const FileListItem* item(int row) const { return row >= 0 && row < static_cast<int>(items.size()) ? &items[row] : nullptr; }

	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

private:
	ListDirectory* shown = nullptr;
	std::vector<FileListItem> items;
};

/** Folders before files whatever the column; then by the column (sizes and dates by value). */
class FileListFilesProxy : public QSortFilterProxyModel {
public:
	explicit FileListFilesProxy(QObject* parent = nullptr);

	const FileListItem* itemAt(const QModelIndex& index) const;

protected:
	bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;
};

} // namespace nox
