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

// The search window (win32/frames/search/SearchFrame): what to search for, the hubs to search, and the results,
// grouped by the file they are for.

#pragma once

#include "Core.h"
#include "Frame.h"
#include "ListFilter.h"

#include <QString>
#include <QStringList>

#include <memory>

#include <dcpp/forward.h>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QSplitter;
class QTimer;
class QTreeView;

namespace nox {

class StatusCell;
class StatusMessage;

class ListFilter;
class SearchModel;
class SearchProxy;
class WorkQueue;
struct SearchEntry;

class SearchFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	/** `type` is a SearchManager::TypeModes. A search for `text` is started at once when there is some; `hub` limits
	the window to one hub (all the hubs for none). */
	SearchFrame(const QString& text, int type, const QString& hub, QWidget* parent = nullptr);
	~SearchFrame() override;

	const QString& hubScope() const { return scope; }
	/** What the status line, the count and the dropped count say (for the self-test). */
	QString statusText() const;
	/** The results as they are in the list, grouped ones counted as the rows they have. */
	int resultCount() const;
	/** The rows shown (what the filter lets through). */
	int shownCount() const;
	QComboBox* searchBox() const { return searchEdit; }
	QComboBox* fileTypeBox() const { return fileType; }
	QListWidget* hubList() const { return hubs; }
	QTreeView* resultsView() const { return view; }
	ListFilter* listFilter() const { return filter; }
	/** The countries of the results are looked up again (the country database or the way countries are written changed). */
	void refreshCountries();
	/** The menu the right button gives on the chosen results (null when none is chosen); the caller deletes it. */
	QMenu* makeMenu();

public Q_SLOTS:
	void runSearch();
	/** Downloads the chosen results to the download folder. */
	void downloadSelected();
	void removeSelected();

Q_SIGNALS:
	/** Search for something else (the results' own "search for alternates"). `type` is a SearchManager::TypeModes. */
	void searchRequested(const QString& text, int type, const QString& hub);
	void privateChatRequested(const QString& cid, const QString& hub, const QString& nick);
	/** Browse the files of a user, in `directory` when that is not empty. */
	void fileListRequested(const QString& cid, const QString& hub, const QString& nick, const QString& directory);

private:
	class Listener;
	friend class Listener;
	struct HubData;
	enum class Download { Folder, Target, Whole };

	void fillFileType(const QString& select);
	void addResult(const dcpp::SearchResultPtr& result);
	void addDropped(int count = 1);
	void updateList();
	void updateStatusCount();
	void hubAdded(const HubData& data);
	void hubChanged(const HubData& data);
	void hubRemoved(const QString& url);
	void hubItemChanged(QListWidgetItem* item);
	/** Checks or unchecks a hub as the options of the hubs say; false when neither is on. */
	bool applyHubOptions(QListWidgetItem* item, bool op, bool secure);
	void download(Download mode, const QString& target);
	void downloadTo();
	void downloadWholeTo();
	void viewAsText();
	void contextMenu(const QPoint& position);
	void eachSecond();
	void setStatus(const QString& text);
	void setSearchTitle(const QString& text);
	QVector<SearchEntry*> selected() const;

	QString scope;
	int initialType;
	QSplitter* splitter;
	QWidget* options;
	QComboBox *searchEdit, *mode, *sizeUnit, *fileType;
	QLineEdit* sizeEdit;
	QListWidget* hubs;
	QCheckBox *onlyFree, *hideShared, *showOptions;
	QTreeView* view;
	SearchModel* model;
	SearchProxy* proxy;
	ListFilter* filter;
	ListFilter::Preparation preparation;
	StatusMessage* statusLabel;
	StatusCell *countLabel, *droppedLabel;
	QTimer* countdown;
	QString token;
	QStringList currentSearch;
	QStringList searchedHubs;
	QStringList targets;
	bool isHash = false;
	bool updatingHubs = false;
	int dropped = 0;
	/** From the threads of the core to the one of the window. */
	WorkQueue* queue;
	std::unique_ptr<Listener> listener;
	bool restored = false;
};

} // namespace nox
