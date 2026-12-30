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

#include "MessageOutboxDialog.h"

#include "Core.h"
#include "Convert.h"

#include <algorithm>
#include <ctime>

#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <dcpp/private_chat/MessageOutboxManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::MessageOutbox;
using dcpp::MessageOutboxManager;

namespace {

enum Column { Status, Recipient, OriginalHub, Route, Created, Message, ColumnCount };

} // namespace

QString MessageOutboxDialog::stateText(int state) {
	switch(state) {
	case MessageOutbox::QUEUED: return tr("Pending");
	case MessageOutbox::SENDING: return tr("Sending");
	case MessageOutbox::SENT: return tr("Sent (receipt unconfirmed)");
	case MessageOutbox::UNCERTAIN: return tr("Needs review (may be sent)");
	case MessageOutbox::EXPIRED: return tr("Expired");
	}
	return tr("Unknown");
}

MessageOutboxDialog::MessageOutboxDialog(QWidget* parent) : QDialog(parent) {
	setObjectName(QStringLiteral("messageOutboxDialog"));
	setWindowTitle(tr("Message outbox"));
	resize(850, 480);

	auto* layout = new QVBoxLayout(this);
	enable = new QCheckBox(tr("Enable offline messages (save locally and send automatically)"), this);
	enable->setObjectName(QStringLiteral("outboxEnable"));
	enable->setChecked(MessageOutboxManager::getInstance()->isEnabled());
	connect(enable, &QCheckBox::clicked, this, [this](bool checked) {
		MessageOutboxManager::getInstance()->setEnabled(checked);
		refresh();
	});
	layout->addWidget(enable);

	auto* info = new QLabel(tr("Messages are stored as local text. Limits and expiry: View > Experimental > Other. NMDC uses nickname and hub."), this);
	info->setWordWrap(true);
	layout->addWidget(info);
	statusLabel = new QLabel(this);
	statusLabel->setTextFormat(Qt::PlainText);
	statusLabel->setObjectName(QStringLiteral("outboxStatus"));
	statusLabel->setWordWrap(true);
	layout->addWidget(statusLabel);

	list = new QTableWidget(0, ColumnCount, this);
	list->setAccessibleName(tr("Messages"));
	list->setObjectName(QStringLiteral("outboxList"));
	list->setHorizontalHeaderLabels({ tr("Status"), tr("Recipient"), tr("Original hub"), tr("Route"), tr("Created"), tr("Message") });
	list->setSelectionBehavior(QAbstractItemView::SelectRows);
	list->setSelectionMode(QAbstractItemView::SingleSelection);
	list->setEditTriggers(QAbstractItemView::NoEditTriggers);
	list->verticalHeader()->hide();
	list->verticalHeader()->setDefaultSectionSize(list->fontMetrics().height() + 6);
	list->setShowGrid(false);
	list->horizontalHeader()->setStretchLastSection(true);
	list->setColumnWidth(Status, 180);
	list->setColumnWidth(Recipient, 120);
	list->setColumnWidth(OriginalHub, 180);
	list->setColumnWidth(Route, 120);
	list->setColumnWidth(Created, 140);
	connect(list, &QTableWidget::itemSelectionChanged, this, [this] {
		if(!refreshing) {
			selectionChanged();
		}
	});
	layout->addWidget(list, 1);

	previewBox = new QPlainTextEdit(this);
	previewBox->setAccessibleName(tr("Message"));
	previewBox->setObjectName(QStringLiteral("outboxPreview"));
	previewBox->setReadOnly(true);
	previewBox->setFixedHeight(85);
	layout->addWidget(previewBox);

	auto* buttons = new QHBoxLayout;
	removeButton = new QPushButton(tr("Cancel / remove"), this);
	removeButton->setObjectName(QStringLiteral("outboxRemove"));
	connect(removeButton, &QPushButton::clicked, this, [this] { act(false); });
	retryButton = new QPushButton(tr("Retry selected..."), this);
	retryButton->setObjectName(QStringLiteral("outboxRetry"));
	connect(retryButton, &QPushButton::clicked, this, [this] { act(true); });
	auto* close = new QPushButton(tr("Close"), this);
	connect(close, &QPushButton::clicked, this, &QDialog::reject);
	buttons->addWidget(removeButton);
	buttons->addWidget(retryButton);
	buttons->addStretch(1);
	buttons->addWidget(close);
	layout->addLayout(buttons);

	selectionChanged();
	refresh();
	timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &MessageOutboxDialog::refresh);
	timer->start(2000);
}

MessageOutboxDialog::~MessageOutboxDialog() = default;

qint64 MessageOutboxDialog::selectedId() const {
	const auto rowsSelected = list->selectionModel()->selectedRows();
	if(rowsSelected.isEmpty()) {
		return 0;
	}
	const int row = rowsSelected.front().row();
	return row >= 0 && row < entries.size() ? entries[row].id : 0;
}

void MessageOutboxDialog::refresh() {
	try {
		auto* manager = MessageOutboxManager::getInstance();
		const auto error = manager->getError();
		statusLabel->setText(!error.empty() ? tr("Outbox stopped: %1").arg(qs(error)) :
			manager->isEnabled() ? tr("Sending automatically when the original route is ready. Sent does not confirm receipt.") :
			tr("Paused. Enable offline messages to queue and send messages."));
		if(enable->isChecked() != manager->isEnabled()) {
			enable->setChecked(manager->isEnabled());
		}

		const auto id = selectedId();
		const auto snapshot = manager->getStore().list();
		// Idle ticks do not reset the selection, the scroll position and the preview.
		if(static_cast<size_t>(entries.size()) == snapshot.size() && std::equal(snapshot.begin(), snapshot.end(), entries.begin(),
			[](const MessageOutbox::Entry& a, const Row& b) { return a.id == b.id && a.state == b.state && a.expires == b.expires; })) {
			return;
		}
		refreshing = true;
		list->setRowCount(0);
		entries.clear();
		int selectedRow = -1;
		for(const auto& e: snapshot) {
			const int row = list->rowCount();
			list->insertRow(row);
			const QStringList cells = { stateText(e.state), qs(e.nick), qs(e.hub),
				e.direct ? tr("Direct encrypted") : tr("Via original hub"),
				qs(dcpp::Util::getTimeString(e.created, "%Y-%m-%d %H:%M")), qs(e.text) };
			for(int column = 0; column < cells.size(); ++column) {
				list->setItem(row, column, new QTableWidgetItem(cells[column]));
			}
			Row entry;
			entry.id = e.id;
			entry.state = e.state;
			entry.expires = e.expires;
			entry.text = qs(e.text);
			entries.push_back(entry);
			if(e.id == id) {
				selectedRow = row;
			}
		}
		if(selectedRow >= 0) {
			list->selectRow(selectedRow);
		}
		refreshing = false;
		selectionChanged();
	} catch(const std::exception& e) {
		refreshing = false;
		statusLabel->setText(tr("Outbox unavailable: %1").arg(qs(e.what())));
	}
}

void MessageOutboxDialog::selectionChanged() {
	const auto id = selectedId();
	const Row* row = nullptr;
	for(const auto& entry: entries) {
		if(entry.id == id && id != 0) {
			row = &entry;
		}
	}
	removeButton->setEnabled(row && row->state != MessageOutbox::SENDING);
	retryButton->setEnabled(row && (row->state == MessageOutbox::UNCERTAIN || row->state == MessageOutbox::EXPIRED));
	previewBox->setPlainText(row ? row->text : QString());
}

void MessageOutboxDialog::act(bool retryMessage) {
	const auto id = selectedId();
	if(!id) {
		return;
	}
	if(retryMessage) {
		const bool yes = retryAnswer ? retryAnswer() : QMessageBox::question(this, tr("Retry message"),
			tr("The recipient may already have received this message. Retrying can send a duplicate. Retry?"),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
		if(!yes) {
			return;
		}
	}
	try {
		auto& store = MessageOutboxManager::getInstance()->getStore();
		const bool changed = retryMessage ? store.retry(id, time(nullptr)) : store.erase(id);
		if(!changed) {
			QMessageBox::information(this, tr("Message outbox"), tr("The message state changed. A message already being sent cannot be canceled."));
		}
		refresh();
	} catch(const std::exception& e) {
		QMessageBox::critical(this, tr("Message outbox"), qs(e.what()));
	}
}

int MessageOutboxDialog::rows() const {
	return list->rowCount();
}

QString MessageOutboxDialog::cell(int row, int column) const {
	const auto* item = list->item(row, column);
	return item ? item->text() : QString();
}

QString MessageOutboxDialog::status() const {
	return statusLabel->text();
}

QString MessageOutboxDialog::preview() const {
	return previewBox->toPlainText();
}

void MessageOutboxDialog::select(qint64 id) {
	for(int row = 0; row < entries.size(); ++row) {
		if(entries[row].id == id) {
			list->selectRow(row);
			return;
		}
	}
	list->clearSelection();
}

bool MessageOutboxDialog::canRemove() const {
	return removeButton->isEnabled();
}

bool MessageOutboxDialog::canRetry() const {
	return retryButton->isEnabled();
}

} // namespace nox
