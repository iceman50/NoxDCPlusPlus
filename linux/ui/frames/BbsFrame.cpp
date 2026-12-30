/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "BbsFrame.h"

#include "BbsPostDialog.h"
#include "ChatMarkup.h"
#include "ChatView.h"
#include "Convert.h"
#include "HubSession.h"
#include "HubWidget.h"
#include "LineEdit.h"
#include "MenuTitle.h"
#include "StatusRow.h"
#include "TableState.h"
#include "WorkQueue.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QScrollBar>
#include <QShortcut>
#include <QSplitter>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>
#include <unordered_map>
#include <unordered_set>

#include <dcpp/bbs/BBSManager.h>
#include <dcpp/hub/AdcHub.h>
#include <dcpp/message/RichText.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::BBSBoard;
using dcpp::BBSEntry;
using dcpp::BBSManager;

const char* const BbsFrame::id = "BBS";

namespace {

enum BoardColumn { BoardTitle, BoardName, BoardState, BoardPosts, BoardColumnCount };
enum EntryColumn { EntrySubject, EntryAuthor, EntryTime, EntrySize, EntryState, EntryColumnCount };

std::function<bool (QWidget*, const QString&)>& withdrawPrompt() {
	static std::function<bool (QWidget*, const QString&)> value;
	return value;
}

QString indexedTime(uint64_t timestamp) {
	const auto now = static_cast<uint64_t>(time(nullptr));
	if(timestamp > now + 24 * 60 * 60) {
		return QObject::tr("Unknown");
	}
	return qs(dcpp::Util::formatTime("%Y-%m-%d %H:%M", static_cast<time_t>(timestamp)));
}

std::string threadKey(const BBSEntry& entry) {
	if(entry.parent.empty()) {
		return entry.tth;
	}
	return entry.thread.empty() ? entry.parent : entry.thread;
}

QString clean(const std::string& text, size_t limit = 512) {
	return qs(BBSManager::sanitizeDisplayText(text, limit));
}

struct OrderedEntry {
	OrderedEntry(const BBSEntry& entry, size_t depth) : entry(entry), depth(depth) { }
	BBSEntry entry;
	size_t depth;
};

/** The posts as threads: the threads with the newest post first, each thread with its posts under the ones they answer. */
std::vector<OrderedEntry> orderEntries(const std::vector<BBSEntry>& source) {
	struct Group {
		std::string key;
		uint64_t updated = 0;
		std::vector<const BBSEntry*> entries;
	};
	std::vector<Group> groups;
	std::unordered_map<std::string, size_t> groupIndexes;
	for(const auto& entry : source) {
		const auto key = threadKey(entry);
		auto inserted = groupIndexes.emplace(key, groups.size());
		if(inserted.second) {
			groups.push_back({ key, 0, {} });
		}
		auto& group = groups[inserted.first->second];
		group.updated = std::max(group.updated, entry.timestamp);
		group.entries.push_back(&entry);
	}
	std::sort(groups.begin(), groups.end(), [](const Group& lhs, const Group& rhs) {
		return lhs.updated != rhs.updated ? lhs.updated > rhs.updated : lhs.key < rhs.key;
	});

	const auto older = [](const BBSEntry* lhs, const BBSEntry* rhs) {
		return lhs->timestamp != rhs->timestamp ? lhs->timestamp < rhs->timestamp : lhs->tth < rhs->tth;
	};
	std::vector<OrderedEntry> result;
	result.reserve(source.size());
	for(auto& group : groups) {
		std::sort(group.entries.begin(), group.entries.end(), older);
		std::unordered_set<std::string> members;
		std::unordered_map<std::string, std::vector<const BBSEntry*>> children;
		std::vector<const BBSEntry*> roots;
		for(const auto entry : group.entries) {
			members.insert(entry->tth);
		}
		for(const auto entry : group.entries) {
			if(entry->parent.empty() || entry->parent == entry->tth || members.find(entry->parent) == members.end()) {
				roots.push_back(entry);
			} else {
				children[entry->parent].push_back(entry);
			}
		}
		for(auto& childList : children) {
			std::sort(childList.second.begin(), childList.second.end(), older);
		}
		std::unordered_set<std::string> visited;
		const auto append = [&](const BBSEntry* root, size_t rootDepth) {
			std::vector<std::pair<const BBSEntry*, size_t>> stack { { root, rootDepth } };
			while(!stack.empty()) {
				const auto current = stack.back();
				stack.pop_back();
				if(!visited.insert(current.first->tth).second) {
					continue;
				}
				result.emplace_back(*current.first, current.second);
				const auto childList = children.find(current.first->tth);
				if(childList == children.end()) {
					continue;
				}
				for(auto child = childList->second.rbegin(); child != childList->second.rend(); ++child) {
					stack.emplace_back(*child, current.second + 1);
				}
			}
		};
		for(const auto root : roots) {
			append(root, root->parent.empty() ? 0 : 1);
		}
		for(const auto entry : group.entries) {
			if(visited.find(entry->tth) == visited.end()) {
				append(entry, 1);
			}
		}
	}
	return result;
}

/** The ADC hub of a window, when the window is the one of this address. */
dcpp::AdcHub* adcHubOf(const QPointer<HubWidget>& widget, const QString& address) {
	if(!widget || !dcpp::hubHintsEqual(ss(widget->url()), ss(address)) || !widget->session()) {
		return nullptr;
	}
	return dynamic_cast<dcpp::AdcHub*>(widget->session()->coreClient());
}

std::string myCidOf(dcpp::AdcHub* adc) {
	if(adc && adc->getMyIdentity().getUser()) {
		return adc->getMyIdentity().getUser()->getCID().toBase32();
	}
	return std::string();
}

} // namespace

/** What the manager says of the boards: told to the window on its own thread. */
class BbsFrame::Listener : public dcpp::BBSManagerListener {
public:
	Listener(BbsFrame* frame, std::string url) : frame(frame), url(std::move(url)), queue(new WorkQueue(frame)) {
		BBSManager::getInstance()->addListener(this);
	}
	~Listener() override {
		BBSManager::getInstance()->removeListener(this);
	}

	void on(BoardUpdated, const std::string& hubUrl, const std::string&) noexcept override {
		if(mine(hubUrl)) {
			frame->queueRefresh(RefreshBoards);
		}
	}
	void on(EntryUpdated, const std::string& hubUrl, const std::string&, const std::string&) noexcept override {
		if(mine(hubUrl)) {
			frame->queueRefresh(RefreshEntries, true);
		}
	}
	void on(DocumentUpdated, const std::string& hubUrl, const std::string&, const std::string&) noexcept override {
		if(mine(hubUrl)) {
			frame->queueRefresh(RefreshEntries | RefreshDocument);
		}
	}
	void on(Status, const std::string& hubUrl, const std::string& line) noexcept override {
		if(mine(hubUrl)) {
			const auto text = qs(line);
			queue->addLine(std::string(), line.size(), [frame = frame, text] { frame->say(text); });
		}
	}
	void on(SupportUpdated, const std::string& hubUrl, bool) noexcept override {
		if(mine(hubUrl)) {
			frame->queueRefresh(RefreshConnection | RefreshBoards | RefreshEntries | RefreshDocument);
		}
	}

private:
	bool mine(const std::string& hubUrl) const {
		return dcpp::hubHintsEqual(hubUrl, url);
	}

	BbsFrame* frame;
	std::string url;
	WorkQueue* queue;
};

BbsFrame::BbsFrame(const QString& url, HubWidget* hub, QWidget* parent) :
	Frame(QString::fromLatin1(id), parent), address(url), hubWidget(hub)
{
	setTitle(tr("Bulletin boards"));
	setIcon(resIcon("Chat"));
	setHelpId("IDH_HUB");

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// The buttons and the filter, above everything.
	{
		auto* row = new QHBoxLayout;
		row->setContentsMargins(0, 0, 0, 0);
		toolbar = new QToolBar(this);
		toolbar->setAccessibleName(tr("Toolbar"));
		toolbar->setObjectName(QStringLiteral("bbsToolBar"));
		toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
		toolbar->setMovable(false);
		const auto add = [this](const char* name, const char* icon, const QString& text, auto slot) {
			auto* item = toolbar->addAction(resIcon(icon), text);
			item->setObjectName(QString::fromLatin1(name));
			item->setToolTip(text);
			connect(item, &QAction::triggered, this, slot);
			return item;
		};
		add("Refresh", "Refresh", tr("Refresh"), [this] { refresh(); });
		toolbar->addSeparator();
		add("Subscribe", "Play", tr("Subscribe"), [this] { subscribe(); });
		add("Leave", "Pause", tr("Leave board"), [this] { leave(); });
		toolbar->addSeparator();
		add("New", "Notepad", tr("New thread"), [this] { newThread(); });
		add("Reply", "Chat", tr("Reply"), [this] { reply(); });
		add("Fetch", "Download", tr("Fetch and verify post"), [this] { fetch(); });
		add("Withdraw", "Remove", tr("Withdraw post"), [this] { withdraw(); });
		add("CopyTTH", "Magnet", tr("Copy post TTH"), [this] { copyTth(); });
		row->addWidget(toolbar);
		filter = new QLineEdit(this);
		filter->setAccessibleName(tr("Filter posts"));
		filter->setObjectName(QStringLiteral("filter"));
		filter->setPlaceholderText(tr("Filter posts"));
		addClearButton(filter);
		row->addWidget(filter, 1);
		outer->addLayout(row);
	}

	auto* settings = dcpp::SettingsManager::getInstance();
	paned = new QSplitter(Qt::Horizontal, this);
	paned->setChildrenCollapsible(false);

	boards = new QTreeWidget(paned);
	boards->setAccessibleName(tr("Boards"));
	boards->setObjectName(QStringLiteral("boards"));
	boards->setColumnCount(BoardColumnCount);
	boards->setHeaderLabels({ tr("Board"), tr("Name"), tr("State"), tr("Posts") });
	boards->setRootIsDecorated(false);
	boards->setUniformRowHeights(true);
	boards->setSelectionMode(QAbstractItemView::SingleSelection);
	boards->setContextMenuPolicy(Qt::CustomContextMenu);
	{
		const int widths[BoardColumnCount] = { 180, 120, 110, 70 };
		for(int i = 0; i < BoardColumnCount; ++i) {
			boards->header()->resizeSection(i, widths[i]);
		}
		restoreColumns(boards->header(), qs(settings->get(dcpp::SettingsManager::BBSFRAME_BOARDS_ORDER)), qs(settings->get(dcpp::SettingsManager::BBSFRAME_BOARDS_WIDTHS)));
	}
	setHelp(boards, "IDH_HUB");

	contentPaned = new QSplitter(Qt::Horizontal, paned);
	contentPaned->setChildrenCollapsible(false);
	entries = new QTreeWidget(contentPaned);
	entries->setAccessibleName(tr("Posts"));
	entries->setObjectName(QStringLiteral("entries"));
	entries->setColumnCount(EntryColumnCount);
	entries->setHeaderLabels({ tr("Subject"), tr("Author"), tr("Indexed"), tr("Size"), tr("Document") });
	entries->setRootIsDecorated(false);
	entries->setUniformRowHeights(true);
	entries->setSelectionMode(QAbstractItemView::SingleSelection);
	entries->setContextMenuPolicy(Qt::CustomContextMenu);
	{
		const int widths[EntryColumnCount] = { 260, 120, 120, 80, 100 };
		for(int i = 0; i < EntryColumnCount; ++i) {
			entries->header()->resizeSection(i, widths[i]);
		}
		restoreColumns(entries->header(), qs(settings->get(dcpp::SettingsManager::BBSFRAME_ENTRIES_ORDER)), qs(settings->get(dcpp::SettingsManager::BBSFRAME_ENTRIES_WIDTHS)));
	}
	setHelp(entries, "IDH_HUB");

	auto* documentPane = new QWidget(contentPaned);
	{
		auto* inner = new QVBoxLayout(documentPane);
		inner->setContentsMargins(4, 0, 0, 0);
		inner->setSpacing(6);
		documentTitleLabel = new QLabel(documentPane);
		documentTitleLabel->setObjectName(QStringLiteral("documentTitle"));
		documentTitleLabel->setTextFormat(Qt::PlainText);
		auto font = documentTitleLabel->font();
		font.setBold(true);
		documentTitleLabel->setFont(font);
		documentMetaLabel = new QLabel(documentPane);
		documentMetaLabel->setObjectName(QStringLiteral("documentMeta"));
		documentMetaLabel->setTextFormat(Qt::PlainText);
		documentMetaLabel->setWordWrap(true);
		document = new ChatView(documentPane);
		document->setAccessibleName(tr("Post"));
		document->setObjectName(QStringLiteral("document"));
		document->setOpenLinks(false);
		document->setRoute([url] { return ChatView::Route { url, QString() }; });
		document->setMaxLines(1000000);
		setHelp(document, "IDH_HUB");
		inner->addWidget(documentTitleLabel);
		inner->addWidget(documentMetaLabel);
		inner->addWidget(document, 1);
	}
	paned->addWidget(boards);
	paned->addWidget(contentPaned);
	contentPaned->addWidget(entries);
	contentPaned->addWidget(documentPane);
	paned->setStretchFactor(0, 0);
	paned->setStretchFactor(1, 1);
	contentPaned->setStretchFactor(0, 1);
	contentPaned->setStretchFactor(1, 1);
	{
		const double outerFraction = std::clamp(static_cast<double>(settings->get(dcpp::SettingsManager::BBSFRAME_PANED_POS)), 0.05, 0.7);
		paned->setSizes({ static_cast<int>(outerFraction * 1000), static_cast<int>((1 - outerFraction) * 1000) });
		const double innerFraction = std::clamp(static_cast<double>(settings->get(dcpp::SettingsManager::BBSFRAME_CONTENT_PANED_POS)), 0.1, 0.9);
		contentPaned->setSizes({ static_cast<int>(innerFraction * 1000), static_cast<int>((1 - innerFraction) * 1000) });
	}
	outer->addWidget(paned, 1);

	// The status bar of the window: the last message, the connection, the board and the number of posts.
	{
		auto* row = new StatusRow(this);
		row->setContentsMargins(4, 0, 4, 2);
		messageLabel = row->message();
		connection = row->addCell("connection", resIcon("HubOff"));
		connection->setToolTip(tr("BBS0 connection state"));
		boardCell = row->addCell("boardCell");
		entriesCell = row->addCell("entriesCell");
		outer->addWidget(row);
	}

	connect(boards, &QTreeWidget::itemSelectionChanged, this, &BbsFrame::boardSelected);
	connect(entries, &QTreeWidget::itemSelectionChanged, this, &BbsFrame::entrySelected);
	connect(entries, &QTreeWidget::itemDoubleClicked, this, [this] { fetch(); });
	connect(filter, &QLineEdit::textChanged, this, [this] {
		if(!refreshing) {
			refreshEntries();
		}
	});
	connect(boards, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint& at) {
		std::unique_ptr<QMenu> menu(boardMenu());
		if(menu) {
			menu->exec(boards->viewport()->mapToGlobal(at));
		}
	});
	connect(entries, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint& at) {
		std::unique_ptr<QMenu> menu(entryMenu());
		if(menu) {
			menu->exec(entries->viewport()->mapToGlobal(at));
		}
	});
	connect(document, &QTextBrowser::anchorClicked, this, [this](const QUrl& link) { Q_EMIT linkActivated(link); });

	// The keys of the list of posts, and the two of the window.
	const auto key = [this](QWidget* where, const QKeySequence& sequence, auto slot) {
		auto* shortcut = new QShortcut(sequence, where);
		shortcut->setContext(Qt::WidgetWithChildrenShortcut);
		connect(shortcut, &QShortcut::activated, this, slot);
	};
	key(entries, QKeySequence(Qt::Key_Return), [this] { fetch(); });
	key(entries, QKeySequence(Qt::Key_Enter), [this] { fetch(); });
	key(entries, QKeySequence(Qt::Key_Delete), [this] { withdraw(); });
	key(entries, QKeySequence(Qt::CTRL | Qt::Key_C), [this] { copyTth(); });
	key(this, QKeySequence(Qt::CTRL | Qt::Key_N), [this] { newThread(); });
	key(this, QKeySequence(Qt::CTRL | Qt::Key_R), [this] { reply(); });

	listener = std::make_unique<Listener>(this, ss(url));
	updateTitle();
	refreshBoards();
	updateActions();
}

BbsFrame::~BbsFrame() {
	// Nothing more is told to the window once it goes.
	listener.reset();
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto fraction = [](const QSplitter* splitter) {
		const auto sizes = splitter->sizes();
		return sizes.size() == 2 && sizes[0] + sizes[1] > 0 ? static_cast<float>(sizes[0]) / static_cast<float>(sizes[0] + sizes[1]) : -1.0f;
	};
	if(boards->width() > 0) {
		if(const auto value = fraction(paned); value > 0) {
			settings->set(dcpp::SettingsManager::BBSFRAME_PANED_POS, value);
		}
		if(const auto value = fraction(contentPaned); value > 0) {
			settings->set(dcpp::SettingsManager::BBSFRAME_CONTENT_PANED_POS, value);
		}
	}
	settings->set(dcpp::SettingsManager::BBSFRAME_BOARDS_ORDER, ss(columnOrder(boards->header())));
	settings->set(dcpp::SettingsManager::BBSFRAME_BOARDS_WIDTHS, ss(columnWidths(boards->header())));
	settings->set(dcpp::SettingsManager::BBSFRAME_ENTRIES_ORDER, ss(columnOrder(entries->header())));
	settings->set(dcpp::SettingsManager::BBSFRAME_ENTRIES_WIDTHS, ss(columnWidths(entries->header())));
}

void BbsFrame::setWithdrawPrompt(std::function<bool (QWidget*, const QString&)> prompt) {
	withdrawPrompt() = std::move(prompt);
}

QAction* BbsFrame::action(const QString& name) const {
	return toolbar->findChild<QAction*>(name);
}

QString BbsFrame::statusText() const { return messageLabel->text(); }
QString BbsFrame::connectionText() const { return connection->text(); }
QString BbsFrame::boardText() const { return boardCell->text(); }
QString BbsFrame::entriesText() const { return entriesCell->text(); }

void BbsFrame::setHub(HubWidget* hub) {
	hubWidget = hub;
	hubChanged();
}

void BbsFrame::hubChanged() {
	queueRefresh(RefreshConnection | RefreshBoards | RefreshEntries | RefreshDocument);
}

void BbsFrame::fillTabMenu(QMenu* menu) {
	menu->addAction(resIcon("HubOn"), tr("Open &hub"), this, [this] { openHub(); });
	menu->addAction(tr("Copy hub &address"), this, [this] { QApplication::clipboard()->setText(address); });
	menu->addSeparator();
}

bool BbsFrame::isOnline() const {
	auto* adc = adcHubOf(hubWidget, address);
	return adc && adc->supportsBBS() && adc->isConnected();
}

void BbsFrame::say(const QString& text) {
	messageLabel->say(text);
}

void BbsFrame::queueRefresh(unsigned flags, bool markDirty) {
	if(markDirty) {
		flags |= RefreshMarkDirty;
	}
	const auto previous = refreshFlags.fetch_or(flags);
	if(previous != 0) {
		return;
	}
	// From any thread: the window does the work on its own.
	QMetaObject::invokeMethod(this, [this] { processRefresh(); }, Qt::QueuedConnection);
}

void BbsFrame::processRefresh() {
	const auto flags = refreshFlags.exchange(0);
	if(flags & RefreshConnection) {
		updateTitle();
	}
	if(flags & RefreshBoards) {
		refreshBoards();
	} else if(flags & RefreshEntries) {
		refreshEntries();
	} else if(flags & RefreshDocument) {
		refreshDocument();
	}
	if(flags & RefreshMarkDirty) {
		markDirty(dcpp::SettingsManager::BOLD_HUB);
	}
	updateActions();
}

void BbsFrame::refresh() {
	refreshBoards();
	updateActions();
}

void BbsFrame::updateTitle() {
	std::string hubName = ss(address);
	if(hubWidget) {
		hubName = ss(hubWidget->title());
	}
	setTitle(tr("Bulletin boards") + QStringLiteral(" - ") + clean(hubName, 256));
	const bool online = isOnline();
	connection->setIcon(resIcon(online ? "HubOn" : "HubOff"));
	connection->setText(online ? tr("Online") : tr("Offline cache"), true);
}

void BbsFrame::updateStatusCounts() {
	boardCell->setText(currentBoard.isEmpty() ? tr("No board") : currentBoard, true);
	entriesCell->setText(tr("%1 posts").arg(entries->topLevelItemCount()), true);
}

void BbsFrame::updateActions() {
	auto* manager = BBSManager::getInstance();
	std::optional<BBSBoard> board;
	std::optional<BBSEntry> entry;
	if(!currentBoard.isEmpty()) {
		board = manager->getBoard(ss(address), ss(currentBoard));
		if(!currentTth.isEmpty()) {
			entry = manager->getEntry(ss(address), ss(currentBoard), ss(currentTth));
		}
	}
	const bool online = isOnline();
	const auto doc = entry ? manager->getDocument(entry->tth) : std::nullopt;
	const bool pending = entry && manager->isDocumentPending(ss(address), ss(currentBoard), entry->tth);
	const auto myCid = myCidOf(adcHubOf(hubWidget, address));
	const bool own = entry && !myCid.empty() && entry->authorId == myCid;
	const bool canWithdraw = board && entry && online && (board->canWithdrawAny() || (own && board->canWithdrawOwn()));

	action(QStringLiteral("Subscribe"))->setEnabled(board && online && board->canSubscribe() && !board->subscribed);
	action(QStringLiteral("Leave"))->setEnabled(board && online && board->subscribed);
	action(QStringLiteral("New"))->setEnabled(board && online && board->canPost() && board->maxSize > 0);
	action(QStringLiteral("Reply"))->setEnabled(board && entry && online && board->canReply() && board->maxSize > 0);
	action(QStringLiteral("Fetch"))->setEnabled(entry && !doc && !pending);
	action(QStringLiteral("Withdraw"))->setEnabled(canWithdraw);
	action(QStringLiteral("CopyTTH"))->setEnabled(static_cast<bool>(entry));
}

void BbsFrame::refreshBoards() {
	const auto snapshot = BBSManager::getInstance()->getBoards(ss(address));
	const auto previous = currentBoard;
	refreshing = true;
	boards->clear();
	QTreeWidgetItem* selected = nullptr;
	for(const auto& board : snapshot) {
		auto* item = new QTreeWidgetItem(boards);
		item->setText(BoardTitle, clean(board.title.empty() ? board.name : board.title));
		item->setText(BoardName, qs(board.name));
		QString state = board.subscribed ? tr("Subscribed") : board.canSubscribe() ? tr("Available") : tr("Read only");
		if(board.gap) {
			state += tr("; history gap");
		}
		item->setText(BoardState, state);
		item->setText(BoardPosts, board.postCount >= 0 ? QString::number(board.postCount) : QStringLiteral("?"));
		item->setTextAlignment(BoardPosts, Qt::AlignRight | Qt::AlignVCenter);
		item->setData(0, Qt::UserRole, qs(board.name));
		if(qs(board.name) == previous) {
			selected = item;
		}
	}
	if(!selected && boards->topLevelItemCount() > 0) {
		selected = boards->topLevelItem(0);
	}
	currentBoard.clear();
	if(selected) {
		boards->setCurrentItem(selected);
		boards->scrollToItem(selected);
		currentBoard = selected->data(0, Qt::UserRole).toString();
	}
	if(currentBoard != previous) {
		currentTth.clear();
	}
	refreshing = false;
	refreshEntries();
	updateTitle();
}

void BbsFrame::refreshEntries() {
	std::vector<BBSEntry> snapshot;
	if(!currentBoard.isEmpty()) {
		snapshot = BBSManager::getInstance()->getEntries(ss(address), ss(currentBoard));
	}
	const auto pattern = ss(filter->text().trimmed());
	if(!pattern.empty()) {
		snapshot.erase(std::remove_if(snapshot.begin(), snapshot.end(), [&pattern](const BBSEntry& entry) {
			std::string text = entry.subject + '\n' + entry.nick + '\n' + entry.authorId + '\n' + entry.tth;
			if(const auto doc = BBSManager::getInstance()->getDocument(entry.tth)) {
				text += '\n' + doc->subject;
			}
			return dcpp::Util::findSubString(text, pattern) == std::string::npos;
		}), snapshot.end());
	}
	const auto ordered = orderEntries(snapshot);
	const auto previous = currentTth;
	refreshing = true;
	entries->clear();
	QTreeWidgetItem* selected = nullptr;
	auto* manager = BBSManager::getInstance();
	for(const auto& each : ordered) {
		const auto& entry = each.entry;
		const auto doc = manager->getDocument(entry.tth);
		const bool pending = manager->isDocumentPending(ss(address), ss(currentBoard), entry.tth);
		const auto subject = BBSManager::sanitizeDisplayText(doc && !doc->subject.empty() ? doc->subject : entry.subject);
		const auto prefix = each.depth == 0 ? std::string() : std::string(std::min<size_t>(each.depth, 8) * 2, ' ') + "> ";
		auto* item = new QTreeWidgetItem(entries);
		item->setText(EntrySubject, qs(prefix) + (subject.empty() ? tr("(no subject)") : qs(subject)));
		item->setText(EntryAuthor, clean(entry.nick.empty() ? entry.authorId : entry.nick, 128));
		item->setText(EntryTime, indexedTime(entry.timestamp));
		item->setText(EntrySize, entry.size >= 0 ? qs(dcpp::Util::formatBytes(entry.size)) : QStringLiteral("?"));
		item->setTextAlignment(EntrySize, Qt::AlignRight | Qt::AlignVCenter);
		item->setText(EntryState, doc ? tr("Verified") : pending ? tr("Fetching") : tr("Index metadata"));
		item->setData(0, Qt::UserRole, qs(entry.tth));
		if(qs(entry.tth) == previous) {
			selected = item;
		}
	}
	currentTth.clear();
	if(selected) {
		entries->setCurrentItem(selected);
		entries->scrollToItem(selected);
		currentTth = selected->data(0, Qt::UserRole).toString();
	}
	refreshing = false;
	refreshDocument();
	updateStatusCounts();
}

void BbsFrame::refreshDocument() {
	std::optional<BBSEntry> entry;
	if(!currentBoard.isEmpty() && !currentTth.isEmpty()) {
		entry = BBSManager::getInstance()->getEntry(ss(address), ss(currentBoard), ss(currentTth));
	}
	if(!entry) {
		showBoardDetails();
		updateActions();
		return;
	}
	const auto doc = BBSManager::getInstance()->getDocument(entry->tth);
	const auto subject = BBSManager::sanitizeDisplayText(doc && !doc->subject.empty() ? doc->subject : entry->subject);
	const auto nick = clean(entry->nick.empty() ? entry->authorId : entry->nick, 128);
	documentTitleLabel->setText(subject.empty() ? tr("(no subject)") : qs(subject));
	QString text = nick + QStringLiteral(" | ") + indexedTime(entry->timestamp) + QStringLiteral(" | TTH: ") + qs(entry->tth);
	if(doc) {
		text += doc->authorId == entry->authorId ? tr(" | Verified author claim") : tr(" | Warning: document author differs from hub submitter");
	} else {
		text += BBSManager::getInstance()->isDocumentPending(ss(address), ss(currentBoard), entry->tth) ? tr(" | Fetching") : tr(" | Unverified index metadata");
	}
	documentMetaLabel->setText(text);
	document->clearChat();
	if(!doc) {
		document->addMarkup(plainMarkup(ss(tr("Post body is not cached."))));
		updateActions();
		return;
	}

	bool rendered = false;
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto limit = static_cast<size_t>(std::max(1024, settings->get(dcpp::SettingsManager::RICH_TEXT_MAX_SIZE)));
	if(doc->richText == 1 && settings->get(dcpp::SettingsManager::ENABLE_RICH_TEXT) && doc->body.size() <= limit) {
		const auto parsed = dcpp::RichText::parse(doc->body, static_cast<size_t>(std::max(1, settings->get(dcpp::SettingsManager::CHAT_LINK_MAX_LENGTH))));
		if(parsed.valid) {
			document->addMarkup(parsed.html);
			rendered = true;
		}
	}
	if(!rendered) {
		document->addMarkup(plainMarkup(doc->body));
	}
	document->verticalScrollBar()->setValue(0);
	updateActions();
}

void BbsFrame::showBoardDetails() {
	document->clearChat();
	std::optional<BBSBoard> board;
	if(!currentBoard.isEmpty()) {
		board = BBSManager::getInstance()->getBoard(ss(address), ss(currentBoard));
	}
	if(!board) {
		documentTitleLabel->setText(tr("No bulletin boards"));
		documentMetaLabel->clear();
		return;
	}
	documentTitleLabel->setText(clean(board->title.empty() ? board->name : board->title));
	QString text = board->subscribed ? tr("Subscribed") : board->canSubscribe() ? tr("Available") : tr("Read only");
	if(board->gap) {
		text += tr(" | History gap");
	}
	if(board->postCount >= 0) {
		text += tr(" | %1 posts").arg(board->postCount);
	}
	documentMetaLabel->setText(text);
	document->addMarkup(plainMarkup(BBSManager::sanitizeDisplayText(board->description, 4096)));
	document->verticalScrollBar()->setValue(0);
}

void BbsFrame::boardSelected() {
	if(refreshing) {
		return;
	}
	auto* item = boards->currentItem();
	const auto next = item ? item->data(0, Qt::UserRole).toString() : QString();
	if(next == currentBoard) {
		return;
	}
	currentBoard = next;
	currentTth.clear();
	refreshEntries();
	updateActions();
}

void BbsFrame::entrySelected() {
	if(refreshing) {
		return;
	}
	auto* item = entries->currentItem();
	currentTth = item ? item->data(0, Qt::UserRole).toString() : QString();
	refreshDocument();
}

bool BbsFrame::selectBoard(const QString& name) {
	for(int i = 0; i < boards->topLevelItemCount(); ++i) {
		if(boards->topLevelItem(i)->data(0, Qt::UserRole).toString() == name) {
			boards->setCurrentItem(boards->topLevelItem(i));
			return true;
		}
	}
	return false;
}

bool BbsFrame::selectEntry(const QString& tth) {
	for(int i = 0; i < entries->topLevelItemCount(); ++i) {
		if(entries->topLevelItem(i)->data(0, Qt::UserRole).toString() == tth) {
			entries->setCurrentItem(entries->topLevelItem(i));
			return true;
		}
	}
	return false;
}

void BbsFrame::subscribe() {
	auto* adc = adcHubOf(hubWidget, address);
	std::optional<BBSBoard> board;
	if(!currentBoard.isEmpty()) {
		board = BBSManager::getInstance()->getBoard(ss(address), ss(currentBoard));
	}
	if(!adc || !adc->supportsBBS() || !board) {
		say(tr("BBS0 is not available on the connected hub."));
		return;
	}
	std::string error;
	if(adc->subscribeBBS(board->name, BBSManager::getInstance()->getResumeTimestamp(ss(address), board->name), error)) {
		say(tr("Subscribed to the board."));
	}
	if(!error.empty()) {
		say(qs(error));
	}
}

void BbsFrame::leave() {
	auto* adc = adcHubOf(hubWidget, address);
	std::optional<BBSBoard> board;
	if(!currentBoard.isEmpty()) {
		board = BBSManager::getInstance()->getBoard(ss(address), ss(currentBoard));
	}
	if(!adc || !adc->supportsBBS() || !board) {
		say(tr("BBS0 is not available on the connected hub."));
		return;
	}
	std::string error;
	if(adc->unsubscribeBBS(board->name, error)) {
		say(tr("The live board subscription was removed."));
	}
	if(!error.empty()) {
		say(qs(error));
	}
}

void BbsFrame::newThread() {
	auto* adc = adcHubOf(hubWidget, address);
	std::optional<BBSBoard> board;
	if(!currentBoard.isEmpty()) {
		board = BBSManager::getInstance()->getBoard(ss(address), ss(currentBoard));
	}
	if(!adc || !adc->supportsBBS() || !board || !board->canPost()) {
		say(tr("You cannot start a thread on this board."));
		return;
	}
	BbsPostDialog dialog(this, address, qs(board->name), QString(), QString(), board->maxSize);
	if(dialog.exec() != QDialog::Accepted) {
		return;
	}
	std::string error;
	if(adc->postBBS(board->name, std::string(), ss(dialog.subject()), ss(dialog.body()), dialog.richText(), error)) {
		say(tr("Post submitted; publication is pending hub acceptance."));
	}
	if(!error.empty()) {
		say(qs(error));
	}
}

void BbsFrame::reply() {
	auto* adc = adcHubOf(hubWidget, address);
	auto* manager = BBSManager::getInstance();
	std::optional<BBSBoard> board;
	std::optional<BBSEntry> entry;
	if(!currentBoard.isEmpty()) {
		board = manager->getBoard(ss(address), ss(currentBoard));
		if(!currentTth.isEmpty()) {
			entry = manager->getEntry(ss(address), ss(currentBoard), ss(currentTth));
		}
	}
	if(!adc || !adc->supportsBBS() || !board || !entry || !board->canReply()) {
		say(tr("You cannot reply to this post."));
		return;
	}
	const auto doc = manager->getDocument(entry->tth);
	auto subject = qs(BBSManager::sanitizeDisplayText(doc && !doc->subject.empty() ? doc->subject : entry->subject));
	if(!subject.startsWith(QStringLiteral("Re:"), Qt::CaseInsensitive)) {
		subject = QStringLiteral("Re: ") + subject;
	}
	BbsPostDialog dialog(this, address, qs(board->name), qs(entry->tth), subject, board->maxSize);
	if(dialog.exec() != QDialog::Accepted) {
		return;
	}
	std::string error;
	if(adc->postBBS(board->name, entry->tth, ss(dialog.subject()), ss(dialog.body()), dialog.richText(), error)) {
		say(tr("Reply submitted; publication is pending hub acceptance."));
	}
	if(!error.empty()) {
		say(qs(error));
	}
}

void BbsFrame::fetch() {
	if(currentBoard.isEmpty() || currentTth.isEmpty()) {
		return;
	}
	auto* manager = BBSManager::getInstance();
	const auto entry = manager->getEntry(ss(address), ss(currentBoard), ss(currentTth));
	if(!entry) {
		return;
	}
	if(manager->getDocument(entry->tth)) {
		refreshDocument();
		return;
	}
	std::string error;
	bool started = false;
	if(auto* adc = adcHubOf(hubWidget, address); adc && adc->supportsBBS() && adc->isConnected()) {
		started = adc->fetchBBS(ss(currentBoard), entry->tth, error);
	} else {
		started = manager->loadCachedDocument(ss(address), ss(currentBoard), entry->tth, error);
	}
	if(started) {
		say(manager->getDocument(entry->tth) ? tr("The cached post was verified.") : tr("Searching for the post by exact TTH."));
	}
	if(!error.empty()) {
		say(qs(error));
	}
	refreshEntries();
	updateActions();
}

void BbsFrame::withdraw() {
	auto* adc = adcHubOf(hubWidget, address);
	auto* manager = BBSManager::getInstance();
	std::optional<BBSBoard> board;
	std::optional<BBSEntry> entry;
	if(!currentBoard.isEmpty()) {
		board = manager->getBoard(ss(address), ss(currentBoard));
		if(!currentTth.isEmpty()) {
			entry = manager->getEntry(ss(address), ss(currentBoard), ss(currentTth));
		}
	}
	if(!adc || !adc->supportsBBS() || !board || !entry) {
		return;
	}
	const auto myCid = myCidOf(adc);
	if(!board->canWithdrawAny() && (myCid.empty() || entry->authorId != myCid || !board->canWithdrawOwn())) {
		say(tr("You cannot withdraw this post."));
		return;
	}
	const auto subject = clean(entry->subject.empty() ? entry->tth : entry->subject);
	const auto text = subject + tr("\n\nWithdraw this post from the board? Existing peer copies cannot be deleted.");
	const bool yes = withdrawPrompt() ? withdrawPrompt()(this, text)
		: QMessageBox::question(this, tr("Withdraw BBS post"), text, QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes;
	if(!yes) {
		return;
	}
	std::string error;
	if(adc->withdrawBBS(board->name, entry->tth, error)) {
		say(tr("Withdrawal requested."));
	}
	if(!error.empty()) {
		say(qs(error));
	}
}

void BbsFrame::copyTth() {
	if(!currentTth.isEmpty() && !currentBoard.isEmpty() &&
		BBSManager::getInstance()->getEntry(ss(address), ss(currentBoard), ss(currentTth)))
	{
		QApplication::clipboard()->setText(currentTth);
	}
}

void BbsFrame::openHub() {
	Q_EMIT openHubRequested(address);
}

QMenu* BbsFrame::boardMenu() {
	std::optional<BBSBoard> board;
	if(!currentBoard.isEmpty()) {
		board = BBSManager::getInstance()->getBoard(ss(address), ss(currentBoard));
	}
	if(!board) {
		return nullptr;
	}
	auto* menu = new QMenu(this);
	setMenuTitle(menu, icon(), clean(board->title.empty() ? board->name : board->title));
	const bool online = isOnline();
	menu->addAction(resIcon("Play"), tr("&Subscribe"), this, [this] { subscribe(); })->setEnabled(online && board->canSubscribe() && !board->subscribed);
	menu->addAction(resIcon("Pause"), tr("&Leave board"), this, [this] { leave(); })->setEnabled(online && board->subscribed);
	menu->addSeparator();
	menu->addAction(resIcon("Notepad"), tr("&New thread...\tCtrl+N"), this, [this] { newThread(); })->setEnabled(online && board->canPost());
	return menu;
}

QMenu* BbsFrame::entryMenu() {
	auto* manager = BBSManager::getInstance();
	std::optional<BBSEntry> entry;
	if(!currentBoard.isEmpty() && !currentTth.isEmpty()) {
		entry = manager->getEntry(ss(address), ss(currentBoard), ss(currentTth));
	}
	if(!entry) {
		return nullptr;
	}
	const auto board = manager->getBoard(ss(address), ss(currentBoard));
	auto* menu = new QMenu(this);
	setMenuTitle(menu, icon(), clean(entry->subject.empty() ? entry->tth : entry->subject));
	const bool online = isOnline();
	menu->addAction(resIcon("Download"), tr("&Fetch and verify"), this, [this] { fetch(); })->setEnabled(
		!manager->getDocument(entry->tth) && !manager->isDocumentPending(ss(address), ss(currentBoard), entry->tth));
	menu->addAction(resIcon("Chat"), tr("&Reply...\tCtrl+R"), this, [this] { reply(); })->setEnabled(board && online && board->canReply());
	const auto myCid = myCidOf(adcHubOf(hubWidget, address));
	const bool canWithdraw = board && online && (board->canWithdrawAny() || (!myCid.empty() && entry->authorId == myCid && board->canWithdrawOwn()));
	menu->addAction(resIcon("Remove"), tr("&Withdraw"), this, [this] { withdraw(); })->setEnabled(canWithdraw);
	menu->addSeparator();
	menu->addAction(resIcon("Magnet"), tr("Copy &TTH"), this, [this] { copyTth(); });
	return menu;
}

} // namespace nox
