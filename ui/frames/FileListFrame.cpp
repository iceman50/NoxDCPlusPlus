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

#include "FileListFrame.h"

#include "FileListModels.h"

#include "Convert.h"
#include "Core.h"
#include "FileDialogs.h"
#include "FilePickers.h"
#include "LineEdit.h"
#include "MagnetDialog.h"
#include "MenuTitle.h"
#include "StatusRow.h"
#include "TableState.h"
#include "UserCommands.h"
#include "UserMenu.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"
#ifdef Q_OS_WIN
#include "win/ShellMenu.h"
#endif

#include <QAction>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QShortcut>
#include <QShowEvent>
#include <QSplitter>
#include <QStackedLayout>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <set>
#include <thread>
#include <vector>

#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/hub/ClientManagerListener.h>
#include <dcpp/modules/ADLSearch.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/OnlineUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/StringMatch.h>
#include <dcpp/util/text/Text.h>

namespace nox {

const char* const FileListFrame::id = "DirectoryListing";

namespace {

QString display(const std::string& text) {
	return qs(dcpp::Text::toDisplayName(text));
}

bool shiftHeld() {
	return QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
}

/** What was asked for in the find bar before, newest first (shared by the windows, as in the older Windows program). */
struct Search {
	QString text;
	int method;
};
std::vector<Search> lastSearches;

} // namespace

class FileListFrame::Listener : public dcpp::ClientManagerListener {
public:
	Listener(FileListFrame* owner, dcpp::UserPtr user) : owner(owner), user(std::move(user)) {
		dcpp::ClientManager::getInstance()->addListener(this);
	}
	~Listener() override { dcpp::ClientManager::getInstance()->removeListener(this); }

private:
	void changed() {
		// (Once for all that comes until the window gets to it.)
		if(!told.exchange(true)) {
			QMetaObject::invokeMethod(owner, [this] {
				told = false;
				owner->userChanged();
			}, Qt::QueuedConnection);
		}
	}

	void on(dcpp::ClientManagerListener::UserUpdated, const dcpp::OnlineUser& online) noexcept override {
		if(online.getUser() == user) {
			changed();
		}
	}
	void on(dcpp::ClientManagerListener::UserConnected, const dcpp::UserPtr& other) noexcept override {
		if(other == user) {
			changed();
		}
	}
	void on(dcpp::ClientManagerListener::UserDisconnected, const dcpp::UserPtr& other) noexcept override {
		if(other == user) {
			changed();
		}
	}

	FileListFrame* owner;
	dcpp::UserPtr user;
	std::atomic<bool> told { false };
};

/** Everything of the window that is typed by the core. */
struct FileListFrame::Data {
	explicit Data(FileListFrame& frame) : f(frame) { }

	FileListFrame& f;
	dcpp::HintedUser user;
	std::unique_ptr<dcpp::DirectoryListing> dl;
	/** The file the list is read from, with no compression extension. */
	std::string path;
	DirectorySizes sizes;
	std::thread loader;
	/** The user DownloadManager::beginBrowsing was called for, once a partial list came; ended on closing. */
	dcpp::UserPtr browsing;
	std::deque<std::string> history;
	size_t historyIndex = 0;
	ListDirectory* curDir = nullptr;
	std::string waitingPath;
	QString waitingDir;
	bool waiting = false;
	QStringList waitingPartials;
	std::unique_ptr<Listener> listener;

	~Data() {
		stopLoader();
	}

	void stopLoader() {
		if(loader.joinable()) {
			dl->setAbort(true);
			loader.join();
		}
	}

	ListDirectory* chosenDir() const { return f.dirModel->dirAt(f.dirs->currentIndex()); }

	/** The rows chosen on the right, in the order they are shown. */
	std::vector<const FileListItem*> chosenItems() const {
		auto rows = f.files->selectionModel()->selectedRows();
		std::sort(rows.begin(), rows.end(), [](const QModelIndex& a, const QModelIndex& b) { return a.row() < b.row(); });
		std::vector<const FileListItem*> result;
		for(const auto& index : rows) {
			if(auto* item = f.proxy->itemAt(index)) {
				result.push_back(item);
			}
		}
		return result;
	}

	/** The folder at the end of a path ("a\b\"), the root for an empty path; null when there is none. */
	ListDirectory* locate(const std::string& where) const {
		ListDirectory* current = dl->getRoot();
		size_t start = 0;
		while(start < where.size()) {
			auto end = where.find('\\', start);
			if(end == std::string::npos) {
				end = where.size();
			}
			const auto name = where.substr(start, end - start);
			start = end + 1;
			if(name.empty()) {
				continue;
			}
			ListDirectory* next = nullptr;
			for(auto* child : current->directories) {
				if(child->getName() == name) {
					next = child;
					break;
				}
			}
			if(!next) {
				return nullptr;
			}
			current = next;
		}
		return current;
	}

	/** The folder chosen in the tree, as the core writes a folder; empty for the top. */
	std::string chosenPath() const {
		auto* d = chosenDir();
		return d && d != dl->getRoot() ? dl->getPath(d) : std::string();
	}

	/** Chooses a folder in the tree (which shows it). */
	void choose(ListDirectory* d) {
		const auto index = f.dirModel->indexOf(d);
		if(!index.isValid()) {
			return;
		}
		for(auto up = index.parent(); up.isValid(); up = up.parent()) {
			f.dirs->expand(up);
		}
		f.dirs->setCurrentIndex(index);
		f.dirs->scrollTo(index);
	}

	bool choosePath(const std::string& where) {
		auto* d = locate(where);
		if(!d) {
			return false;
		}
		choose(d);
		return true;
	}

	/** Shows what a folder holds on the right. */
	void changeDir(ListDirectory* d) {
		try {
			d->ensureFiles();
		} catch(const dcpp::Exception& e) {
			f.setMessage(qs(e.getError()));
			return;
		}
		f.updating = true;
		f.filesModel->setDirectory(nullptr, nullptr);
		if(curDir && curDir != d && curDir->hasCachedFiles()) {
			curDir->releaseFiles();
		}
		curDir = d;
		f.filesModel->setDirectory(d, &sizes);
		f.updating = false;
		f.updateStatus();
	}

	void addHistory(const std::string& name) {
		history.erase(history.begin() + static_cast<std::ptrdiff_t>(historyIndex), history.end());
		while(history.size() > 25) {
			history.pop_front();
		}
		history.push_back(name);
		historyIndex = history.size();
	}

	void showHistory() {
		QSignalBlocker blocker(f.path);
		f.path->clear();
		for(const auto& entry : history) {
			f.path->addItem(entry.empty() ? f.title() : display(entry), qs(entry));
		}
		f.path->setCurrentIndex(static_cast<int>(historyIndex) - 1);
	}

	void rebuildSizes() {
		sizes.clear();
		try {
			computeSizes(*dl, dl->getRoot(), sizes);
		} catch(const dcpp::Exception&) { }
	}

	/** The listing is about to be changed from here: nothing of the windows may point into it meanwhile. */
	void detach() {
		f.filesModel->setDirectory(nullptr, nullptr);
		curDir = nullptr;
		f.dirModel->beginRebuild();
	}

	/** And it is changed: show the tree again, with a folder chosen (the top when there is no such folder). */
	void attach(const std::string& where) {
		rebuildSizes();
		f.dirModel->endRebuild();
		auto* d = locate(where);
		if(!d) {
			d = dl->getRoot();
		}
		// A selection that is the same as before does not tell, so start from none.
		f.dirs->setCurrentIndex(QModelIndex());
		choose(d);
		f.dirs->expand(f.dirModel->indexOf(dl->getRoot()));
	}

	void startLoad(const std::string& file, const QString& directory) {
		f.loading = true;
		f.pages->setCurrentWidget(f.loadingPage);
		f.updateTitle();
		auto* listing = dl.get();
		loader = std::thread([this, listing, file, directory] {
			bool ok = true;
			QString message;
			DirectorySizes found;
			try {
				listing->loadFile(file);
				dcpp::ADLSearchManager::getInstance()->matchListing(*listing);
				computeSizes(*listing, listing->getRoot(), found);
			} catch(const dcpp::Exception& e) {
				ok = false;
				message = qs(e.getError());
			} catch(const std::exception& e) {
				ok = false;
				message = QString::fromUtf8(e.what());
			}
			auto result = std::make_shared<DirectorySizes>(std::move(found));
			QMetaObject::invokeMethod(&f, [this, ok, message, directory, result] {
				if(loader.joinable()) {
					loader.join();
				}
				sizes = std::move(*result);
				f.finishLoad(ok, message, directory);
			}, Qt::QueuedConnection);
		});
	}

	/** Downloads one row to a folder (a folder is downloaded with what is under it). */
	void download(const FileListItem* item, const QString& folder, bool view) {
		try {
			const auto target = ss(systemFolder(folder));
			if(item->file) {
				if(view) {
					dcpp::File::deleteFile(target + dcpp::Util::validateFileName(item->file->getName()));
				}
				dl->download(item->file, target + ss(item->name()), view, shiftHeld() || view);
			} else if(!view) {
				dl->download(item->directory, target, shiftHeld());
			}
		} catch(const dcpp::Exception& e) {
			f.setMessage(qs(e.getError()));
		}
	}
};

FileListFrame::FileListFrame(const QString& cid, const QString& hub, const QString& nick, qint64 speed, QWidget* parent) :
	Frame(QString::fromLatin1(id), parent), userCid(cid), userHub(hub), userNick(nick), speed(speed), data(std::make_unique<Data>(*this))
{
	setIcon(resIcon("Directory"));
	setHelpId("IDH_FILE_LIST");
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* clients = dcpp::ClientManager::getInstance();

	const auto me = clients->getMe();
	dcpp::UserPtr owner = me && qs(me->getCID().toBase32()) == cid ? me : clients->getUser(dcpp::CID(ss(cid)));
	data->user = dcpp::HintedUser(owner, ss(hub));
	data->dl = std::make_unique<dcpp::DirectoryListing>(data->user);

	pages = new QStackedLayout(this);
	content = new QWidget(this);
	loadingPage = new QLabel(tr("Loading the file list..."), this);
	loadingPage->setObjectName(QStringLiteral("fileListLoading"));
	static_cast<QLabel*>(loadingPage)->setAlignment(Qt::AlignCenter);
	pages->addWidget(content);
	pages->addWidget(loadingPage);

	auto* outer = new QVBoxLayout(content);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// The bar above: back, forward, up, where we are, and what can be done with the whole list.
	{
		auto* row = new QHBoxLayout();
		row->setContentsMargins(2, 2, 2, 2);
		navigation = new QToolBar(content);
		navigation->setAccessibleName(tr("Toolbar"));
		navigation->setObjectName(QStringLiteral("fileListNavigation"));
		navigation->setToolButtonStyle(Qt::ToolButtonIconOnly);
		auto* backAction = navigation->addAction(resIcon("Left"), tr("Back"), this, [this] { back(); });
		auto* forwardAction = navigation->addAction(resIcon("Right"), tr("Forward"), this, [this] { forward(); });
		auto* upAction = navigation->addAction(resIcon("Up"), tr("Up one level"), this, [this] { up(); });
		backAction->setObjectName(QStringLiteral("fileListBack"));
		forwardAction->setObjectName(QStringLiteral("fileListForward"));
		upAction->setObjectName(QStringLiteral("fileListUp"));
		setHelp(backAction, "IDH_FILE_LIST_BACK");
		setHelp(forwardAction, "IDH_FILE_LIST_FORWARD");
		setHelp(upAction, "IDH_FILE_LIST_UP");
		row->addWidget(navigation);
		path = new QComboBox(content);
		path->setAccessibleName(tr("Folder"));
		path->setObjectName(QStringLiteral("fileListPath"));
		limitWidth(path, 20);
		setHelp(path, "IDH_FILE_LIST");
		row->addWidget(path, 1);
		operations = new QToolBar(content);
		operations->setAccessibleName(tr("File List"));
		operations->setObjectName(QStringLiteral("fileListOperations"));
		operations->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		auto* subtract = operations->addAction(tr("Subtract list"), this, [this] {
			const auto file = filedialogs::openFile(this, tr("Subtract list"), qs(dcpp::Util::getListPath()),
				tr("File Lists (*.xml.bz2 *.xml.zst *.xml);;All files (*)"));
			if(!file.isEmpty()) {
				subtractList(file);
			}
		});
		auto* match = operations->addAction(tr("Match queue"), this, [this] { matchQueue(); });
		auto* full = operations->addAction(tr("Download full list"), this, [this] { downloadFullList(); });
		auto* find = operations->addAction(resIcon("Search"), tr("Find"), this, [this] { toggleFind(); });
		subtract->setObjectName(QStringLiteral("fileListSubtract"));
		match->setObjectName(QStringLiteral("fileListMatch"));
		full->setObjectName(QStringLiteral("fileListFull"));
		find->setObjectName(QStringLiteral("fileListFind"));
		find->setCheckable(true);
		setHelp(subtract, "IDH_FILE_LIST_SUBSTRACT");
		setHelp(match, "IDH_FILE_LIST_MATCH_QUEUE");
		setHelp(full, "IDH_FILE_LIST_DOWNLOAD_FULL");
		setHelp(find, "IDH_FILE_LIST_FIND");
		row->addWidget(operations);
		outer->addLayout(row);
		connect(path, &QComboBox::activated, this, [this](int index) {
			if(index >= 0 && index < static_cast<int>(data->history.size()) && data->locate(data->history[static_cast<size_t>(index)])) {
				data->choosePath(data->history[static_cast<size_t>(index)]);
			}
		});
	}

	// The find bar.
	{
		findBar = new QWidget(content);
		findBar->setObjectName(QStringLiteral("fileListFindBar"));
		auto* row = new QHBoxLayout(findBar);
		row->setContentsMargins(2, 0, 2, 2);
		searchBox = new QComboBox(findBar);
		searchBox->setAccessibleName(tr("Find files"));
		searchBox->setObjectName(QStringLiteral("fileListSearch"));
		limitWidth(searchBox, 16);
		searchBox->setEditable(true);
		searchBox->setInsertPolicy(QComboBox::NoInsert);
		searchBox->lineEdit()->setPlaceholderText(tr("Find files"));
		addClearButton(searchBox->lineEdit());
		setHelp(searchBox, "IDH_FILE_LIST_SEARCH_BOX");
		row->addWidget(searchBox, 1);
		searchMethod = new QComboBox(findBar);
		searchMethod->setAccessibleName(tr("How to match"));
		searchMethod->setObjectName(QStringLiteral("fileListSearchMethod"));
		searchMethod->addItems({ tr("Partial match"), tr("Exact match"), tr("Regular Expression") });
		setHelp(searchMethod, "IDH_FILE_LIST_SEARCH_BOX");
		row->addWidget(searchMethod);
		auto* previous = new QPushButton(resIcon("Left"), tr("Find previous"), findBar);
		previous->setObjectName(QStringLiteral("fileListFindPrevious"));
		setHelp(previous, "IDH_FILE_LIST_FIND_PREV");
		connect(previous, &QPushButton::clicked, this, [this] { find(true); });
		row->addWidget(previous);
		auto* next = new QPushButton(resIcon("Right"), tr("Find next"), findBar);
		next->setObjectName(QStringLiteral("fileListFindNext"));
		next->setDefault(true);
		setHelp(next, "IDH_FILE_LIST_FIND_NEXT");
		connect(next, &QPushButton::clicked, this, [this] { find(false); });
		row->addWidget(next);
		findBar->setVisible(false);
		outer->addWidget(findBar);
		connect(searchBox->lineEdit(), &QLineEdit::returnPressed, this, [this] { find(false); });
		connect(searchBox, &QComboBox::activated, this, [this](int index) {
			const auto method = searchBox->itemData(index);
			if(method.isValid()) {
				searchMethod->setCurrentIndex(method.toInt());
			}
		});
	}

	// The folders and the rows.
	splitter = new QSplitter(Qt::Horizontal, content);
	splitter->setChildrenCollapsible(false);
	dirModel = new FileListDirModel(this);
	dirs = new QTreeView(splitter);
	dirs->setAccessibleName(tr("Folders"));
	dirs->setObjectName(QStringLiteral("fileListDirs"));
	dirs->setModel(dirModel);
	dirs->setHeaderHidden(true);
	dirs->setSelectionMode(QAbstractItemView::SingleSelection);
	dirs->setContextMenuPolicy(Qt::CustomContextMenu);
	dirs->setUniformRowHeights(true);
	setHelp(dirs, "IDH_FILE_LIST_DIRS");

	filesModel = new FileListFilesModel(this);
	proxy = new FileListFilesProxy(this);
	proxy->setSourceModel(filesModel);
	files = new QTreeView(splitter);
	files->setAccessibleName(tr("Files"));
	files->setObjectName(QStringLiteral("fileListFiles"));
	files->setModel(proxy);
	files->setRootIsDecorated(false);
	files->setSortingEnabled(true);
	files->setSelectionMode(QAbstractItemView::ExtendedSelection);
	files->setSelectionBehavior(QAbstractItemView::SelectRows);
	files->setContextMenuPolicy(Qt::CustomContextMenu);
	files->setUniformRowHeights(true);
	files->setAllColumnsShowFocus(true);
	setHelp(files, "IDH_FILE_LIST_FILES");
	for(int i = 0; i < FileListColumnCount; ++i) {
		files->header()->resizeSection(i, fileListWidth[i]);
	}
	restoreColumns(files->header(), qs(settings->get(dcpp::SettingsManager::DIRECTORYLISTINGFRAME_ORDER)), qs(settings->get(dcpp::SettingsManager::DIRECTORYLISTINGFRAME_WIDTHS)));
	settings->setDefault(dcpp::SettingsManager::DIRECTORYLISTINGFRAME_SORT, tableSortSetting(FileListName, true));
	restoreSort(files, settings->get(dcpp::SettingsManager::DIRECTORYLISTINGFRAME_SORT));

	splitter->addWidget(dirs);
	splitter->addWidget(files);
	splitter->setStretchFactor(0, 0);
	splitter->setStretchFactor(1, 1);
	const double fraction = std::clamp(static_cast<double>(settings->get(dcpp::SettingsManager::FILE_LIST_PANED_POS)), 0.05, 0.7);
	splitter->setSizes({ static_cast<int>(fraction * 1000), static_cast<int>((1 - fraction) * 1000) });
	outer->addWidget(splitter, 1);

	// The status bar of the window.
	{
		auto* row = new StatusRow(content);
		row->setContentsMargins(4, 0, 4, 2);
		showTree = new QCheckBox(tr("Show tree"), content);
		showTree->setObjectName(QStringLiteral("showTree"));
		showTree->setChecked(true);
		setHelp(showTree, "IDH_FILE_LIST_DIRS");
		row->addLeadingWidget(showTree);
		messageLabel = row->message();
		speedLabel = row->addCell("speed");
		totalFilesLabel = row->addCell("totalFiles");
		totalSizeLabel = row->addCell("totalSize");
		chosenFilesLabel = row->addCell("chosenFiles");
		chosenSizeLabel = row->addCell("chosenSize");
		outer->addWidget(row);
		connect(showTree, &QCheckBox::toggled, this, [this](bool on) { dirs->setVisible(on); });
	}

	connect(dirs->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] { dirChosen(); });
	connect(dirs, &QTreeView::customContextMenuRequested, this, &FileListFrame::dirsMenu);
	connect(files, &QTreeView::customContextMenuRequested, this, &FileListFrame::filesMenu);
	connect(files->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateStatus(); });
	connect(files, &QTreeView::doubleClicked, this, [this](const QModelIndex& index) { openChosenRow(index); });
	for(auto* view : { dirs, files }) {
		view->installEventFilter(this);
		view->viewport()->installEventFilter(this);
	}

	auto shortcut = [this](const QKeySequence& keys, std::function<void ()> work) {
		auto* s = new QShortcut(keys, this);
		s->setContext(Qt::WidgetWithChildrenShortcut);
		connect(s, &QShortcut::activated, this, std::move(work));
	};
	shortcut(QKeySequence(Qt::CTRL | Qt::Key_F), [this] {
		if(!findShown()) {
			toggleFind();
		}
		searchBox->setFocus();
	});
	shortcut(QKeySequence(Qt::Key_F3), [this] {
		if(findShown()) {
			find(false);
		} else {
			toggleFind();
		}
	});

	refresh = new QTimer(this);
	connect(refresh, &QTimer::timeout, this, &FileListFrame::updateStatus);
	refresh->start(500);

	dirModel->setRoot(data->dl->getRoot());
	data->listener = std::make_unique<Listener>(this, owner);
	updateTitle();
	updateStatus();
}

FileListFrame::~FileListFrame() {
	data->listener.reset();
	if(data->browsing) {
		dcpp::DownloadManager::getInstance()->endBrowsing(data->browsing);
		data->browsing = nullptr;
	}
	data->stopLoader();
	// Whatever the windows point into goes first.
	filesModel->setDirectory(nullptr, nullptr);
	dirModel->setRoot(nullptr);

	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::DIRECTORYLISTINGFRAME_ORDER, ss(columnOrder(files->header())));
	settings->set(dcpp::SettingsManager::DIRECTORYLISTINGFRAME_WIDTHS, ss(columnWidths(files->header())));
	settings->set(dcpp::SettingsManager::DIRECTORYLISTINGFRAME_SORT, sortSetting(files));
	const auto sizes = splitter->sizes();
	if(sizes.size() == 2 && sizes[0] + sizes[1] > 0 && showTree->isChecked() && dirs->width() > 0) {
		settings->set(dcpp::SettingsManager::FILE_LIST_PANED_POS, static_cast<float>(sizes[0]) / static_cast<float>(sizes[0] + sizes[1]));
	}
}

bool FileListFrame::isOwn() const {
	return data->user.user == dcpp::ClientManager::getInstance()->getMe();
}

QString FileListFrame::listPath() const {
	return qs(data->path);
}

bool FileListFrame::findShown() const {
	return !findBar->isHidden();
}

// Loading.

void FileListFrame::loadFile(const QString& file, const QString& directory, bool later) {
	auto name = ss(file);
	// The compression is not part of the name: the core finds the list in whatever form it is stored.
	const auto n = name.size();
	if(n > 4 && (dcpp::Util::stricmp(name.substr(n - 4), ".bz2") == 0 || dcpp::Util::stricmp(name.substr(n - 4), ".zst") == 0)) {
		name.erase(n - 4);
	}
	data->path = name;
	if(later) {
		data->waiting = true;
		data->waitingPath = name;
		data->waitingDir = directory;
		return;
	}
	data->waiting = false;
	data->startLoad(name, directory);
}

void FileListFrame::showEvent(QShowEvent* event) {
	Frame::showEvent(event);
	if(data->waiting && !loaded && !loading) {
		data->waiting = false;
		data->startLoad(data->waitingPath, data->waitingDir);
	}
}

void FileListFrame::finishLoad(bool ok, const QString& message, const QString& directory) {
	loading = false;
	if(ok) {
		loaded = true;
		dirModel->setRoot(data->dl->getRoot());
		initStatusText();
		data->attach(ss(directory));
		data->showHistory();
	} else {
		error = message;
	}
	pages->setCurrentWidget(content);
	updateTitle();
	if(!error.isEmpty()) {
		setMessage(error);
	}
	files->setFocus();
	Q_EMIT finishedLoading();
	markDirty(dcpp::SettingsManager::BOLD_FL);
	const auto partials = data->waitingPartials;
	data->waitingPartials.clear();
	for(const auto& xml : partials) {
		loadPartial(xml);
	}
}

void FileListFrame::loadPartial(const QString& xml) {
	if(loading) {
		// The listing is being read on another thread: what came is applied when that is over.
		data->waitingPartials << xml;
		return;
	}
	applyPartial(xml);
}

void FileListFrame::applyPartial(const QString& xml) {
	auto* dl = data->dl.get();
	const auto chosen = data->chosenPath();
	std::string base;
	data->detach();
	try {
		data->path = dcpp::QueueManager::getInstance()->getListPath(data->user) + ".xml";
		if(!loaded && dcpp::File::getSize(data->path) != -1) {
			// The list that was kept; what we have now may be older than it.
			dl->updateXML(dcpp::File(data->path, dcpp::File::READ, dcpp::File::OPEN).read());
			dl->setComplete(false);
		}
		base = dl->updateXML(ss(xml));
		dl->save(data->path);

		if(!data->browsing) {
			// More folders will be asked for one at a time: keep the connection to the user while this is open.
			data->browsing = data->user.user;
			dcpp::DownloadManager::getInstance()->beginBrowsing(data->browsing);
		}

		// What the ADL search found before is replaced by what it finds now.
		for(auto it = dl->getRoot()->directories.begin(); it != dl->getRoot()->directories.end();) {
			auto* d = *it;
			if(d->getAdls()) {
				it = dl->getRoot()->directories.erase(it);
				delete d;
			} else {
				++it;
			}
		}
		dcpp::ADLSearchManager::getInstance()->matchListing(*dl);
		loaded = true;
		error.clear();
		setMessage(tr("Partial file list loaded"));
	} catch(const dcpp::Exception& e) {
		error = qs(e.getError());
	}
	dirModel->setRoot(dl->getRoot());
	data->attach(dcpp::Util::toNmdcFile(base));
	if(!chosen.empty()) {
		data->choosePath(chosen);
	}
	initStatusText();
	updateTitle();
}

void FileListFrame::setSpeed(qint64 bytesPerSecond) {
	speed = bytesPerSecond;
	initStatusText();
}

void FileListFrame::userChanged() {
	updateTitle();
}

// What the window says.

void FileListFrame::updateTitle() {
	auto* clients = dcpp::ClientManager::getInstance();
	const dcpp::CID cid(ss(userCid));
	QString text = display(dcpp::Util::toString(clients->getNicks(cid)));
	if(text.isEmpty()) {
		text = userNick.isEmpty() ? userCid : userNick;
	}
	if(error.isEmpty()) {
		QString hubs = display(dcpp::Util::toString(clients->getHubNames(cid)));
		text += QStringLiteral(" - ") + (hubs.isEmpty() ? tr("Offline") : hubs);
	} else {
		text = tr("%1: %2").arg(text, error);
	}
	dirModel->setTitle(text);
	setTitle(loading ? tr("Loading file list: %1").arg(text) : text);
	// The top folder is in the box of places by the title of the window, which is another one once the list is read.
	for(int i = 0; i < path->count(); ++i) {
		if(path->itemData(i).toString().isEmpty()) {
			path->setItemText(i, title());
		}
	}
}

void FileListFrame::setMessage(const QString& text) {
	messageLabel->setText(text);
}

void FileListFrame::initStatusText() {
	totalFilesLabel->setText(tr("Files (total): %1").arg(static_cast<qulonglong>(data->dl->getTotalFileCount(true))));
	totalSizeLabel->setText(tr("Size (total): %1").arg(qs(dcpp::Util::formatBytes(data->dl->getTotalSize(true)))));
	speedLabel->setText(tr("Speed: %1/s").arg(qs(dcpp::Util::formatBytes(speed))));
}

void FileListFrame::updateStatus() {
	if(searching || updating) {
		return;
	}
	int count = 0;
	qint64 total = 0;
	const auto rows = files->selectionModel()->selectedRows();
	if(rows.isEmpty()) {
		count = proxy->rowCount();
		for(int i = 0; i < count; ++i) {
			if(const auto* item = proxy->itemAt(proxy->index(i, 0))) {
				total = dcpp::Util::addSizes(total, std::max<qint64>(item->size, 0));
			}
		}
	} else {
		count = static_cast<int>(rows.size());
		for(const auto& index : rows) {
			if(const auto* item = proxy->itemAt(index)) {
				total = dcpp::Util::addSizes(total, std::max<qint64>(item->size, 0));
			}
		}
	}
	chosenFilesLabel->setText(tr("Files: %1").arg(count));
	chosenSizeLabel->setText(tr("Size: %1").arg(qs(dcpp::Util::formatBytes(total))));
}

QString FileListFrame::statusText(int item) const {
	switch(item) {
	case 0: return messageLabel->text();
	case 1: return speedLabel->text();
	case 2: return totalFilesLabel->text();
	case 3: return totalSizeLabel->text();
	case 4: return chosenFilesLabel->text();
	case 5: return chosenSizeLabel->text();
	}
	return QString();
}

// The folders.

QString FileListFrame::currentDir() const {
	return qs(data->chosenPath());
}

bool FileListFrame::selectDir(const QString& where) {
	return loaded && data->choosePath(ss(where));
}

int FileListFrame::rowCount() const {
	return proxy->rowCount();
}

QStringList FileListFrame::names() const {
	QStringList result;
	for(int i = 0; i < proxy->rowCount(); ++i) {
		result << proxy->index(i, 0).data().toString();
	}
	return result;
}

void FileListFrame::dirChosen() {
	if(!loaded) {
		return;
	}
	auto* d = data->chosenDir();
	if(!d) {
		return;
	}
	data->changeDir(d);
	if(!d->getComplete()) {
		if(data->user.user->isOnline()) {
			try {
				// A small folder comes with its subfolders, which saves a request for each of them.
				dcpp::QueueManager::getInstance()->addList(data->user, dcpp::QueueItem::FLAG_PARTIAL_LIST | (d->isSmallTree() ? dcpp::QueueItem::FLAG_RECURSIVE_LIST : 0), data->dl->getPath(d));
				setMessage(tr("Downloading list..."));
			} catch(const dcpp::QueueException& e) {
				setMessage(qs(e.getError()));
			}
		} else {
			setMessage(tr("User offline"));
		}
	}
	data->addHistory(data->dl->getPath(d));
	data->showHistory();
}

void FileListFrame::back() {
	auto& h = data->history;
	if(h.size() > 1 && data->historyIndex > 1) {
		const size_t n = std::min(data->historyIndex, h.size()) - 1;
		const auto saved = h;
		data->choosePath(h[n - 1]);
		data->historyIndex = n;
		h = saved;
		data->showHistory();
	}
}

void FileListFrame::forward() {
	auto& h = data->history;
	if(h.size() > 1 && data->historyIndex < h.size()) {
		const size_t n = std::min(data->historyIndex, h.size() - 1);
		const auto saved = h;
		data->choosePath(h[n]);
		data->historyIndex = n + 1;
		h = saved;
		data->showHistory();
	}
}

void FileListFrame::up() {
	const auto current = dirs->currentIndex();
	if(current.isValid() && current.parent().isValid()) {
		dirs->setCurrentIndex(current.parent());
	}
}

// Find.

void FileListFrame::toggleFind() {
	const bool show = !findShown();
	findBar->setVisible(show);
	if(auto* action = operations->findChild<QAction*>(QStringLiteral("fileListFind"))) {
		action->setChecked(show);
	}
	if(show) {
		searchBox->clear();
		for(const auto& entry : lastSearches) {
			searchBox->addItem(entry.text, entry.method);
		}
		searchBox->setCurrentIndex(-1);
		searchBox->clearEditText();
		searchBox->setFocus();
	} else {
		searchBox->clear();
		files->setFocus();
	}
}

bool FileListFrame::find(bool reverse) {
	const QString text = searchBox->currentText();
	if(!loaded || text.isEmpty()) {
		return false;
	}
	const int method = searchMethod->currentIndex();

	// This text goes to the top of the list of what was looked for.
	{
		Search entry { text, method };
		auto same = std::find_if(lastSearches.begin(), lastSearches.end(), [&](const Search& s) { return s.text == text && s.method == method; });
		if(same != lastSearches.end()) {
			lastSearches.erase(same);
		} else {
			const size_t keep = static_cast<size_t>(std::max(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::SEARCH_HISTORY) - 1, 0));
			while(lastSearches.size() > keep) {
				lastSearches.erase(lastSearches.begin() + static_cast<std::ptrdiff_t>(lastSearches.size()) - 1);
			}
		}
		lastSearches.insert(lastSearches.begin(), entry);
		QSignalBlocker blocker(searchBox);
		for(int i = searchBox->count() - 1; i >= 0; --i) {
			if(searchBox->itemText(i) == text && searchBox->itemData(i).toInt() == method) {
				searchBox->removeItem(i);
			}
		}
		searchBox->insertItem(0, text, method);
		searchBox->setCurrentIndex(0);
	}

	setMessage(tr("Searching for: %1").arg(text));

	dcpp::StringMatch matcher;
	matcher.pattern = ss(text);
	matcher.setMethod(static_cast<dcpp::StringMatch::Method>(method));
	if(!matcher.prepare()) {
		setMessage(tr("No matches found for: %1").arg(text));
		return false;
	}

	searching = true;
	auto* dl = data->dl.get();
	// The folders in the order the tree shows them.
	std::vector<ListDirectory*> order;
	std::function<void (ListDirectory*)> walk = [&](ListDirectory* d) {
		order.push_back(d);
		for(auto* child : d->directories) {
			walk(child);
		}
	};
	walk(dl->getRoot());

	auto* startDir = data->chosenDir();
	if(!startDir) {
		startDir = dl->getRoot();
	}
	const int start = static_cast<int>(std::find(order.begin(), order.end(), startDir) - order.begin());
	const auto savedHistory = data->history;
	const auto savedIndex = data->historyIndex;

	auto holdsMatch = [&matcher](ListDirectory* d) {
		for(auto* child : d->directories) {
			if(matcher.match(child->getName())) {
				return true;
			}
		}
		const bool release = !d->areFilesLoaded();
		try {
			d->ensureFiles();
		} catch(const dcpp::Exception&) {
			return false;
		}
		bool found = false;
		for(auto* file : d->files) {
			if(matcher.match(file->getName())) {
				found = true;
				break;
			}
		}
		if(release) {
			d->releaseFiles();
		}
		return found;
	};

	bool cycle = false, incomplete = !startDir->getComplete();
	const auto chosenRows = files->selectionModel()->selectedRows();
	int selected = -1;
	for(const auto& index : chosenRows) {
		selected = selected < 0 ? index.row() : std::min(selected, index.row());
	}

	int at = start;
	int pos = selected;
	bool found = false;
	for(;;) {
		const int n = proxy->rowCount();
		if(reverse && pos == -1) {
			pos = n;
		}
		for(reverse ? --pos : ++pos; reverse ? pos >= 0 : pos < n; reverse ? --pos : ++pos) {
			const auto* item = proxy->itemAt(proxy->index(pos, 0));
			if(item && matcher.match(item->file ? item->file->getName() : item->directory->getName())) {
				found = true;
				break;
			}
		}
		if(found) {
			break;
		}
		// On to the next folder that holds a match, without touching the window.
		int next = at;
		for(;;) {
			next += reverse ? -1 : 1;
			if(next < 0 || next >= static_cast<int>(order.size())) {
				next = reverse ? static_cast<int>(order.size()) - 1 : 0;
				cycle = true;
			}
			if(next == start) {
				break;
			}
			if(!incomplete && !order[static_cast<size_t>(next)]->getComplete()) {
				incomplete = true;
			}
			if(holdsMatch(order[static_cast<size_t>(next)])) {
				break;
			}
		}
		if(next == start) {
			break;
		}
		data->changeDir(order[static_cast<size_t>(next)]);
		at = next;
		pos = -1;
	}

	QString finalStatus;
	auto chooseRow = [this](int row) {
		files->selectionModel()->clearSelection();
		if(row >= 0 && row < proxy->rowCount()) {
			const auto index = proxy->index(row, 0);
			files->selectionModel()->select(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
			files->setCurrentIndex(index);
			files->scrollTo(index);
		}
	};
	auto showDir = [&](ListDirectory* d) {
		// Choosing the folder that is chosen already tells nothing, so start from none.
		dirs->setCurrentIndex(QModelIndex());
		data->choose(d);
		if(d == startDir) {
			data->history = savedHistory;
			data->historyIndex = savedIndex;
			data->showHistory();
		}
	};
	if(found) {
		showDir(order[static_cast<size_t>(at)]);
		chooseRow(pos);
		if(cycle) {
			const QString beginning = tr("beginning"), end = tr("end");
			finalStatus = tr("Reached the %1 of the file list, continuing from the %2").arg(reverse ? beginning : end, reverse ? end : beginning);
		}
	} else {
		showDir(startDir);
		chooseRow(selected);
		finalStatus = tr("No matches found for: %1").arg(text);
	}
	if(incomplete) {
		if(!finalStatus.isEmpty()) {
			finalStatus += QLatin1Char(' ');
		}
		finalStatus += tr("[Ignored some incomplete directories]");
	}
	searching = false;
	setMessage(finalStatus);
	updateStatus();
	return found;
}

// What can be done with the list.

void FileListFrame::matchQueue() {
	const int matched = dcpp::QueueManager::getInstance()->matchListing(*data->dl);
	setMessage(matched == 1 ? tr("Matched %1 file").arg(matched) : tr("Matched %1 files").arg(matched));
}

void FileListFrame::downloadFullList() {
	try {
		dcpp::QueueManager::getInstance()->addList(data->user, dcpp::QueueItem::FLAG_CLIENT_VIEW, data->chosenPath());
	} catch(const dcpp::Exception& e) {
		setMessage(qs(e.getError()));
	}
}

void FileListFrame::subtractList(const QString& file) {
	dcpp::DirectoryListing other(data->user);
	try {
		other.loadFile(ss(file));
	} catch(const dcpp::Exception&) {
		return;
	}
	data->detach();
	data->dl->getRoot()->filterList(other);
	dirModel->setRoot(data->dl->getRoot());
	data->attach(std::string());
	initStatusText();
	updateStatus();
}

void FileListFrame::downloadChosen(const QString& target, bool tree) {
	const QString folder = target.isEmpty() ? filepickers::downloadFolder() : target;
	if(tree) {
		if(auto* d = data->chosenDir()) {
			FileListItem item;
			item.directory = d;
			data->download(&item, folder, false);
		}
		return;
	}
	for(const auto* item : data->chosenItems()) {
		data->download(item, folder, false);
	}
}

void FileListFrame::downloadTo(const QString& target) {
	const auto items = data->chosenItems();
	if(items.size() != 1 || !items.front()->file) {
		return;
	}
	try {
		data->dl->download(items.front()->file, ss(target), false, shiftHeld());
	} catch(const dcpp::Exception& e) {
		setMessage(qs(e.getError()));
	}
}

void FileListFrame::viewChosenAsText() {
	for(const auto* item : data->chosenItems()) {
		if(!item->file) {
			continue;
		}
		if(isOwn()) {
			// Our own files are where they are: no need to fetch them.
			const auto paths = data->dl->getLocalPaths(item->file);
			if(!paths.empty()) {
				Q_EMIT textRequested(qs(paths.front()));
				continue;
			}
		}
		data->download(item, qs(dcpp::Util::getTempPath()), true);
	}
}

void FileListFrame::goToDirectory() {
	const auto items = data->chosenItems();
	if(items.size() != 1) {
		return;
	}
	std::string full;
	if(items.front()->file) {
		if(!items.front()->file->getAdls()) {
			return;
		}
		for(auto* d = items.front()->file->getParent(); d && d != data->dl->getRoot(); d = d->getParent()) {
			full = d->getName() + '\\' + full;
		}
	} else {
		auto* d = items.front()->directory;
		if(!(d->getAdls() && d->getParent() != data->dl->getRoot())) {
			return;
		}
		full = static_cast<dcpp::DirectoryListing::AdlDirectory*>(d)->getFullPath();
	}
	data->choosePath(full);
}

void FileListFrame::openChosenRow(const QModelIndex& index) {
	const auto* item = proxy->itemAt(index);
	if(!item) {
		return;
	}
	if(item->file) {
		data->download(item, filepickers::downloadFolder(), false);
	} else {
		data->choose(item->directory);
	}
}

// Menus.

void FileListFrame::filesMenu(const QPoint& position) {
	std::unique_ptr<QMenu> menu(makeFilesMenu());
	if(menu) {
		menu->exec(files->viewport()->mapToGlobal(position));
	}
}

void FileListFrame::dirsMenu(const QPoint& position) {
	const auto index = dirs->indexAt(position);
	if(index.isValid()) {
		dirs->setCurrentIndex(index);
	}
	std::unique_ptr<QMenu> menu(makeDirMenu());
	if(menu) {
		menu->exec(dirs->viewport()->mapToGlobal(position));
	}
}

QMenu* FileListFrame::makeFilesMenu() {
	return makeMenu(false);
}

QMenu* FileListFrame::makeDirMenu() {
	return makeMenu(true);
}

QMenu* FileListFrame::makeMenu(bool tree) {
	std::vector<const FileListItem*> items;
	ListDirectory* chosenDirectory = nullptr;
	if(tree) {
		chosenDirectory = data->chosenDir();
		if(!chosenDirectory) {
			return nullptr;
		}
	} else {
		items = data->chosenItems();
		if(items.empty()) {
			return nullptr;
		}
	}
	const FileListItem* single = items.size() == 1 ? items.front() : nullptr;
	auto* menu = new QMenu(this);
	const bool root = chosenDirectory && chosenDirectory == data->dl->getRoot();
	if(tree) {
		setMenuTitle(menu, root ? icon() : directoryIcon(chosenDirectory->getComplete()), root ? title() : display(chosenDirectory->getName()));
	} else if(single) {
		setMenuTitle(menu, single->isDirectory() ? directoryIcon(single->directory->getComplete()) : fileIcon(single->name()), single->name());
	} else {
		setMenuTitle(menu, icon(), tr("%1 items").arg(items.size()));
	}

	auto* download = menu->addAction(resIcon("Download"), tr("&Download"), this, [this, tree] { downloadChosen(QString(), tree); });
	QFont bold = download->font();
	bold.setBold(true);
	download->setFont(bold);

	// Download to...: the favorite folders, the browser, the places the same file is queued to, the last folders.
	{
		auto* sub = menu->addMenu(tr("Download &to..."));
		const auto favorites = dcpp::FavoriteManager::getInstance()->getFavoriteDirs();
		for(const auto& favorite : favorites) {
			const auto folder = qs(favorite.first);
			sub->addAction(qs(favorite.second), this, [this, folder, tree] { downloadChosen(folder, tree); });
		}
		if(!favorites.empty()) {
			sub->addSeparator();
		}
		sub->addAction(tr("&Browse..."), this, [this, tree, single] {
			if(!tree && single && single->file) {
				const QString name = single->name();
				const auto target = filedialogs::saveFile(this, tr("Download to..."), filepickers::downloadToFolder() + name);
				if(!target.isEmpty()) {
					filepickers::addLastDir(QFileInfo(target).absolutePath());
					downloadTo(target);
				}
			} else {
				const auto folder = filedialogs::folder(this, tr("Download to..."), filepickers::downloadToFolder());
				if(!folder.isEmpty()) {
					filepickers::addLastDir(folder);
					downloadChosen(folder, tree);
				}
			}
		});
		if(single && single->file) {
			const auto targets = dcpp::QueueManager::getInstance()->getTargets(single->file->getTTH());
			if(!targets.empty()) {
				sub->addSeparator();
				for(const auto& target : targets) {
					const auto text = qs(target);
					sub->addAction(text, this, [this, text] { downloadTo(text); });
				}
			}
		}
		const auto& last = filepickers::lastDirs();
		if(!last.isEmpty()) {
			sub->addSeparator();
			for(const auto& folder : last) {
				sub->addAction(folder, this, [this, folder, tree] { downloadChosen(folder, tree); });
			}
		}
	}

	if(single && single->file) {
		menu->addAction(tr("&View as text"), this, [this] { viewChosenAsText(); });
		menu->addSeparator();
		const auto hash = qs(single->file->getTTH().toBase32());
		const auto name = single->name();
		const auto size = single->size;
		menu->addAction(resIcon("Search"), tr("Search for alternates"), this, [this, hash] {
			Q_EMIT searchRequested(hash, dcpp::SearchManager::TYPE_TTH, QString());
		});
		menu->addAction(resIcon("Magnet"), tr("Copy magnet link to clipboard"), this, [hash, name, size] {
			QGuiApplication::clipboard()->setText(magnet::make(hash, name, size));
		});
	}
	if(single && ((single->file && single->file->getAdls()) || (single->directory && single->directory->getAdls() && single->directory->getParent() != data->dl->getRoot()))) {
		menu->addSeparator();
		menu->addAction(tr("&Go to directory"), this, [this] { goToDirectory(); });
	}

#ifdef Q_OS_WIN
	if(isOwn()) {
		// What is in the own list is on this computer.
		QStringList paths;
		const auto addPaths = [&paths](const dcpp::StringList& found) {
			for(const auto& path: found) {
				paths << qs(path);
			}
		};
		if(tree) {
			addPaths(data->dl->getLocalPaths(chosenDirectory));
		}
		for(const auto* item: items) {
			addPaths(item->file ? data->dl->getLocalPaths(item->file) : data->dl->getLocalPaths(item->directory));
		}
		shellmenu::add(menu, paths, this);
	}
#endif

	// The user of the list.
	{
		UserRow row;
		row.cid = userCid;
		auto* clients = dcpp::ClientManager::getInstance();
		const auto nicks = clients->getNicks(dcpp::CID(ss(userCid)));
		row.nick = nicks.empty() ? (userNick.isEmpty() ? userCid : userNick) : display(nicks.front());
		row.self = isOwn();
		UserMenuActions actions;
		actions.privateMessage = [this](const UserRow& user) { Q_EMIT privateChatRequested(user.cid, userHub, user.nick); };
		auto* userMenu = makeUserMenu(menu, userHub, { row }, actions);
		userMenu->setTitle(tr("User"));
		menu->addMenu(userMenu);
	}
	if(!tree) {
		addCopyMenu(menu, files);
	}

	// The commands of the hubs the user is in: run for each file or folder chosen (once when the command says so).
	if(!isOwn()) {
		struct Entry {
			QString path, tth, name;
			qint64 size;
			bool file;
		};
		auto entries = std::make_shared<std::vector<Entry>>();
		const auto addDirectory = [&](ListDirectory* directory) {
			Entry entry;
			entry.file = false;
			auto path = data->dl->getPath(directory);
			if(!path.empty() && path.back() == '\\') {
				path.pop_back();
			}
			entry.path = qs(path);
			entry.size = directory->getTotalSize();
			entries->push_back(entry);
		};
		if(tree) {
			addDirectory(chosenDirectory);
		}
		for(const auto* item : items) {
			if(item->file) {
				Entry entry;
				entry.file = true;
				entry.path = qs(data->dl->getPath(item->file) + item->file->getName());
				entry.name = qs(item->file->getName());
				entry.tth = qs(item->file->getTTH().toBase32());
				entry.size = item->file->getSize();
				entries->push_back(entry);
			} else if(item->directory) {
				addDirectory(item->directory);
			}
		}
		QStringList hubList;
		for(const auto& url : dcpp::ClientManager::getInstance()->getHubUrls(dcpp::CID(ss(userCid)))) {
			hubList << qs(url);
		}
		addUserCommands(menu, dcpp::UserCommand::CONTEXT_FILELIST, hubList, this,
			[this, entries](const dcpp::UserCommand& command, const LineParams& params) {
				for(const auto& entry : *entries) {
					const auto link = entry.file ? magnet::make(entry.tth, entry.name, entry.size) : QString();
					sendUserCommand(userCid, userHub, command, params, fileCommandParams(entry.file, entry.path, entry.size, entry.tth, link));
					// Once for the user, not for each file.
					if(command.once()) {
						break;
					}
				}
			});
	}
	return menu;
}

// Keys and mouse buttons of the two views.

bool FileListFrame::eventFilter(QObject* watched, QEvent* event) {
	if(event->type() == QEvent::KeyPress) {
		auto* key = static_cast<QKeyEvent*>(event);
		const bool control = key->modifiers().testFlag(Qt::ControlModifier);
		switch(key->key()) {
		case Qt::Key_Backspace:
			back();
			return true;
		case Qt::Key_Left:
			if(control) {
				back();
				return true;
			}
			break;
		case Qt::Key_Right:
			if(control) {
				forward();
				return true;
			}
			break;
		case Qt::Key_Up:
			if(control) {
				up();
				return true;
			}
			break;
		case Qt::Key_Return:
		case Qt::Key_Enter:
			if(watched == files) {
				const auto items = data->chosenItems();
				if(items.size() == 1 && items.front()->directory) {
					data->choose(items.front()->directory);
				} else {
					downloadChosen(QString(), false);
				}
				return true;
			}
			break;
		default:
			break;
		}
	} else if(event->type() == QEvent::MouseButtonRelease) {
		auto* mouse = static_cast<QMouseEvent*>(event);
		if(mouse->button() == Qt::BackButton) {
			back();
			return true;
		}
		if(mouse->button() == Qt::ForwardButton) {
			forward();
			return true;
		}
	}
	return Frame::eventFilter(watched, event);
}

} // namespace nox
