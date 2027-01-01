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

#include "Core.h"
#include "ExperimentalTabs.h"

#include "Convert.h"
#include "DesktopIntegration.h"
#include "GeoIpUpdate.h"
#include "LiveSettings.h"
#include "LockPassword.h"
#include "MenuTitle.h"
#include "frames/EmptyTextTree.h"
#include "frames/Encodings.h"
#include "frames/Frame.h"
#include "frames/MagnetDialog.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTreeWidget>

#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/private_chat/MessageOutbox.h>
#include <dcpp/settings/HubSettings.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::SettingsManager;

namespace {

constexpr int bytesPerKiB = 1024;
/** The largest count of KiB a setting kept in bytes can hold. */
constexpr int maxKiB = static_cast<int>((static_cast<long long>(0x7fffffff) + bytesPerKiB - 1) / bytesPerKiB);

constexpr int noLimit = ExperimentalTab::noLimit;

/** The roles a row of the temporary shares has: its file, route, hash and the user it is for. */
enum Role { PathRole = Qt::UserRole, RouteRole, TthRole, RecipientRole, SizeRole, NameRole };

}

ChatSharingTab::ChatSharingTab(LiveSettings& live, QWidget* parent) :
	ExperimentalTab(tr("Chat and sharing"), live, parent)
{
}

void ChatSharingTab::build() {
	{
		auto* group = addGroup(Left, tr("Rich text and temporary shares"), "IDH_SETTINGS_EXPERIMENTAL_TEMP_SHARES");
		addCheck(group, tr("Enable ADC RTF0 CommonMark chat"), SettingsManager::ENABLE_RICH_TEXT,
			"IDH_SETTINGS_EXPERIMENTAL_ENABLE_RICH_TEXT");
		addCheck(group, tr("Enable temporary file sharing in chats"), SettingsManager::ENABLE_RTF_TEMP_SHARES,
			"IDH_SETTINGS_EXPERIMENTAL_ENABLE_TEMP_SHARES");
		addCheck(group, tr("Insert dropped image files as inline media"), SettingsManager::RTF_DROPPED_IMAGES_INLINE,
			"IDH_SETTINGS_EXPERIMENTAL_DROPPED_IMAGES_INLINE");
		addCheck(group, tr("Play animated GIF pictures in chats"), SettingsManager::ANIMATE_CHAT_PICTURES,
			"IDH_SETTINGS_EXPERIMENTAL_ANIMATE_PICTURES");
		addInt(group, tr("Rich text message size limit"), SettingsManager::RICH_TEXT_MAX_SIZE,
			"IDH_SETTINGS_EXPERIMENTAL_RICH_TEXT_MAX_SIZE", tr("KiB"), 1, maxKiB, bytesPerKiB);
		addInt(group, tr("Clickable chat link length limit"), SettingsManager::CHAT_LINK_MAX_LENGTH,
			"IDH_SETTINGS_EXPERIMENTAL_CHAT_LINK_MAX_LENGTH", tr("characters"), 1, noLimit);
		addInt(group, tr("Maximum temporary shares"), SettingsManager::RTF_TEMP_SHARE_LIMIT,
			"IDH_SETTINGS_EXPERIMENTAL_TEMP_SHARE_LIMIT", tr("files"), 1, 10000);
		addInt(group, tr("Automatically remove temporary shares after"), SettingsManager::RTF_TEMP_SHARE_EXPIRATION,
			"IDH_SETTINGS_EXPERIMENTAL_TEMP_SHARE_EXPIRATION", tr("minutes (0 = never)"), 0, noLimit);
	}
	{
		// Users whose chat is ignored get none of the share.
		auto* group = addGroup(Left, tr("Ignored users"), "IDH_SETTINGS_EXPERIMENTAL_IGNORED_USERS");
		addNote(group, tr("Ignored users get no search results and no files. Their file list has one file:"));
		auto* text = new QLineEdit(group);
		setHelp(text, "IDH_SETTINGS_EXPERIMENTAL_IGNORED_LIST_TEXT");
		text->setAccessibleName(tr("Name of the file in the file list of ignored users"));
		text->setPlaceholderText(qs(SettingsManager::getInstance()->getDefault(SettingsManager::IGNORED_USERS_LIST_TEXT)));
		groupGrid(group)->addWidget(text, nextRow(group), 0, 1, 4);
		live.addText(text, SettingsManager::IGNORED_USERS_LIST_TEXT, [] {
			return qs(SETTING(IGNORED_USERS_LIST_TEXT));
		}, [](const QString& entered) {
			auto value = ss(entered);
			dcpp::Util::trim(value);
			auto* settings = SettingsManager::getInstance();
			if(value.empty()) {
				// An empty field brings back the default text.
				if(settings->isDefault(SettingsManager::IGNORED_USERS_LIST_TEXT)) {
					return false;
				}
				settings->unset(SettingsManager::IGNORED_USERS_LIST_TEXT);
				return true;
			}
			if(value == SETTING(IGNORED_USERS_LIST_TEXT)) {
				return false;
			}
			settings->set(SettingsManager::IGNORED_USERS_LIST_TEXT, value);
			return true;
		});
		addCheck(group, tr("Refuse their connections instead (no file list at all)"),
			SettingsManager::IGNORED_USERS_BLOCK_CONNECTIONS, "IDH_SETTINGS_EXPERIMENTAL_IGNORED_BLOCK");
	}
	{
		auto* group = addGroup(Right, tr("Active temporary shares"), "IDH_SETTINGS_EXPERIMENTAL_TEMP_SHARES", true);
		auto* grid = groupGrid(group);
		auto* shares = new EmptyTextTree(group);
		shares->setEmptyText(tr("No temporary attachment shares are active"));
		list = shares;
		list->setHeaderLabels({ tr("File"), tr("Size"), tr("Route"), tr("TTH"), tr("Path") });
		list->setRootIsDecorated(false);
		list->setAllColumnsShowFocus(true);
		list->setUniformRowHeights(true);
		list->setSelectionMode(QAbstractItemView::ExtendedSelection);
		list->setContextMenuPolicy(Qt::CustomContextMenu);
		list->setMinimumHeight(110);
		list->setAccessibleName(tr("Active temporary shares"));
		list->header()->setStretchLastSection(true);
		list->header()->resizeSection(0, 130);
		list->header()->resizeSection(1, 75);
		list->header()->resizeSection(2, 140);
		list->header()->resizeSection(3, 250);
		setHelp(list, "IDH_SETTINGS_EXPERIMENTAL_TEMP_SHARES");
		grid->addWidget(list, nextRow(group), 0, 1, 4);
		grid->setRowStretch(grid->rowCount() - 1, 1);
		connect(list, &QTreeWidget::itemSelectionChanged, this, &ChatSharingTab::selectionChanged);
		connect(list, &QWidget::customContextMenuRequested, this, &ChatSharingTab::contextMenu);

		auto* buttons = new QHBoxLayout;
		remove = new QPushButton(tr("&Remove selected"), group);
		clear = new QPushButton(tr("&Clear all"), group);
		auto* refreshButton = new QPushButton(tr("Re&fresh"), group);
		for(auto* button: { remove, clear, refreshButton }) {
			setHelp(button, "IDH_SETTINGS_EXPERIMENTAL_TEMP_SHARES");
			buttons->addWidget(button);
		}
		buttons->addStretch(1);
		grid->addLayout(buttons, nextRow(group), 0, 1, 4);
		connect(remove, &QPushButton::clicked, this, &ChatSharingTab::removeSelected);
		connect(clear, &QPushButton::clicked, this, [this] {
			if(QMessageBox::question(this, tr("Temporary shares"),
				tr("Remove all active temporary attachment shares and cancel pending preparations?")) == QMessageBox::Yes)
			{
				clearAll();
			}
		});
		connect(refreshButton, &QPushButton::clicked, this, [this] { refresh(); });
		summary = new QLabel(QStringLiteral(" "), group);
		grid->addWidget(summary, nextRow(group), 0, 1, 4);
	}
	refresh();
}

void ChatSharingTab::refresh() {
	if(!list) {
		return;
	}
	// Asked each time the window is shown: the list is filled again only when its rows changed, so the selection and the
	// scroll position stay.
	QList<QStringList> rows;
	QList<QList<QVariant>> data;
	const auto shares = dcpp::ShareManager::getInstance()->getTempShares();
	for(const auto& share: shares) {
		bool available = false;
		try {
			dcpp::File file(share.realPath, dcpp::File::READ, dcpp::File::OPEN | dcpp::File::SHARED);
			available = file.getSize() == share.size && file.getLastModified() == share.timestamp;
		} catch(...) {
		}
		auto name = qs(dcpp::Util::getFileName(share.realPath));
		if(!available) {
			name += tr(" (missing or changed)");
		}
		auto route = qs(share.hubUrl);
		if(share.recipient) {
			// Shared in a private chat: only this user can download it.
			const auto nicks = dcpp::ClientManager::getInstance()->getNicks(share.recipient);
			route += QStringLiteral(" (") + (nicks.empty() ? tr("private chat") : tr("private chat with %1").arg(qs(nicks.front()))) +
				QLatin1Char(')');
		}
		const auto tth = qs(share.tth.toBase32());
		rows.push_back({ name, qs(dcpp::Util::formatBytes(share.size)), route, tth, qs(share.realPath) });
		data.push_back({ qs(share.realPath), qs(share.hubUrl), tth, qs(share.recipient.toBase32()),
			QVariant::fromValue<qlonglong>(share.size), qs(dcpp::Util::getFileName(share.realPath)) });
	}
	summary->setText(tr("Active temporary shares: %1").arg(shares.size()));
	if(filled && rows == listed) {
		return;
	}
	list->clear();
	for(int i = 0; i < rows.size(); ++i) {
		auto* item = new QTreeWidgetItem(list, rows[i]);
		for(int role = 0; role < data[i].size(); ++role) {
			item->setData(0, PathRole + role, data[i][role]);
		}
		item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
	}
	listed = rows;
	filled = true;
	selectionChanged();
}

void ChatSharingTab::selectionChanged() {
	remove->setEnabled(!list->selectedItems().isEmpty());
	clear->setEnabled(list->topLevelItemCount() != 0);
}

QString ChatSharingTab::selectedMagnet() const {
	const auto selected = list->selectedItems();
	if(selected.size() != 1) {
		return QString();
	}
	const auto* item = selected.front();
	return magnet::make(item->data(0, TthRole).toString(), item->data(0, NameRole).toString(), item->data(0, SizeRole).toLongLong());
}

void ChatSharingTab::contextMenu(const QPoint& at) {
	const auto selected = list->selectedItems().size();
	QMenu menu(this);
	setMenuTitle(&menu, resIcon("Magnet"), selected == 1 ? list->selectedItems().front()->text(0) : tr("Active temporary shares"));
	menu.addAction(resIcon("Magnet"), tr("Copy magnet link to clipboard"), this, [this] {
		const auto link = selectedMagnet();
		if(!link.isEmpty()) {
			QApplication::clipboard()->setText(link);
		}
	})->setEnabled(selected == 1);
	menu.addAction(tr("&Remove"), this, &ChatSharingTab::removeSelected)->setEnabled(selected != 0);
	menu.exec(list->viewport()->mapToGlobal(at));
}

void ChatSharingTab::removeSelected() {
	for(auto* item: list->selectedItems()) {
		try {
			dcpp::ShareManager::getInstance()->removeTempShare(ss(item->data(0, PathRole).toString()),
				dcpp::TTHValue(ss(item->data(0, TthRole).toString())), ss(item->data(0, RouteRole).toString()),
				dcpp::CID(ss(item->data(0, RecipientRole).toString())));
		} catch(...) {
		}
	}
	refresh();
}

void ChatSharingTab::clearAll() {
	dcpp::ShareManager::getInstance()->clearTempShares();
	refresh();
}

TransfersTab::TransfersTab(LiveSettings& live, QWidget* parent) :
	ExperimentalTab(tr("Transfers and hashing"), live, parent)
{
}

void TransfersTab::build() {
	{
		auto* group = addGroup(Left, tr("File lists"));
		addInt(group, tr("Largest file list to download"), SettingsManager::MAX_FILELIST_DOWNLOAD_SIZE,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_FILELIST_DOWNLOAD_SIZE", tr("MiB (0 = no limit)"), 0, noLimit);
		addInt(group, tr("Largest file list to open (XML)"), SettingsManager::MAX_FILELIST_SIZE,
			"IDH_SETTINGS_EXPERT_MAX_FILELIST_SIZE", tr("MiB (0 = no limit)"), 0, noLimit);
		addInt(group, tr("Generated partial file list limit"), SettingsManager::MAX_PARTIAL_LIST_BYTES,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_PARTIAL_LIST_BYTES", tr("KiB"), 1, maxKiB, bytesPerKiB);
		addInt(group, tr("Received partial file list limit"), SettingsManager::MAX_RECEIVED_PARTIAL_LIST_BYTES,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_RECEIVED_PARTIAL_LIST_BYTES", tr("KiB"), 1, maxKiB, bytesPerKiB);
		addCheck(group, tr("Prefer Zstandard over zlib when the peer supports both"), SettingsManager::PREFER_ZSTD,
			"IDH_SETTINGS_EXPERIMENTAL_PREFER_ZSTD");
		addCheck(group, tr("Cache file lists on disk and load file entries on demand"), SettingsManager::FILELIST_CACHE,
			"IDH_SETTINGS_EXPERIMENTAL_FILELIST_CACHE");
		addNote(group, tr("The XML limit is also under Settings > Advanced > Experts only."), "IDH_SETTINGS_EXPERT_MAX_FILELIST_SIZE");
	}
	{
		auto* group = addGroup(Left, tr("Multi-connection transfers (MCN)"));
		addInt(group, tr("Maximum regular download connections per user"), SettingsManager::MAX_MCN_DOWNLOADS,
			"IDH_SETTINGS_EXPERIMENTAL_MCN_DOWNLOADS", tr("connections"), 1, 100);
		addInt(group, tr("Maximum regular upload connections per user"), SettingsManager::MAX_MCN_UPLOADS,
			"IDH_SETTINGS_EXPERIMENTAL_MCN_UPLOADS", tr("connections"), 1, 100);
	}
	{
		auto* group = addGroup(Right, tr("Hashing and share database"));
		addInt(group, tr("Maximum hash speed"), SettingsManager::MAX_HASH_SPEED,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_HASH_SPEED", tr("MiB/s per drive (0 = unlimited)"), 0, noLimit);
		addInt(group, tr("Drives hashed at the same time"), SettingsManager::MAX_HASH_VOLUMES,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_HASH_VOLUMES", tr("drives"),
			SettingsManager::MAX_HASH_VOLUMES_MIN, SettingsManager::MAX_HASH_VOLUMES_MAX);
		addInt(group, tr("Hashing worker threads"), SettingsManager::HASHING_THREADS,
			"IDH_SETTINGS_EXPERIMENTAL_HASHING_THREADS", tr("threads"),
			SettingsManager::HASHING_THREADS_MIN, SettingsManager::HASHING_THREADS_MAX);
		addInt(group, tr("Hash database write batch size"), SettingsManager::HASH_DB_WRITE_BATCH_SIZE,
			"IDH_SETTINGS_EXPERIMENTAL_HASH_BATCH_SIZE", tr("statements"), 1, noLimit);
		addCheck(group, tr("Report each hashed file in the system log"), SettingsManager::LOG_HASHED_FILES,
			"IDH_SETTINGS_ADVANCED_LOG_HASHED_FILES");
		addCheck(group, tr("Verify hash database on startup"), SettingsManager::HASH_DB_VERIFY_STARTUP,
			"IDH_SETTINGS_EXPERIMENTAL_HASH_VERIFY_STARTUP");
		addCheck(group, tr("Compact hash database after rebuild"), SettingsManager::HASH_DB_COMPACT_ON_REBUILD,
			"IDH_SETTINGS_EXPERIMENTAL_HASH_COMPACT_REBUILD");
		addCheck(group, tr("Use cached share tree on startup"), SettingsManager::SHARE_CACHE,
			"IDH_SETTINGS_EXPERIMENTAL_SHARE_CACHE");

		auto* row = new QHBoxLayout;
		const std::pair<QString, Task> tasks[] = {
			{ tr("&Verify"), Verify }, { tr("Full &check"), FullCheck }, { tr("&Optimize"), Optimize }, { tr("&Compact"), Compact }
		};
		for(const auto& task: tasks) {
			auto* button = new QPushButton(task.first, group);
			setHelp(button, "IDH_SETTINGS_EXPERIMENTAL_HASH_MAINTENANCE");
			const auto which = task.second;
			connect(button, &QPushButton::clicked, this, [this, which] { start(which); });
			buttons.push_back(button);
			row->addWidget(button);
		}
		row->addStretch(1);
		groupGrid(group)->addLayout(row, nextRow(group), 0, 1, 4);
		status = new QLabel(QStringLiteral(" "), group);
		setHelp(status, "IDH_SETTINGS_EXPERIMENTAL_HASH_MAINTENANCE");
		groupGrid(group)->addWidget(status, nextRow(group), 0, 1, 4);
	}
}

void TransfersTab::start(Task task) {
	if(running) {
		return;
	}
	if(task == Compact && QMessageBox::question(this, tr("Hash database"), tr("Compact the hash database now?")) != QMessageBox::Yes) {
		return;
	}
	running = true;
	QPointer<TransfersTab> self(this);
	// The core calls back on its own thread.
	auto done = [self](const QString& success, const QString& failure) {
		return [self, success, failure](bool ok, const std::string& error) {
			const auto message = qs(error);
			QMetaObject::invokeMethod(qApp, [self, ok, message, success, failure] {
				if(self) {
					self->finished(ok, message, success, failure);
				}
			}, Qt::QueuedConnection);
		};
	};
	auto* hashes = dcpp::HashManager::getInstance();
	switch(task) {
	case Verify:
	case FullCheck:
		status->setText(task == FullCheck ? tr("Checking the hash database...") : tr("Verifying the hash database..."));
		hashes->verifyHashStoreAsync(task == FullCheck, done(tr("Hash database check passed"),
			tr("Hash database check failed; see the system log for details")));
		break;
	case Optimize:
		status->setText(tr("Optimizing the hash database..."));
		hashes->optimizeHashStoreAsync(done(tr("Hash database optimized"), QString()));
		break;
	case Compact:
		status->setText(tr("Compacting the hash database..."));
		hashes->compactHashStoreAsync(done(tr("Hash database compacted"), QString()));
		break;
	}
}

void TransfersTab::finished(bool ok, const QString& error, const QString& success, const QString& failure) {
	running = false;
	status->setText(QStringLiteral(" "));
	const bool failed = !error.isEmpty() || !ok;
	const auto message = !error.isEmpty() ? error : (ok ? success : failure);
	QMessageBox box(!error.isEmpty() ? QMessageBox::Critical : (failed ? QMessageBox::Warning : QMessageBox::Information),
		tr("Hash database"), message, QMessageBox::Ok, this);
	box.exec();
}

PrivateSendTab::PrivateSendTab(LiveSettings& live, QWidget* parent) :
	ExperimentalTab(tr("Private Send"), live, parent)
{
}

void PrivateSendTab::build() {
	{
		auto* group = addGroup(Left, tr("Private Send (experimental PFT1)"));
		addCheck(group, tr("Enable Private Send (requires TLS 1.2+)"), SettingsManager::ENABLE_PRIVATE_SEND,
			"IDH_SETTINGS_EXPERIMENTAL_ENABLE_PRIVATE_SEND");
		addCheck(group, tr("Require contact verification (off for testing)"), SettingsManager::PFT_REQUIRE_VERIFICATION,
			"IDH_SETTINGS_EXPERIMENTAL_PFT_REQUIRE_VERIFICATION");
		addNote(group, tr("Use Private Send in a private chat's menu.\nTesting mode skips contact verification on this client."));
		addNote(group, tr("Disabling revokes transfers. Received files stay in a protected, unshared folder;\n"
			"files never open automatically."));
	}
	{
		auto* group = addGroup(Right, tr("Time limits"));
		addInt(group, tr("Offer expires after"), SettingsManager::PFT_OFFER_MINUTES, "IDH_SETTINGS_EXPERIMENTAL_PFT_OFFER_MINUTES",
			tr("minutes"), 1, 1440);
		addInt(group, tr("Accepted transfer expires after"), SettingsManager::PFT_TRANSFER_MINUTES,
			"IDH_SETTINGS_EXPERIMENTAL_PFT_TRANSFER_MINUTES", tr("minutes"), 1, 10080);
	}
	{
		auto* group = addGroup(Right, tr("Key exchange"), "IDH_SETTINGS_EXPERIMENTAL_REQUIRE_PQ_PRIVATE");
		addCheck(group, tr("Require post-quantum key exchange for private chats and Private Send"),
			SettingsManager::REQUIRE_PQ_PRIVATE, "IDH_SETTINGS_EXPERIMENTAL_REQUIRE_PQ_PRIVATE");
		addNote(group, tr("Both clients need TLS 1.3 with X25519MLKEM768 (OpenSSL 3.5 or later).\n"
			"Otherwise the chat or transfer is refused. Applies to new connections."), "IDH_SETTINGS_EXPERIMENTAL_REQUIRE_PQ_PRIVATE");
	}
}

ProtocolLimitsTab::ProtocolLimitsTab(LiveSettings& live, QWidget* parent) :
	ExperimentalTab(tr("Protocol limits"), live, parent)
{
}

void ProtocolLimitsTab::build() {
	{
		auto* group = addGroup(Left, tr("Direct private-message channels (CCPM)"), "IDH_SETTINGS_EXPERIMENTAL_CCPM_RECONNECT_BASE_DELAY");
		addInt(group, tr("Initial automatic reconnect delay"), SettingsManager::CCPM_RECONNECT_BASE_DELAY,
			"IDH_SETTINGS_EXPERIMENTAL_CCPM_RECONNECT_BASE_DELAY", tr("seconds"),
			SettingsManager::CCPM_RECONNECT_DELAY_MIN, SettingsManager::CCPM_RECONNECT_DELAY_MAX);
		addInt(group, tr("Maximum automatic reconnect delay"), SettingsManager::CCPM_RECONNECT_MAX_DELAY,
			"IDH_SETTINGS_EXPERIMENTAL_CCPM_RECONNECT_MAX_DELAY", tr("seconds"),
			SettingsManager::CCPM_RECONNECT_DELAY_MIN, SettingsManager::CCPM_RECONNECT_DELAY_MAX);
		addInt(group, tr("Stable connection reset time"), SettingsManager::CCPM_STABLE_CONNECTION_TIME,
			"IDH_SETTINGS_EXPERIMENTAL_CCPM_STABLE_CONNECTION_TIME", tr("seconds"),
			SettingsManager::CCPM_STABLE_CONNECTION_TIME_MIN, SettingsManager::CCPM_STABLE_CONNECTION_TIME_MAX);
		addInt(group, tr("Maximum automatic reconnect attempts"), SettingsManager::CCPM_MAX_AUTOMATIC_ATTEMPTS,
			"IDH_SETTINGS_EXPERIMENTAL_CCPM_MAX_AUTOMATIC_ATTEMPTS", tr("attempts"),
			SettingsManager::CCPM_AUTOMATIC_ATTEMPTS_MIN, SettingsManager::CCPM_AUTOMATIC_ATTEMPTS_MAX);
	}
	{
		auto* group = addGroup(Left, tr("Hub authentication"), "IDH_SETTINGS_EXPERIMENTAL_ADC_MIN_SALT_LENGTH");
		addInt(group, tr("Minimum ADC password challenge length"), SettingsManager::ADC_MIN_SALT_LENGTH,
			"IDH_SETTINGS_EXPERIMENTAL_ADC_MIN_SALT_LENGTH", tr("characters"),
			SettingsManager::ADC_MIN_SALT_LENGTH_MIN, SettingsManager::ADC_MIN_SALT_LENGTH_MAX);
	}
	{
		auto* group = addGroup(Left, tr("NMDC hubs"), "IDH_SETTINGS_EXPERIMENTAL_NMDC_ENCODING");
		const int row = nextRow(group);
		auto* label = new QLabel(tr("Default encoding for NMDC hubs"), group);
		auto* encoding = new QComboBox(group);
		encoding->setAccessibleName(tr("Default encoding for NMDC hubs"));
		setHelp(label, "IDH_SETTINGS_EXPERIMENTAL_NMDC_ENCODING");
		setHelp(encoding, "IDH_SETTINGS_EXPERIMENTAL_NMDC_ENCODING");
		groupGrid(group)->addWidget(label, row, 0);
		groupGrid(group)->addWidget(encoding, row, 1, 1, 3);
		live.addCombo(encoding, SettingsManager::NMDC_ENCODING, [encoding] {
			const auto stored = qs(SETTING(NMDC_ENCODING));
			const auto shown = selectedEncoding(encoding);
			if(encoding->count() == 0 || shown.isEmpty() != stored.isEmpty() ||
				(!stored.isEmpty() && dcpp::Text::getCodePage(ss(shown)) != dcpp::Text::getCodePage(ss(stored))))
			{
				fillEncodings(encoding, QObject::tr("Default"), stored);
			}
		}, [encoding] {
			const auto value = ss(selectedEncoding(encoding));
			if(value == SETTING(NMDC_ENCODING)) {
				return false;
			}
			SettingsManager::getInstance()->set(SettingsManager::NMDC_ENCODING, value);
			return true;
		});
		addNote(group, tr("Favorite hubs can choose their own encoding.\nChoose 65001 (UTF-8) for hubs that use UTF-8."),
			"IDH_SETTINGS_EXPERIMENTAL_NMDC_ENCODING");
	}
	{
		auto* group = addGroup(Left, tr("LAN peers"), "IDH_SETTINGS_EXPERIMENTAL_ALLOW_PRIVATE_PEERS");
		addCheck(group, tr("Allow peers at private LAN addresses on every hub"), SettingsManager::ALLOW_PRIVATE_PEERS,
			"IDH_SETTINGS_EXPERIMENTAL_ALLOW_PRIVATE_PEERS");
		addNote(group, tr("For hubs reached at a public address whose users connect over your LAN.\n"
			"Favorite hubs and groups can choose their own setting."), "IDH_SETTINGS_EXPERIMENTAL_ALLOW_PRIVATE_PEERS");
	}
	{
		auto* group = addGroup(Right, tr("Protocol resource limits"));
		addInt(group, tr("Queued protocol data limit"), SettingsManager::MAX_QUEUED_PROTOCOL_DATA,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_QUEUED_PROTOCOL_DATA", tr("KiB"), 1, maxKiB, bytesPerKiB);
		addInt(group, tr("Concurrent peer connection limit"), SettingsManager::MAX_CONCURRENT_CONNECTIONS,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_CONCURRENT_CONNECTIONS", tr("connections"), 1, noLimit);
		addInt(group, tr("Incoming connection flood window"), SettingsManager::FLOOD_WINDOW,
			"IDH_SETTINGS_EXPERIMENTAL_FLOOD_WINDOW", tr("milliseconds"), 1, noLimit);
		addInt(group, tr("Global UDP rate window"), SettingsManager::GLOBAL_WINDOW,
			"IDH_SETTINGS_EXPERIMENTAL_GLOBAL_WINDOW", tr("milliseconds"), 1, noLimit);
		addInt(group, tr("Global UDP packet limit"), SettingsManager::GLOBAL_LIMIT,
			"IDH_SETTINGS_EXPERIMENTAL_GLOBAL_LIMIT", tr("packets per window"), 1, noLimit);
		addInt(group, tr("Per-peer UDP packet limit"), SettingsManager::PEER_LIMIT,
			"IDH_SETTINGS_EXPERIMENTAL_PEER_LIMIT", tr("packets per window"), 1, noLimit);
		addInt(group, tr("Per-peer UDP rate window"), SettingsManager::PEER_WINDOW,
			"IDH_SETTINGS_EXPERIMENTAL_PEER_WINDOW", tr("milliseconds"), 1, noLimit);
		addInt(group, tr("Tracked UDP peer limit"), SettingsManager::MAX_TRACKED_PEERS,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_TRACKED_PEERS", tr("peers"), 1, noLimit);
		addInt(group, tr("Encrypted UDP packet limit"), SettingsManager::MAX_SUDP_PACKET,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_SUDP_PACKET", tr("bytes"), 32, noLimit);
		addInt(group, tr("Stored encrypted UDP key limit"), SettingsManager::MAX_SUDP_KEYS,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_SUDP_KEYS", tr("keys"), 1, noLimit);
		addInt(group, tr("BBS boards per hub limit"), SettingsManager::BBS_MAX_BOARDS,
			"IDH_SETTINGS_EXPERIMENTAL_BBS_MAX_BOARDS", tr("boards"),
			SettingsManager::BBS_MAX_BOARDS_MIN, SettingsManager::BBS_MAX_BOARDS_MAX);
	}
}

OtherTab::OtherTab(LiveSettings& live, QWidget* parent) :
	ExperimentalTab(tr("Other"), live, parent)
{
}

void OtherTab::build() {
	{
		auto* group = addGroup(Left, tr("Offline message outbox"));
		addCheck(group, tr("Keep messages for offline users and send them later"), SettingsManager::ENABLE_MESSAGE_OUTBOX,
			"IDH_SETTINGS_EXPERIMENTAL_ENABLE_OUTBOX");
		addInt(group, tr("Maximum retained messages"), SettingsManager::OUTBOX_MAX_ENTRIES,
			"IDH_SETTINGS_EXPERIMENTAL_OUTBOX_MAX_ENTRIES", tr("messages"),
			dcpp::MessageOutbox::entryLimitMin, dcpp::MessageOutbox::entryLimitMax);
		addInt(group, tr("Maximum message size"), SettingsManager::OUTBOX_MAX_MESSAGE_BYTES,
			"IDH_SETTINGS_EXPERIMENTAL_OUTBOX_MAX_MESSAGE_SIZE", tr("KiB"), dcpp::MessageOutbox::messageLimitMin / bytesPerKiB,
			dcpp::MessageOutbox::messageLimitMax / bytesPerKiB, bytesPerKiB);
		addInt(group, tr("Pending messages expire after"), SettingsManager::OUTBOX_EXPIRY_DAYS,
			"IDH_SETTINGS_EXPERIMENTAL_OUTBOX_EXPIRY_DAYS", tr("days"),
			dcpp::MessageOutbox::expiryDaysMin, dcpp::MessageOutbox::expiryDaysMax);
		addNote(group, tr("Applies to new messages and retries.\nExisting messages keep their deadlines."));
	}
	{
		auto* group = addGroup(Left, tr("Hub user lists"), "IDH_SETTINGS_EXPERIMENTAL_HUB_USER_ICON_SIZE");
		const int row = nextRow(group);
		auto* label = new QLabel(tr("Default user icon size"), group);
		auto* iconSize = new QComboBox(group);
		iconSize->setAccessibleName(tr("Default hub user icon size"));
		setHelp(label, "IDH_SETTINGS_EXPERIMENTAL_HUB_USER_ICON_SIZE");
		setHelp(iconSize, "IDH_SETTINGS_EXPERIMENTAL_HUB_USER_ICON_SIZE");
		for(const int size: dcpp::HubSettings::userIconSizes) {
			iconSize->addItem(tr("%1 px").arg(size), size);
		}
		groupGrid(group)->addWidget(label, row, 0);
		groupGrid(group)->addWidget(iconSize, row, 1, 1, 3);
		live.addCombo(iconSize, SettingsManager::HUB_USER_ICON_SIZE, [iconSize] {
			const int found = iconSize->findData(SETTING(HUB_USER_ICON_SIZE));
			iconSize->setCurrentIndex(found < 0 ? 0 : found);
		}, [iconSize] {
			const int size = iconSize->currentData().isValid() ? iconSize->currentData().toInt() : 16;
			if(size == SETTING(HUB_USER_ICON_SIZE)) {
				return false;
			}
			SettingsManager::getInstance()->set(SettingsManager::HUB_USER_ICON_SIZE, size);
			return true;
		});
		addNote(group, tr("Individual favorite hubs can override this size.\nSizes scale with display DPI."));
	}
	{
		auto* group = addGroup(Left, tr("System Log"), "IDH_SETTINGS_EXPERIMENTAL_MAX_SYSTEM_LOG_ITEMS");
		addInt(group, tr("Maximum System Log items"), SettingsManager::MAX_SYSTEM_LOG_ITEMS,
			"IDH_SETTINGS_EXPERIMENTAL_MAX_SYSTEM_LOG_ITEMS", tr("messages"),
			dcpp::LogManager::MIN_HISTORY_ITEMS, dcpp::LogManager::MAX_HISTORY_ITEMS);
	}
	{
		auto* group = addGroup(Right, tr("Country database"));
		auto* grid = groupGrid(group);
		auto addField = [this, group, grid](const QString& text, const char* help, int setting, bool secret) {
			const int row = nextRow(group);
			auto* label = new QLabel(text, group);
			auto* field = new QLineEdit(group);
			field->setAccessibleName(text);
			if(secret) {
				field->setEchoMode(QLineEdit::Password);
			}
			setHelp(label, help);
			setHelp(field, help);
			grid->addWidget(label, row, 0);
			grid->addWidget(field, row, 1, 1, 3);
			// The license key is kept protected (only this profile can read it back), as the older Windows program protects it.
			live.addText(field, setting, [setting, secret] {
				const auto stored = SettingsManager::getInstance()->get(static_cast<SettingsManager::StrSetting>(setting));
				return qs(secret ? GeoIpUpdate::unprotectKey(stored) : stored);
			}, [setting, secret](const QString& entered) {
				auto value = ss(entered);
				dcpp::Util::trim(value);
				const auto key = static_cast<SettingsManager::StrSetting>(setting);
				const auto stored = SettingsManager::getInstance()->get(key);
				if(value == (secret ? GeoIpUpdate::unprotectKey(stored) : stored)) {
					return false;
				}
				try {
					SettingsManager::getInstance()->set(key, secret ? GeoIpUpdate::protectKey(value) : value);
				} catch(const dcpp::Exception& e) {
					dcpp::LogManager::getInstance()->message(e.getError(), dcpp::LogMessage::SEV_WARNING, "GeoIP");
					return false;
				}
				return true;
			});
		};
		addField(tr("Download URL"), "IDH_SETTINGS_EXPERIMENTAL_GEOIP_DOWNLOAD_URL", SettingsManager::GEOIP_DOWNLOAD_URL, false);
		addNote(group, tr("HTTPS link to a Country .mmdb or .tar.gz file.\nGitHub release assets are supported."),
			"IDH_SETTINGS_EXPERIMENTAL_GEOIP_DOWNLOAD_URL");
		addCheck(group, tr("Download directly from MaxMind (testing override)"), SettingsManager::GEOIP_USE_MAXMIND,
			"IDH_SETTINGS_EXPERIMENTAL_GEOIP_USE_MAXMIND");
		addField(tr("MaxMind account ID"), "IDH_SETTINGS_EXPERIMENTAL_MAXMIND_ACCOUNT_ID", SettingsManager::MAXMIND_ACCOUNT_ID, false);
		addField(tr("License key"), "IDH_SETTINGS_EXPERIMENTAL_MAXMIND_LICENSE_KEY", SettingsManager::MAXMIND_LICENSE_KEY, true);
		addNote(group, tr("The MaxMind login overrides the URL."), "IDH_SETTINGS_EXPERIMENTAL_GEOIP_USE_MAXMIND");
	}
	{
		auto* group = addGroup(Right, tr("Password lock"), "IDH_SETTINGS_WINDOWS_LOCK_PASSWORD");
		auto* grid = groupGrid(group);
		const int row = nextRow(group);
		lockState = new QLabel(group);
		lockSet = new QPushButton(tr("Set password..."), group);
		lockRemove = new QPushButton(tr("Remove password..."), group);
		for(auto* widget: { static_cast<QWidget*>(lockState), static_cast<QWidget*>(lockSet), static_cast<QWidget*>(lockRemove) }) {
			setHelp(widget, "IDH_SETTINGS_WINDOWS_LOCK_PASSWORD");
		}
		grid->addWidget(lockState, row, 0, 1, 2);
		grid->addWidget(lockSet, row, 2);
		grid->addWidget(lockRemove, row, 3);
		connect(lockSet, &QPushButton::clicked, this, &OtherTab::setLockPassword);
		connect(lockRemove, &QPushButton::clicked, this, &OtherTab::removeLockPassword);

		lockOptions << addCheck(group, tr("Lock NoxDC++ when it is minimized"), SettingsManager::LOCK_ON_MINIMIZE,
			"IDH_SETTINGS_WINDOWS_LOCK_ON_MINIMIZE");
		lockOptions.back()->setToolTip(desktop::minimizeNote());
		lockOptions << addCheck(group, tr("Lock NoxDC++ when it starts"), SettingsManager::LOCK_ON_STARTUP,
			"IDH_SETTINGS_WINDOWS_LOCK_ON_STARTUP");
		lockOptions << addCheck(group, tr("Ask for the lock password before exiting"), SettingsManager::LOCK_PASSWORD_TO_EXIT,
			"IDH_SETTINGS_WINDOWS_LOCK_PASSWORD_TO_EXIT");
		addNote(group, tr("Type /lock in any chat to lock NoxDC++ straight away."), "IDH_SETTINGS_WINDOWS_LOCK_PASSWORD");
	}
	updateLockControls();
}

namespace {

OtherTab::Prompts& lockPrompts() {
	static OtherTab::Prompts prompts;
	return prompts;
}

}

void OtherTab::setPrompts(Prompts prompts) {
	lockPrompts() = std::move(prompts);
}

void OtherTab::refresh() {
	updateLockControls();
}

void OtherTab::showLockError(const QString& text) {
	if(lockPrompts().error) {
		lockPrompts().error(this, text);
		return;
	}
	QMessageBox::warning(this, tr("Password lock"), text);
}

void OtherTab::setLockPassword() {
	const bool change = lockpassword::isSet();
	QStringList labels;
	if(change) {
		labels << tr("Current password");
	}
	labels << tr("New password") << tr("Type the new password again");
	const auto title = change ? tr("Change the lock password") : tr("Set a lock password");

	QStringList values;
	if(lockPrompts().ask) {
		values = lockPrompts().ask(this, title, labels);
	} else {
		ParamDialog dialog(this, title);
		for(const auto& label: labels) {
			dialog.addTextBox(label, QString(), true);
		}
		if(dialog.exec() == QDialog::Accepted) {
			values = dialog.values();
		}
	}
	if(values.size() != labels.size()) {
		return;
	}

	int i = 0;
	if(change && !lockpassword::matches(values[i++])) {
		showLockError(tr("The current password is wrong."));
		return;
	}
	const auto password = values[i];
	if(password.isEmpty()) {
		showLockError(tr("The new password can't be empty."));
		return;
	}
	if(password != values[i + 1]) {
		showLockError(tr("The two new passwords don't match."));
		return;
	}
	if(!lockpassword::set(password)) {
		showLockError(tr("The password could not be stored."));
		return;
	}
	live.notify(SettingsManager::LOCK_PASSWORD);
	updateLockControls();
}

void OtherTab::removeLockPassword() {
	if(!lockpassword::isSet()) {
		return;
	}
	const auto title = tr("Remove the lock password");
	const QStringList labels { tr("Current password") };
	QStringList values;
	if(lockPrompts().ask) {
		values = lockPrompts().ask(this, title, labels);
	} else {
		ParamDialog dialog(this, title, labels.front(), QString(), true);
		if(dialog.exec() == QDialog::Accepted) {
			values = dialog.values();
		}
	}
	if(values.size() != 1) {
		return;
	}
	if(!lockpassword::matches(values.front())) {
		showLockError(tr("The current password is wrong."));
		return;
	}
	lockpassword::clear();
	live.notify(SettingsManager::LOCK_PASSWORD);
	updateLockControls();
}

void OtherTab::updateLockControls() {
	if(!lockState) {
		return;
	}
	const bool set = lockpassword::isSet();
	lockState->setText(set ? tr("A lock password is set.") : tr("No lock password is set."));
	lockSet->setText(set ? tr("Change password...") : tr("Set password..."));
	lockRemove->setEnabled(set);

	auto* settings = SettingsManager::getInstance();
	const SettingsManager::BoolSetting options[] = { SettingsManager::LOCK_ON_MINIMIZE,
		SettingsManager::LOCK_ON_STARTUP, SettingsManager::LOCK_PASSWORD_TO_EXIT };
	for(int i = 0; i < lockOptions.size(); ++i) {
		lockOptions[i]->setEnabled(set);
		// Without a password (or with a damaged one) the options are off, as the lock can't work.
		if(!set && settings->get(options[i])) {
			settings->set(options[i], false);
			QSignalBlocker blocker(lockOptions[i]);
			lockOptions[i]->setChecked(false);
			live.notify(options[i]);
		}
	}
	if(!set && !settings->get(SettingsManager::LOCK_PASSWORD).empty()) {
		settings->set(SettingsManager::LOCK_PASSWORD, std::string());
		live.notify(SettingsManager::LOCK_PASSWORD);
	}
}

}
