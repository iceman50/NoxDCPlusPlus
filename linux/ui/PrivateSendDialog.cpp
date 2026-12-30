/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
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
#include "PrivateSendDialog.h"

#include "Convert.h"
#include "PrivateSendSource.h"
#include "settings/Dialogs.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/private/DirectTransferManager.h>
#include <dcpp/transfer/private/PrivateTransferStorage.h>
#include <dcpp/user/CID.h>
#include <dcpp/user/User.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::DirectTransferManager;
using State = DirectTransferManager::State;

namespace {

PrivateSendDialog::Prompts& prompts() {
	static PrivateSendDialog::Prompts value;
	return value;
}

DirectTransferManager* manager() {
	return DirectTransferManager::available() ? DirectTransferManager::getInstance() : nullptr;
}

QString sizeText(uint64_t bytes) {
	return qs(dcpp::Util::formatBytes(static_cast<int64_t>(bytes)));
}

} // namespace

/** What the dialog holds of the core's types (the header of a Qt class does not include them). */
struct PrivateSendDialog::Data {
	dcpp::HintedUser peer;
	std::string initialSelection;
	std::vector<privatesend::View> rows;
	QString actionError;
	bool refreshing = false;
};

PrivateSendDialog::PrivateSendDialog(QWidget* parent, const QString& cid, const QString& hub, const QString& transfer) :
	QDialog(parent), data(new Data)
{
	data->peer = privatesend::peerOf(cid, hub);
	data->initialSelection = ss(transfer);
	const auto nicks = qs(dcpp::Util::toString(dcpp::ClientManager::getInstance()->getNicks(dcpp::CID(ss(cid)))));
	setObjectName(QStringLiteral("PrivateSendDialog"));
	setWindowTitle(tr("Private Send - %1").arg(nicks));
	resize(680, 520);

	auto* layout = new QVBoxLayout(this);
	auto* settings = dcpp::SettingsManager::getInstance();
	note = new QLabel(settings->get(dcpp::SettingsManager::PFT_REQUIRE_VERIFICATION)
		? tr("Add this contact to verify their certificate using this secure hub and remember it for future transfers.")
		: tr("Testing mode: contact verification is disabled.\nConnections are encrypted; contact identity is not verified."), this);
	note->setWordWrap(true);
	layout->addWidget(note);

	{
		auto* controls = new QHBoxLayout;
		send = new QPushButton(tr("&Send file..."), this);
		addContact = new QPushButton(tr("&Add contact"), this);
		details = new QPushButton(tr("&Details >>"), this);
		controls->addWidget(send);
		controls->addWidget(addContact);
		controls->addStretch(1);
		controls->addWidget(details);
		layout->addLayout(controls);
	}

	readiness = new QLabel(this);
	readiness->setTextFormat(Qt::PlainText);
	readiness->setWordWrap(true);
	readiness->setMinimumHeight(40);
	readiness->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	layout->addWidget(readiness);

	pages = new QStackedWidget(this);
	list = new QTreeWidget(pages);
	list->setAccessibleName(tr("Private transfers"));
	list->setColumnCount(3);
	list->setHeaderLabels({ tr("File"), tr("Status"), tr("Progress") });
	list->setRootIsDecorated(false);
	list->setUniformRowHeights(true);
	list->setSelectionMode(QAbstractItemView::SingleSelection);
	list->setSelectionBehavior(QAbstractItemView::SelectRows);
	list->header()->resizeSection(0, 230);
	list->header()->resizeSection(1, 230);
	list->header()->resizeSection(2, 180);
	empty = new QLabel(tr("No private transfers. Choose Send file... to get started."), pages);
	empty->setAlignment(Qt::AlignCenter);
	empty->setWordWrap(true);
	pages->addWidget(list);
	pages->addWidget(empty);
	pages->setMinimumHeight(210);
	layout->addWidget(pages, 1);

	detailsBox = new QWidget(this);
	{
		auto* inner = new QVBoxLayout(detailsBox);
		inner->setContentsMargins(0, 0, 0, 0);
		statistics = new QLabel(detailsBox);
		statistics->setTextFormat(Qt::PlainText);
		statistics->setMinimumHeight(60);
		statistics->setAlignment(Qt::AlignTop | Qt::AlignLeft);
		inner->addWidget(statistics);
		identity = new QLineEdit(detailsBox);
		identity->setAccessibleName(tr("Your CID"));
		identity->setReadOnly(true);
		identity->setText(tr("Your CID: %1").arg(qs(dcpp::ClientManager::getInstance()->getMyCID().toBase32())));
		inner->addWidget(identity);
		fingerprint = new QLineEdit(detailsBox);
		fingerprint->setAccessibleName(tr("Your SHA-256"));
		fingerprint->setReadOnly(true);
		fingerprint->setText(tr("Your SHA-256: %1").arg(manager() ? qs(manager()->ownFingerprint()) : QString()));
		inner->addWidget(fingerprint);
		auto* contact = new QHBoxLayout;
		compare = new QPushButton(tr("&Compare fingerprint..."), detailsBox);
		forget = new QPushButton(tr("&Forget contact..."), detailsBox);
		contact->addWidget(compare);
		contact->addWidget(forget);
		contact->addStretch(1);
		inner->addLayout(contact);
	}
	detailsBox->hide();
	layout->addWidget(detailsBox);

	{
		auto* actions = new QHBoxLayout;
		primary = new QPushButton(tr("&Accept..."), this);
		secondary = new QPushButton(tr("&Decline"), this);
		clear = new QPushButton(tr("C&lear list"), this);
		clear->setToolTip(tr("Remove finished transfers from this list. Active and paused transfers and saved files are kept."));
		close = new QPushButton(tr("Close"), this);
		actions->addWidget(primary);
		actions->addWidget(secondary);
		actions->addStretch(1);
		actions->addWidget(clear);
		actions->addWidget(close);
		layout->addLayout(actions);
	}

	location = new QLabel(this);
	location->setTextFormat(Qt::PlainText);
	location->setWordWrap(true);
	layout->addWidget(location);

	connect(send, &QPushButton::clicked, this, [this] { act([this] { sendFile(); }); });
	connect(addContact, &QPushButton::clicked, this, [this] {
		act([this] {
			if(auto* core = manager()) {
				core->approvePeerFromHub(data->peer);
			}
		});
	});
	connect(details, &QPushButton::clicked, this, &PrivateSendDialog::toggleDetails);
	connect(compare, &QPushButton::clicked, this, [this] { act([this] { verifyContact(); }); });
	connect(forget, &QPushButton::clicked, this, [this] { act([this] { forgetContact(); }); });
	connect(primary, &QPushButton::clicked, this, [this] { act([this] { primaryAction(); }); });
	connect(secondary, &QPushButton::clicked, this, [this] { act([this] { secondaryAction(); }); });
	connect(clear, &QPushButton::clicked, this, [this] { act([this] { clearFinished(); }); });
	connect(close, &QPushButton::clicked, this, &QDialog::accept);
	connect(list, &QTreeWidget::itemSelectionChanged, this, [this] {
		if(!data->refreshing) {
			updateActions();
		}
	});

	refresh();
	timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &PrivateSendDialog::refresh);
	timer->start(1000);
}

PrivateSendDialog::~PrivateSendDialog() = default;

void PrivateSendDialog::setPrompts(Prompts value) {
	prompts() = std::move(value);
}

int PrivateSendDialog::rowCount() const {
	return static_cast<int>(data->rows.size());
}

QString PrivateSendDialog::rowId(int row) const {
	return row >= 0 && row < rowCount() ? qs(data->rows[static_cast<size_t>(row)].id) : QString();
}

void PrivateSendDialog::toggleDetails() {
	const bool show = detailsBox->isHidden();
	detailsBox->setVisible(show);
	details->setText(show ? tr("&Details <<") : tr("&Details >>"));
}

void PrivateSendDialog::say(const QString& text) {
	if(prompts().error) {
		prompts().error(this, text);
		return;
	}
	QMessageBox::critical(this, tr("Private Send"), text);
}

void PrivateSendDialog::act(const std::function<void ()>& action) {
	data->actionError.clear();
	try {
		action();
	} catch(const dcpp::Exception& e) {
		data->actionError = qs(e.getError());
	} catch(const std::exception& e) {
		data->actionError = QString::fromUtf8(e.what());
	} catch(...) {
		data->actionError = tr("Private Send could not complete the action.");
	}
	refresh();
	if(!data->actionError.isEmpty()) {
		say(data->actionError);
	}
}

void PrivateSendDialog::refresh() {
	data->refreshing = true;
	auto* core = manager();
	auto* settings = dcpp::SettingsManager::getInstance();

	QString message;
	bool ready = false;
	if(!core) {
		message = tr("Private Send is not available.");
	} else {
		try {
			core->checkSend(data->peer);
			ready = true;
			message = settings->get(dcpp::SettingsManager::PFT_REQUIRE_VERIFICATION)
				? tr("Contact verified. Choose Send file... to offer a file; the recipient must accept it.")
				: tr("Ready for testing. Choose Send file... to offer a file; the recipient must accept it.");
		} catch(const dcpp::Exception& e) {
			message = qs(e.getError());
		}
	}
	send->setEnabled(ready);
	const bool approved = core && core->isPeerApproved(data->peer);
	const auto contactText = approved ? tr("Contact added") : tr("&Add contact");
	if(addContact->text() != contactText) {
		addContact->setText(contactText);
	}
	addContact->setEnabled(core && !approved && settings->get(dcpp::SettingsManager::ENABLE_PRIVATE_SEND));
	if(!data->actionError.isEmpty()) {
		message = data->actionError;
	}
	if(readiness->text() != message) {
		readiness->setText(message);
	}

	// What was chosen stays chosen while the list is read again.
	std::string chosen;
	chosen.swap(data->initialSelection);
	const int selectedNow = list->indexOfTopLevelItem(list->currentItem());
	if(selectedNow >= 0 && static_cast<size_t>(selectedNow) < data->rows.size()) {
		chosen = data->rows[static_cast<size_t>(selectedNow)].id;
	}
	auto next = privatesend::snapshot(data->peer);
	const bool rebuild = data->rows.size() != next.size() ||
		!std::equal(data->rows.begin(), data->rows.end(), next.begin(), [](const auto& a, const auto& b) { return a.id == b.id; });
	data->rows = std::move(next);

	if(rebuild) {
		list->clear();
	}
	for(size_t i = 0; i < data->rows.size(); ++i) {
		const auto& row = data->rows[i];
		const QStringList cells = {
			qs(row.name),
			(row.incoming ? tr("Incoming: ") : tr("Outgoing: ")) + qs(row.status),
			row.state == State::Preparing ? QStringLiteral("-") : tr("%1% of %2").arg(row.percent, 0, 'f', 1).arg(sizeText(row.size))
		};
		QTreeWidgetItem* item = rebuild ? new QTreeWidgetItem(list) : list->topLevelItem(static_cast<int>(i));
		for(int column = 0; column < cells.size(); ++column) {
			if(item->text(column) != cells[column]) {
				item->setText(column, cells[column]);
			}
		}
		if(rebuild && row.id == chosen) {
			list->setCurrentItem(item);
		}
	}
	pages->setCurrentWidget(data->rows.empty() ? static_cast<QWidget*>(empty) : static_cast<QWidget*>(list));

	// With nothing chosen, an offer that waits for an answer is, else the first.
	if(list->currentItem() == nullptr && !data->rows.empty()) {
		const auto pending = std::find_if(data->rows.begin(), data->rows.end(), [](const auto& row) {
			return row.incoming && row.state == State::Offered;
		});
		list->setCurrentItem(list->topLevelItem(pending == data->rows.end() ? 0 : static_cast<int>(pending - data->rows.begin())));
	}
	data->refreshing = false;
	updateActions();
}

void PrivateSendDialog::updateActions() {
	const int index = list->indexOfTopLevelItem(list->currentItem());
	const auto* row = index >= 0 && static_cast<size_t>(index) < data->rows.size() ? &data->rows[static_cast<size_t>(index)] : nullptr;
	const bool offered = row && row->incoming && row->state == State::Offered && row->remainingSeconds;
	const bool pause = row && (row->state == State::Connecting || row->state == State::Sending || row->state == State::Receiving);
	const bool resume = row && row->canResume;
	const bool active = row && row->state < State::Completed;
	clear->setEnabled(std::any_of(data->rows.begin(), data->rows.end(), [](const auto& item) { return item.state >= State::Completed; }));

	const auto primaryText = offered ? tr("&Accept...") : resume ? tr("&Resume") : tr("&Pause");
	const auto secondaryText = offered ? tr("&Decline") : tr("&Cancel transfer");
	const bool primaryVisible = offered || pause || resume;
	primary->setText(primaryText);
	primary->setVisible(primaryVisible);
	primary->setEnabled(primaryVisible);
	secondary->setText(secondaryText);
	secondary->setVisible(active);
	secondary->setEnabled(active);

	QString text = tr("Select a transfer to see its details.");
	if(row) {
		text = tr("%1: %2 / %3\nSpeed: %4/s   Expires in: %5\n%6").arg(
			row->incoming ? tr("Incoming") : tr("Outgoing"), sizeText(row->bytes), sizeText(row->size),
			qs(dcpp::Util::formatBytes(static_cast<int64_t>(row->bytesPerSecond))),
			row->state < State::Completed ? tr("%1 s").arg(row->remainingSeconds) : QStringLiteral("-"),
			row->state == State::Paused && !row->incoming ? tr("Waiting for the recipient to resume.") : qs(row->status));
	}
	if(statistics->text() != text) {
		statistics->setText(text);
	}
	const auto where = row && row->incoming && !row->destinationPath.empty()
		? tr("Save to: %1").arg(qs(row->destinationPath))
		: tr("Default download folder: %1").arg(qs(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::DOWNLOAD_DIRECTORY)));
	if(location->text() != where) {
		location->setText(where);
	}
}

void PrivateSendDialog::primaryAction() {
	const int index = list->indexOfTopLevelItem(list->currentItem());
	if(index < 0 || static_cast<size_t>(index) >= data->rows.size()) {
		throw dcpp::Exception("Select a private transfer first");
	}
	const auto row = data->rows[static_cast<size_t>(index)];
	auto* core = manager();
	if(!core) {
		return;
	}
	if(row.incoming && row.state == State::Offered) {
		const auto suggested = qs(dcpp::pft::defaultDownloadPath(row.name));
		const auto title = tr("Accept private file (%1) - Save As").arg(sizeText(row.size));
		const auto target = prompts().saveAs ? prompts().saveAs(this, title, suggested) : QFileDialog::getSaveFileName(this, title, suggested);
		if(!target.isEmpty()) {
			core->accept(row.id, ss(target));
		}
	} else if(row.incoming && row.state == State::Paused) {
		core->resume(row.id);
	} else {
		core->pause(row.id);
	}
}

void PrivateSendDialog::secondaryAction() {
	const int index = list->indexOfTopLevelItem(list->currentItem());
	if(index < 0 || static_cast<size_t>(index) >= data->rows.size()) {
		throw dcpp::Exception("Select a private transfer first");
	}
	const auto row = data->rows[static_cast<size_t>(index)];
	auto* core = manager();
	if(!core) {
		return;
	}
	if(row.incoming && row.state == State::Offered) {
		core->decline(row.id);
	} else {
		core->cancel(row.id);
	}
}

void PrivateSendDialog::sendFile() {
	auto* core = manager();
	if(!core) {
		return;
	}
	core->checkSend(data->peer);
	const auto path = prompts().chooseFile ? prompts().chooseFile(this) : QFileDialog::getOpenFileName(this, tr("Choose a file to send privately"));
	if(path.isEmpty()) {
		return;
	}
	const auto id = core->offer(data->peer, ss(path));
	refresh();
	for(size_t i = 0; i < data->rows.size(); ++i) {
		if(data->rows[i].id == id) {
			list->setCurrentItem(list->topLevelItem(static_cast<int>(i)));
			list->scrollToItem(list->currentItem());
			break;
		}
	}
}

void PrivateSendDialog::verifyContact() {
	auto* core = manager();
	if(!core) {
		return;
	}
	// Asks the live channel first: without one there is nothing to compare.
	core->peerFingerprint(data->peer);

	QStringList values;
	if(prompts().verify) {
		values = prompts().verify(this);
	} else {
		ParamDialog dialog(this, tr("Verify Private Send contact"));
		dialog.addTextBox(tr("Paste peer CID received through an independent trusted channel"), QString());
		dialog.addTextBox(tr("Paste SHA-256 received through an independent trusted channel"), QString());
		if(dialog.exec() == QDialog::Accepted) {
			values = dialog.values();
		}
	}
	if(values.size() < 2) {
		return;
	}
	if(ss(values[0]) != data->peer.user->getCID().toBase32()) {
		throw dcpp::Exception("The independently verified CID does not match this contact");
	}
	core->approvePeer(data->peer, ss(values[1]));
}

void PrivateSendDialog::forgetContact() {
	auto* core = manager();
	if(!core) {
		return;
	}
	const auto title = tr("Forget contact");
	const auto text = tr("Forget this contact and cancel their private transfers?");
	const bool yes = prompts().confirm ? prompts().confirm(this, title, text)
		: QMessageBox::question(this, title, text, QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes;
	if(yes) {
		core->forgetPeer(data->peer);
	}
}

void PrivateSendDialog::clearFinished() {
	if(auto* core = manager()) {
		core->clearFinished(data->peer);
	}
}

} // namespace nox
