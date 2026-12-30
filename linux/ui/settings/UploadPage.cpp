/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "UploadPage.h"

#include "Dialogs.h"
#include "HashProgressDialog.h"

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/util/Util.h>

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

namespace {

const int realPathRole = Qt::UserRole;
const int virtualPathRole = Qt::UserRole + 1;

QString qs(const std::string& text) {
	return QString::fromStdString(text);
}

}

UploadPage::UploadPage(QWidget* parent) :
SettingsPage(parent, "IDH_UPLOADPAGE"),
directories(nullptr),
total(nullptr),
rename(nullptr),
remove(nullptr),
scanTimer(new QTimer(this)),
updatingChecks(false)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);

	{
		auto group = addGroup(tr("Shared directories"), "IDH_SETTINGS_UPLOAD_DIRECTORIES");
		grid->addWidget(group, 0, 0);

		auto cur = vbox(group);
		cur->setSpacing(6);

		// Checked folders make the default share.
		directories = new Table({ tr("Virtual name"), tr("Directory"), tr("Size") }, this);
		directories->setAccessibleName(tr("Shared directories"));
		directories->setColumnWidth(0, 100);
		directories->setColumnWidth(1, 100);
		directories->header()->setSectionResizeMode(1, QHeaderView::Stretch);
		directories->header()->setStretchLastSection(false);
		directories->installEventFilter(this);
		cur->addWidget(directories, 1);

		{
			auto row = hbox();
			row->addWidget(makeLabel(tr("Total size:")));
			total = makeLabel(qs(Util::formatBytes(ShareManager::getInstance()->getShareSize())));
			row->addWidget(total);
			row->addStretch(1);

			auto add = makeButton(tr("&Add folder"), nullptr, this);
			connect(add, &QPushButton::clicked, this, [this] { handleAddClicked(); });
			row->addWidget(add);

			rename = makeButton(tr("Re&name"), nullptr, this);
			connect(rename, &QPushButton::clicked, this, [this] { handleRenameClicked(); });
			row->addWidget(rename);

			remove = makeButton(tr("&Remove"), nullptr, this);
			connect(remove, &QPushButton::clicked, this, [this] { handleRemoveClicked(); });
			row->addWidget(remove);
			cur->addLayout(row);
		}

		cur->addWidget(makeLabel(tr("Checked folders are shared on hubs that have no share profile"), "IDH_SETTINGS_UPLOAD_DEFAULT_SHARE"));
		cur->addWidget(makeLabel(tr("Note; Files appear in the share only after they've been hashed!")));
	}

	{
		auto cur = gridOf();
		cur->setColumnStretch(0, 1);
		grid->addLayout(cur, 1, 0);

		cur->addWidget(makeLabel(tr("Upload slots"), "IDH_SETTINGS_UPLOAD_SLOTS"), 0, 0, Qt::AlignRight | Qt::AlignVCenter);
		auto spin = makeSpinBox(1, 32767, this);
		items.push_back({ spin, SettingsManager::SLOTS_PRIMARY, IntSpin });
		setHelp(spin, "IDH_SETTINGS_UPLOAD_SLOTS");
		spin->setAccessibleName(tr("Upload slots"));
		cur->addWidget(spin, 0, 1);

		cur->addWidget(makeLabel(tr("Automatically open an extra slot if speed is below (0 = disable)"), "IDH_SETTINGS_UPLOAD_MIN_UPLOAD_SPEED"), 1, 0, Qt::AlignRight | Qt::AlignVCenter);
		spin = makeSpinBox(0, 32767, this);
		items.push_back({ spin, SettingsManager::MIN_UPLOAD_SPEED, IntSpin });
		setHelp(spin, "IDH_SETTINGS_UPLOAD_MIN_UPLOAD_SPEED");
		spin->setAccessibleName(tr("Automatically open an extra slot if speed is below (0 = disable)"));
		cur->addWidget(spin, 1, 1);
		cur->addWidget(makeLabel(tr("KiB/s"), "IDH_SETTINGS_UPLOAD_MIN_UPLOAD_SPEED"), 1, 2);

		cur->addWidget(makeLabel(tr("Max extra upload slots"), "IDH_SETTINGS_MAX_EXTRA_UPLOAD_SLOTS"), 2, 0, Qt::AlignRight | Qt::AlignVCenter);
		spin = makeSpinBox(1, 32767, this);
		items.push_back({ spin, SettingsManager::MAX_EXTRA_SLOTS, IntSpin });
		setHelp(spin, "IDH_SETTINGS_MAX_EXTRA_UPLOAD_SLOTS");
		spin->setAccessibleName(tr("Max extra upload slots"));
		cur->addWidget(spin, 2, 1);
	}

	read(items);

	fillList();
	watchScans();

	handleSelectionChanged();

	connect(directories, &QTreeWidget::itemDoubleClicked, this, [this] { handleDoubleClick(); });
	connect(directories, &QTreeWidget::itemSelectionChanged, this, [this] { handleSelectionChanged(); });
	connect(directories, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int column) {
		if(column == 0) {
			handleItemChanged(item);
		}
	});
	connect(directories, &Table::pathsDropped, this, [this](const QStringList& paths) {
		for(const auto& path : paths) {
			if(QFileInfo(path).isDir()) {
				askAndAdd(path);
			}
		}
	});

	scanTimer->setInterval(1000);
	connect(scanTimer, &QTimer::timeout, this, [this] {
		refreshSizes();
		if(!ShareManager::getInstance()->hasPendingDirectories()) {
			scanTimer->stop();
		}
	});
}

void UploadPage::write() {
	SettingsPage::write(items);

	if(SETTING(SLOTS) < 1) {
		SettingsManager::getInstance()->set(SettingsManager::SLOTS, 1);
	}
}

bool UploadPage::eventFilter(QObject* watched, QEvent* event) {
	if(watched == directories && event->type() == QEvent::KeyPress) {
		switch(static_cast<QKeyEvent*>(event)->key()) {
		case Qt::Key_Insert:
			handleAddClicked();
			return true;
		case Qt::Key_Delete:
			handleRemoveClicked();
			return true;
		default:
			break;
		}
	}
	return SettingsPage::eventFilter(watched, event);
}

void UploadPage::handleDoubleClick() {
	if(directories->hasSelection()) {
		handleRenameClicked();
	} else {
		handleAddClicked();
	}
}

void UploadPage::handleSelectionChanged() {
	const bool enable = directories->hasSelection();
	rename->setEnabled(enable);
	remove->setEnabled(enable);
}

void UploadPage::handleItemChanged(QTreeWidgetItem* item) {
	// only a check box the user clicked
	if(updatingChecks) {
		return;
	}

	const auto virtualPath = item->data(0, virtualPathRole).toString().toStdString();
	const bool share = item->checkState(0) == Qt::Checked;
	const auto changed = ShareManager::getInstance()->setDefaultShare(virtualPath, share);
	// The folders of the virtual name change together.
	refreshDefaultShare();
	if(changed.empty()) {
		return;
	}

	if(!share) {
		// Uploads that started from the folders stop on the hubs that no longer share them.
		ConnectionManager::getInstance()->disconnectUploads([](const std::string& hubUrl) {
			return !ShareManager::getInstance()->hasCustomShare(hubUrl);
		});
	}
	ClientManager::getInstance()->infoUpdated();
}

void UploadPage::handleAddClicked() {
	auto start = qs(SETTING(LAST_SHARED_FOLDER));
	if(start.isEmpty()) {
		start = QDir::homePath();
	}
	const auto target = QFileDialog::getExistingDirectory(this, QString(), start);
	if(!target.isEmpty()) {
		askAndAdd(target);
		// the files that were added are indexed before they are shared
		HashProgressDialog(this, true).exec();
	}
}

void UploadPage::handleRenameClicked() {
	bool setDirty = false;

	for(auto item : directories->selectedRows()) {
		const auto realPath = item->data(0, realPathRole).toString().toStdString();
		const auto vName = item->data(0, virtualPathRole).toString();
		try {
			ParamDialog dialog(this, tr("Virtual name"), tr("Name under which the others see the directory"), vName);
			if(dialog.exec() == QDialog::Accepted) {
				const auto line = dialog.value();
				if(vName.compare(line, Qt::CaseInsensitive) != 0) {
					auto sm = ShareManager::getInstance();
					const auto folders = getVirtualFolders(sm->validateVirtual(line.toStdString()), realPath);
					const auto hubs = FavoriteManager::getInstance()->getShareProfilesWith(folders);
					const auto groups = FavoriteManager::getInstance()->getGroupShareProfilesWith(folders);
					sm->renameDirectory(realPath, line.toStdString());
					offerProfileShare(line.toStdString(), realPath, hubs, groups);
					item->setText(0, line);
					item->setData(0, virtualPathRole, line);
					item->setText(2, sizeText(realPath));
					// Joining a virtual name can take it, or the folder, out of the default share.
					refreshDefaultShare();
					watchScans();

					setDirty = true;
				} else {
					QMessageBox::information(this, tr("NoxDC++"), tr("New virtual name matches old name, skipping..."));
				}
			}
		} catch(const ShareException& e) {
			QMessageBox::critical(this, tr("NoxDC++"), qs(e.getError()));
		}
	}

	if(setDirty) {
		ShareManager::getInstance()->setDirty();
	}
}

void UploadPage::handleRemoveClicked() {
	for(auto item : directories->selectedRows()) {
		ShareManager::getInstance()->removeDirectory(item->data(0, realPathRole).toString().toStdString());
		delete item;
		refreshTotalSize();
	}
	// Folders merged under the same virtual name are rescanned in the background.
	refreshSizes();
	watchScans();
}

void UploadPage::addRow(const std::string& virtualPath, const std::string& realPath) {
	updatingChecks = true;
	auto item = directories->addRow({ qs(virtualPath), qs(realPath), sizeText(realPath) });
	item->setData(0, realPathRole, qs(realPath));
	item->setData(0, virtualPathRole, qs(virtualPath));
	item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
	item->setCheckState(0, ShareManager::getInstance()->isDefaultShare(realPath) ? Qt::Checked : Qt::Unchecked);
	item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
	updatingChecks = false;
}

void UploadPage::fillList() {
	for(auto& i : ShareManager::getInstance()->getDirectories()) {
		addRow(i.first, i.second);
	}
}

void UploadPage::refreshTotalSize() {
	total->setText(qs(Util::formatBytes(ShareManager::getInstance()->getShareSize())));
}

void UploadPage::refreshDefaultShare() {
	updatingChecks = true;
	for(int i = 0, n = directories->topLevelItemCount(); i < n; ++i) {
		auto item = directories->topLevelItem(i);
		const bool share = ShareManager::getInstance()->isDefaultShare(item->data(0, realPathRole).toString().toStdString());
		if((item->checkState(0) == Qt::Checked) != share) {
			item->setCheckState(0, share ? Qt::Checked : Qt::Unchecked);
		}
	}
	updatingChecks = false;
}

QString UploadPage::sizeText(const std::string& realPath) const {
	auto sm = ShareManager::getInstance();
	return sm->isDirectoryPending(realPath) ? tr("Scanning...") : qs(Util::formatBytes(sm->getShareSize(realPath)));
}

void UploadPage::refreshSizes() {
	for(int i = 0, n = directories->topLevelItemCount(); i < n; ++i) {
		auto item = directories->topLevelItem(i);
		item->setText(2, sizeText(item->data(0, realPathRole).toString().toStdString()));
	}
	refreshTotalSize();
}

void UploadPage::watchScans() {
	// Added folders are scanned in the background; show their sizes once they're known.
	if(ShareManager::getInstance()->hasPendingDirectories()) {
		scanTimer->start();
	}
}

std::vector<std::string> UploadPage::getVirtualFolders(const std::string& virtualName, const std::string& except) const {
	std::vector<std::string> folders;
	for(const auto& share : ShareManager::getInstance()->getDirectories()) {
		if(Util::stricmp(share.first, virtualName) == 0 && Util::stricmp(share.second, except) != 0) {
			folders.push_back(share.second);
		}
	}
	return folders;
}

void UploadPage::offerProfileShare(const std::string& virtualName, const std::string& realPath,
	const std::vector<FavoriteHubEntry*>& hubs, const std::vector<std::string>& groups)
{
	if(hubs.empty() && groups.empty()) {
		return;
	}
	QStringList names;
	for(const auto hub : hubs) {
		names << qs(hub->getName().empty() ? hub->getServer() : hub->getName());
	}
	for(const auto& group : groups) {
		names << tr("Favorite hub group: %1").arg(qs(group));
	}
	const auto name = qs(virtualName);
	if(QMessageBox::question(this, tr("NoxDC++"),
		tr("These favorite hubs and groups share \"%1\" with their own share profile:\n\n%2\n\n"
			"Share the folder you added to \"%1\" on them as well? If not, they no longer see \"%1\" until the "
			"folder is added to their share profile (Favorite hubs > Properties, or Manage groups).").arg(name, names.join(QLatin1Char('\n')))) != QMessageBox::Yes)
	{
		return;
	}
	for(const auto hub : hubs) {
		FavoriteManager::getInstance()->addShareDirectory(hub, realPath);
	}
	for(const auto& group : groups) {
		FavoriteManager::getInstance()->addGroupShareDirectory(group, realPath);
	}
	ClientManager::getInstance()->infoUpdated();
}

void UploadPage::askAndAdd(QString path) {
	if(!path.endsWith(QLatin1Char('/'))) {
		path += QLatin1Char('/');
	}
	auto sm = ShareManager::getInstance();
	try {
		QString suggestion = qs(sm->validateVirtual(QDir(path).dirName().toStdString()));
		while(true) {
			ParamDialog dialog(this, tr("Virtual name"), tr("Name under which the others see the directory"), suggestion);
			if(dialog.exec() == QDialog::Accepted) {
				const auto line = dialog.value();
				if(sm->hasVirtual(sm->validateVirtual(line.toStdString()))) {
					if(QMessageBox::question(this, tr("NoxDC++"),
						tr("A virtual directory named %1 already exists, do you wish to merge the contents?").arg(line)) != QMessageBox::Yes)
					{
						suggestion = line;
						continue;
					}
				}
				addDirectory(path, line);
			}
			break;
		}
		SettingsManager::getInstance()->set(SettingsManager::LAST_SHARED_FOLDER, path.toStdString());
	} catch(const ShareException& e) {
		QMessageBox::critical(this, tr("NoxDC++"), qs(e.getError()));
	}
}

void UploadPage::addDirectory(const QString& path, const QString& virtualName) {
	auto sm = ShareManager::getInstance();
	const auto aPath = path.toStdString();
	const auto aLine = virtualName.toStdString();
	const auto folders = getVirtualFolders(sm->validateVirtual(aLine), aPath);
	const auto hubs = FavoriteManager::getInstance()->getShareProfilesWith(folders);
	const auto groups = FavoriteManager::getInstance()->getGroupShareProfilesWith(folders);
	sm->addDirectory(aPath, aLine);
	addRow(aLine, aPath);
	refreshTotalSize();
	watchScans();
	offerProfileShare(aLine, aPath, hubs, groups);
}

}
