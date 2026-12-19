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

#include "FileListModels.h"

#include "Convert.h"
#include "settings/Icons.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFont>
#include <QIcon>

#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

namespace nox {

const bool fileListNumerical[FileListColumnCount] = { false, false, true, true, false, false };
const int fileListWidth[FileListColumnCount] = { 300, 60, 80, 100, 300, 130 };
const char* const fileListColumnName[FileListColumnCount] = {
	QT_TRANSLATE_NOOP("nox::FileListFrame", "File"), QT_TRANSLATE_NOOP("nox::FileListFrame", "Type"),
	QT_TRANSLATE_NOOP("nox::FileListFrame", "Size"), QT_TRANSLATE_NOOP("nox::FileListFrame", "Exact size"),
	QT_TRANSLATE_NOOP("nox::FileListFrame", "TTH"), QT_TRANSLATE_NOOP("nox::FileListFrame", "Date")
};

int64_t computeSizes(const dcpp::DirectoryListing& listing, ListDirectory* directory, DirectorySizes& sizes) {
	if(listing.getAbort()) {
		throw dcpp::Exception();
	}
	int64_t total = directory->getSize();
	for(auto* child : directory->directories) {
		const int64_t childTotal = computeSizes(listing, child, sizes);
		total += childTotal;
		sizes[child] = child->getComplete() ? childTotal : child->getRemoteSize();
	}
	return total;
}

namespace {

/** The icon of a folder; one that is not complete (what it holds is not known yet) is dimmed. */
QIcon folderIcon(bool complete) {
	static const QIcon whole = resIcon("Directory");
	static const QIcon partial = [] {
		QIcon icon;
		icon.addPixmap(whole.pixmap(16, 16, QIcon::Disabled));
		return icon;
	}();
	return complete ? whole : partial;
}

} // namespace

// The folders.

FileListDirModel::FileListDirModel(QObject* parent) : QAbstractItemModel(parent) { }

void FileListDirModel::setRoot(ListDirectory* root) {
	// Within a rebuild the reset is the one of the rebuild; a second one inside it would be told twice.
	if(!rebuilding) {
		beginResetModel();
	}
	children.clear();
	rows.clear();
	rootDirectory = root;
	if(!rebuilding) {
		endResetModel();
	}
}

void FileListDirModel::setTitle(const QString& text) {
	title = text;
	if(rootDirectory) {
		const auto top = indexOf(rootDirectory);
		Q_EMIT dataChanged(top, top);
	}
}

void FileListDirModel::beginRebuild() {
	if(rebuilding) {
		return;
	}
	rebuilding = true;
	beginResetModel();
	children.clear();
	rows.clear();
}

void FileListDirModel::endRebuild() {
	// The first load has no rebuild before it (setRoot told the views already).
	if(!rebuilding) {
		return;
	}
	rebuilding = false;
	endResetModel();
}

void FileListDirModel::refresh(const ListDirectory* directory) {
	const auto at = indexOf(directory);
	if(at.isValid()) {
		Q_EMIT dataChanged(at, at);
	}
}

ListDirectory* FileListDirModel::dirAt(const QModelIndex& index) const {
	return index.isValid() ? static_cast<ListDirectory*>(index.internalPointer()) : nullptr;
}

const std::vector<ListDirectory*>& FileListDirModel::kids(const ListDirectory* directory) const {
	auto found = children.find(directory);
	if(found == children.end()) {
		found = children.emplace(directory, std::vector<ListDirectory*>()).first;
		auto& list = found->second;
		list.reserve(directory->directories.size());
		for(auto* child : directory->directories) {
			rows[child] = static_cast<int>(list.size());
			list.push_back(child);
		}
	}
	return found->second;
}

int FileListDirModel::rowOf(const ListDirectory* directory) const {
	if(directory == rootDirectory) {
		return 0;
	}
	const auto* up = directory->getParent();
	if(!up) {
		return -1;
	}
	kids(up);
	const auto found = rows.find(directory);
	return found == rows.end() ? -1 : found->second;
}

QModelIndex FileListDirModel::indexOf(const ListDirectory* directory) const {
	if(!directory) {
		return QModelIndex();
	}
	const int row = rowOf(directory);
	return row < 0 ? QModelIndex() : createIndex(row, 0, const_cast<ListDirectory*>(directory));
}

QModelIndex FileListDirModel::index(int row, int column, const QModelIndex& parent) const {
	if(column != 0 || row < 0) {
		return QModelIndex();
	}
	if(!parent.isValid()) {
		return row == 0 && rootDirectory ? createIndex(0, 0, rootDirectory) : QModelIndex();
	}
	const auto& list = kids(dirAt(parent));
	return row < static_cast<int>(list.size()) ? createIndex(row, 0, list[row]) : QModelIndex();
}

QModelIndex FileListDirModel::parent(const QModelIndex& index) const {
	const auto* directory = dirAt(index);
	if(!directory || directory == rootDirectory) {
		return QModelIndex();
	}
	return indexOf(directory->getParent());
}

int FileListDirModel::rowCount(const QModelIndex& parent) const {
	if(!parent.isValid()) {
		return rootDirectory ? 1 : 0;
	}
	return static_cast<int>(kids(dirAt(parent)).size());
}

int FileListDirModel::columnCount(const QModelIndex&) const {
	return 1;
}

bool FileListDirModel::hasChildren(const QModelIndex& parent) const {
	if(!parent.isValid()) {
		return rootDirectory != nullptr;
	}
	return !dirAt(parent)->directories.empty();
}

QVariant FileListDirModel::data(const QModelIndex& index, int role) const {
	const auto* directory = dirAt(index);
	if(!directory) {
		return QVariant();
	}
	switch(role) {
	case Qt::DisplayRole:
		return directory == rootDirectory ? title : qs(dcpp::Text::toDisplayName(directory->getName()));
	case Qt::DecorationRole:
		return folderIcon(directory->getComplete());
	case Qt::FontRole:
		// What the ADL search found is set apart.
		if(directory->getAdls()) {
			QFont font = QApplication::font();
			font.setBold(true);
			return font;
		}
		break;
	}
	return QVariant();
}

// The rows of a folder.

QString FileListItem::name() const {
	return qs(dcpp::Text::toDisplayName(file ? file->getName() : directory->getName()));
}

void FileListItem::make() const {
	if(made) {
		return;
	}
	made = true;
	text[FileListName] = name();
	if(file) {
		QString type = qs(dcpp::Util::getFileExt(ss(text[FileListName])));
		if(type.startsWith(QLatin1Char('.'))) {
			type.remove(0, 1);
		}
		text[FileListType] = type;
		text[FileListExactSize] = qs(dcpp::Util::formatExactSize(size));
		text[FileListSize] = qs(dcpp::Util::formatBytes(size));
		text[FileListTth] = qs(file->getTTH().toBase32());
	} else {
		text[FileListExactSize] = size >= 0 ? qs(dcpp::Util::formatExactSize(size)) : QStringLiteral("?");
		text[FileListSize] = size >= 0 ? qs(dcpp::Util::formatBytes(size)) : QStringLiteral("?");
	}
	if(date > 0) {
		text[FileListDate] = qs(dcpp::Util::formatTime("%Y-%m-%d %H:%M", static_cast<time_t>(date)));
	}
}

FileListFilesModel::FileListFilesModel(QObject* parent) : QAbstractTableModel(parent) { }

void FileListFilesModel::setDirectory(ListDirectory* directory, const DirectorySizes* sizes) {
	beginResetModel();
	shown = directory;
	items.clear();
	if(directory) {
		items.reserve(directory->directories.size() + directory->files.size());
		for(auto* child : directory->directories) {
			FileListItem item;
			item.directory = child;
			const auto found = sizes ? sizes->find(child) : DirectorySizes::const_iterator();
			item.size = sizes && found != sizes->end() ? found->second : (child->getComplete() ? child->getTotalSize() : child->getRemoteSize());
			item.date = static_cast<qint64>(child->getRemoteDate());
			items.push_back(item);
		}
		for(auto* file : directory->files) {
			FileListItem item;
			item.file = file;
			item.size = file->getSize();
			item.date = static_cast<qint64>(file->getRemoteDate());
			items.push_back(item);
		}
	}
	endResetModel();
}

int FileListFilesModel::rowCount(const QModelIndex& parent) const {
	return parent.isValid() ? 0 : static_cast<int>(items.size());
}

int FileListFilesModel::columnCount(const QModelIndex& parent) const {
	return parent.isValid() ? 0 : static_cast<int>(FileListColumnCount);
}

QVariant FileListFilesModel::headerData(int section, Qt::Orientation orientation, int role) const {
	if(orientation != Qt::Horizontal || section < 0 || section >= FileListColumnCount) {
		return QVariant();
	}
	if(role == Qt::DisplayRole) {
		return QCoreApplication::translate("nox::FileListFrame", fileListColumnName[section]);
	}
	if(role == Qt::TextAlignmentRole && fileListNumerical[section]) {
		return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
	}
	return QVariant();
}

QVariant FileListFilesModel::data(const QModelIndex& index, int role) const {
	const auto* row = index.isValid() ? item(index.row()) : nullptr;
	if(!row) {
		return QVariant();
	}
	const int column = index.column();
	switch(role) {
	case Qt::DisplayRole:
		row->make();
		return row->text[column];
	case Qt::DecorationRole: {
		static const QIcon file = resIcon("File");
		if(column != FileListName) {
			return QVariant();
		}
		return row->isDirectory() ? folderIcon(row->directory->getComplete()) : file;
	}
	case Qt::TextAlignmentRole:
		return fileListNumerical[column] ? QVariant(static_cast<int>(Qt::AlignRight | Qt::AlignVCenter)) : QVariant();
	case Qt::FontRole:
		if((row->file && row->file->getAdls()) || (row->directory && row->directory->getAdls())) {
			QFont font = QApplication::font();
			font.setBold(true);
			return font;
		}
		break;
	}
	return QVariant();
}

FileListFilesProxy::FileListFilesProxy(QObject* parent) : QSortFilterProxyModel(parent) {
	setDynamicSortFilter(false);
}

const FileListItem* FileListFilesProxy::itemAt(const QModelIndex& index) const {
	return index.isValid() ? static_cast<FileListFilesModel*>(sourceModel())->item(mapToSource(index).row()) : nullptr;
}

bool FileListFilesProxy::lessThan(const QModelIndex& left, const QModelIndex& right) const {
	const auto* model = static_cast<FileListFilesModel*>(sourceModel());
	const auto* a = model->item(left.row());
	const auto* b = model->item(right.row());
	if(!a || !b) {
		return false;
	}
	if(a->isDirectory() != b->isDirectory()) {
		return a->isDirectory();
	}
	switch(left.column()) {
	case FileListSize:
	case FileListExactSize:
		return a->size < b->size;
	case FileListDate:
		return a->date < b->date;
	default:
		a->make();
		b->make();
		return QString::compare(a->text[left.column()], b->text[left.column()], Qt::CaseInsensitive) < 0;
	}
}

} // namespace nox
