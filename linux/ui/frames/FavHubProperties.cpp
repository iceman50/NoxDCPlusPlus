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

#include "FavHubProperties.h"

#include "Convert.h"
#include "Encodings.h"
#include "FormArea.h"
#include "ShareProfileBox.h"
#include "settings/HelpViewer.h"
#include "settings/SettingsPage.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/core/version.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace {

void fillTribool(QComboBox* box) {
	box->addItems({ QObject::tr("Default"), QObject::tr("Yes"), QObject::tr("No") });
}

QLineEdit* makeBox(QWidget* parent, const QString& text, bool noSpaces = false, bool password = false) {
	auto* box = new QLineEdit(text, parent);
	// (a long text is read from its start)
	box->setCursorPosition(0);
	if(password) {
		box->setEchoMode(QLineEdit::Password);
	}
	if(noSpaces) {
		preventSpaces(box);
	}
	return box;
}

/** The "Identification" group, for the hub (with a password) or a group of hubs (without). */
QGroupBox* identificationBox(QWidget* parent, HubSettingsFields& fields, QLineEdit** password) {
	auto* box = new GroupBox(QObject::tr("Identification (leave blank for defaults)"), parent);
	auto* form = new QFormLayout(box);
	fields.nick = makeBox(box, QString(), true);
	form->addRow(QObject::tr("Nick"), fields.nick);
	if(password) {
		*password = makeBox(box, QString(), true, true);
		form->addRow(QObject::tr("Password"), *password);
	}
	fields.description = makeBox(box, QString());
	form->addRow(QObject::tr("Description"), fields.description);
	fields.email = makeBox(box, QString());
	form->addRow(QObject::tr("Email"), fields.email);
	fields.userIp = makeBox(box, QString(), true);
	form->addRow(QObject::tr("IPv4"), fields.userIp);
	fields.userIp6 = makeBox(box, QString(), true);
	form->addRow(QObject::tr("IPv6"), fields.userIp6);
	setHelp(fields.nick, "IDH_FAVORITE_HUB_NICK");
	setHelp(fields.description, "IDH_FAVORITE_HUB_USER_DESC");
	setHelp(fields.email, "IDH_FAVORITE_HUB_EMAIL");
	setHelp(fields.userIp, "IDH_FAVORITE_HUB_USER_IP");
	setHelp(fields.userIp6, "IDH_FAVORITE_HUB_USER_IP6");
	if(password) {
		setHelp(*password, "IDH_FAVORITE_HUB_PASSWORD");
	}
	return box;
}

/** The four settings a hub can leave to the default. `userIconSize` is added for a hub. */
QWidget* defaultsBox(QWidget* parent, HubSettingsFields& fields, QComboBox** userIconSize) {
	auto* box = new QWidget(parent);
	auto* form = new QFormLayout(box);
	form->setContentsMargins(0, 0, 0, 0);
	fields.showJoins = new QComboBox(box);
	fields.favShowJoins = new QComboBox(box);
	fields.logMainChat = new QComboBox(box);
	fields.allowPrivatePeers = new QComboBox(box);
	for(auto* combo : { fields.showJoins, fields.favShowJoins, fields.logMainChat, fields.allowPrivatePeers }) {
		fillTribool(combo);
	}
	setHelp(fields.allowPrivatePeers, "IDH_FAVORITE_HUB_ALLOW_PRIVATE_PEERS");
	form->addRow(QObject::tr("Show joins / parts in chat by default"), fields.showJoins);
	form->addRow(QObject::tr("Only show joins / parts for favorite users"), fields.favShowJoins);
	form->addRow(QObject::tr("Log main chat"), fields.logMainChat);
	form->addRow(QObject::tr("Allow peers at private LAN addresses"), fields.allowPrivatePeers);
	if(userIconSize) {
		*userIconSize = new QComboBox(box);
		(*userIconSize)->addItem(QObject::tr("Default"));
		for(const int size : dcpp::HubSettings::userIconSizes) {
			(*userIconSize)->addItem(QObject::tr("%1 px").arg(size));
		}
		form->addRow(QObject::tr("User icon size"), *userIconSize);
	}
	return box;
}

} // namespace

void HubSettingsFields::read(const dcpp::HubSettings& settings) {
	nick->setText(qs(settings.get(dcpp::HubSettings::Nick)));
	description->setText(qs(settings.get(dcpp::HubSettings::Description)));
	email->setText(qs(settings.get(dcpp::HubSettings::Email)));
	userIp->setText(qs(settings.get(dcpp::HubSettings::UserIp)));
	userIp6->setText(qs(settings.get(dcpp::HubSettings::UserIp6)));
	showJoins->setCurrentIndex(toInt(settings.get(dcpp::HubSettings::ShowJoins)));
	favShowJoins->setCurrentIndex(toInt(settings.get(dcpp::HubSettings::FavShowJoins)));
	logMainChat->setCurrentIndex(toInt(settings.get(dcpp::HubSettings::LogMainChat)));
	allowPrivatePeers->setCurrentIndex(toInt(settings.get(dcpp::HubSettings::AllowPrivatePeers)));
}

void HubSettingsFields::write(dcpp::HubSettings& settings) const {
	settings.get(dcpp::HubSettings::Nick) = ss(nick->text());
	settings.get(dcpp::HubSettings::Description) = ss(description->text());
	settings.get(dcpp::HubSettings::Email) = ss(email->text());
	settings.get(dcpp::HubSettings::UserIp) = ss(userIp->text());
	settings.get(dcpp::HubSettings::UserIp6) = ss(userIp6->text());
	settings.get(dcpp::HubSettings::ShowJoins) = to3bool(showJoins->currentIndex());
	settings.get(dcpp::HubSettings::FavShowJoins) = to3bool(favShowJoins->currentIndex());
	settings.get(dcpp::HubSettings::LogMainChat) = to3bool(logMainChat->currentIndex());
	settings.get(dcpp::HubSettings::AllowPrivatePeers) = to3bool(allowPrivatePeers->currentIndex());
}

// FavHubProperties

FavHubProperties::FavHubProperties(QWidget* parent, dcpp::FavoriteHubEntry* entry) : QDialog(parent), entry(entry) {
	setWindowTitle(tr("Favorite Hub Properties"));
	setSizeGripEnabled(true);
	// The form scrolls when the screen is too low for all of it; the buttons stay in sight below it.
	auto* page = new QWidget(this);
	auto* layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);

	const bool isAdcHub = dcpp::Util::isAdcUrl(entry->getServer()) || dcpp::Util::isAdcsUrl(entry->getServer());
	setObjectName(QStringLiteral("favHubProperties"));
	setHelp(this, "IDH_FAVORITE_HUB");
	{
		auto* box = new GroupBox(tr("Hub"), this);
		auto* form = new QFormLayout(box);
		name = makeBox(box, qs(entry->getName()));
		name->setObjectName(QStringLiteral("name"));
		setHelp(name, "IDH_FAVORITE_HUB_NAME");
		form->addRow(tr("Name"), name);
		tabText = makeBox(box, qs(entry->getTabText()));
		tabText->setPlaceholderText(tr("Leave blank to use the hub name"));
		form->addRow(tr("Tab text"), tabText);
		address = makeBox(box, qs(entry->getServer()), true);
		address->setObjectName(QStringLiteral("address"));
		setHelp(address, "IDH_FAVORITE_HUB_ADDRESS");
		form->addRow(tr("Address"), address);
		hubDescription = makeBox(box, qs(entry->getHubDescription()));
		setHelp(hubDescription, "IDH_FAVORITE_HUB_DESC");
		form->addRow(tr("Description"), hubDescription);
		if(!isAdcHub) {
			encoding = new QComboBox(box);
			setHelp(encoding, "IDH_FAVORITE_HUB_ENCODING");
			fillEncodings(encoding, tr("Default"), qs(entry->getEncoding()));
			form->addRow(tr("Encoding"), encoding);
		}
		layout->addWidget(box);
	}

	layout->addWidget(identificationBox(this, fields, &password));
	fields.nick->setObjectName(QStringLiteral("nick"));
	password->setObjectName(QStringLiteral("password"));
	password->setText(qs(entry->getPassword()));

	layout->addWidget(defaultsBox(this, fields, &userIconSize));
	fields.read(*entry);
	int selectedSize = 0;
	for(size_t i = 0; i < std::size(dcpp::HubSettings::userIconSizes); ++i) {
		if(entry->get(dcpp::HubSettings::UserIconSize) == dcpp::HubSettings::userIconSizes[i]) {
			selectedSize = static_cast<int>(i + 1);
		}
	}
	userIconSize->setCurrentIndex(selectedSize);

	{
		auto* box = new GroupBox(tr("Group"), this);
		auto* row = new QHBoxLayout(box);
		groups = new QComboBox(box);
		groups->setObjectName(QStringLiteral("groups"));
		limitWidth(groups, 16);
		setHelp(groups, "IDH_FAVORITE_HUB_GROUP");
		row->addWidget(groups, 1);
		auto* manage = new QPushButton(tr("Manage &groups"), box);
		setHelp(manage, "IDH_FAVORITE_HUBS_MANAGE_GROUPS");
		connect(manage, &QPushButton::clicked, this, &FavHubProperties::manageGroups);
		row->addWidget(manage);
		layout->addWidget(box);
	}

	shareProfile = new ShareProfileBox(this);
	setHelp(shareProfile, "IDH_FAVORITE_HUB_SHARE");
	shareProfile->setMinimumHeight(180);
	layout->addWidget(shareProfile, 1);

	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	auto* outer = new QVBoxLayout(this);
	outer->addWidget(new FormArea(page, this), 1);
	outer->addWidget(buttons);
	fitToScreen(this, 620);

	fillGroups();
	updateInheritedShare();
	shareProfile->setProfile(entry->hasShareProfile() ? std::optional<std::set<std::string>>(entry->getShareDirectories()) : std::nullopt);
	connect(groups, &QComboBox::currentIndexChanged, this, [this] { updateInheritedShare(); });
}

void FavHubProperties::done(int code) {
	if(code != QDialog::Accepted) {
		QDialog::done(code);
		return;
	}

	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto oldServer = entry->getServer();
	// The group can change the share as well as the hub's own profile.
	std::set<std::string> oldShareDirectories;
	const bool oldShareProfile = favorites->getEffectiveShareProfile(*entry, oldShareDirectories);

	const auto addressText = address->text();
	if(addressText.isEmpty()) {
		QMessageBox::warning(this, QStringLiteral(APPNAME), tr("Hub address cannot be empty"));
		return;
	}
	std::string customTabText = ss(tabText->text());
	dcpp::Util::trim(customTabText);
	const int iconSizeIndex = userIconSize->currentIndex();
	const auto profile = shareProfile->profile();

	// Everything is applied in one step under the favorites lock: network threads read the address and the share
	// profile for every search and upload.
	favorites->editFavorite(entry, [&](dcpp::FavoriteHubEntry& e) {
		e.setServer(ss(addressText));
		e.setName(ss(name->text()));
		e.setTabText(customTabText);
		e.setHubDescription(ss(hubDescription->text()));
		if(encoding) {
			e.setEncoding(ss(selectedEncoding(encoding)));
		}
		fields.write(e);
		e.setPassword(ss(password->text()));
		e.get(dcpp::HubSettings::UserIconSize) = iconSizeIndex > 0 && static_cast<size_t>(iconSizeIndex - 1) < std::size(dcpp::HubSettings::userIconSizes) ?
			dcpp::HubSettings::userIconSizes[iconSizeIndex - 1] : dcpp::HubSettings::getMinInt();
		e.setGroup(ss(groups->currentText()));
		if(profile) {
			e.setShareDirectories(*profile);
		} else {
			e.clearShareProfile();
		}
	});

	std::set<std::string> newShareDirectories;
	const bool newShareProfile = favorites->getEffectiveShareProfile(*entry, newShareDirectories);
	if(oldShareProfile != newShareProfile || oldShareDirectories != newShareDirectories ||
		dcpp::Util::stricmp(oldServer, entry->getServer()) != 0)
	{
		// Transfers that started under the previous profile stop; new requests use the new one.
		dcpp::ConnectionManager::getInstance()->disconnectUploads(oldServer);
		dcpp::ConnectionManager::getInstance()->disconnectUploads(entry->getServer());
	}
	dcpp::ClientManager::getInstance()->infoUpdated();
	QDialog::done(code);
}

void FavHubProperties::manageGroups() {
	FavHubGroupsDialog(this, entry).exec();
	groups->clear();
	fillGroups();
	updateInheritedShare();
}

void FavHubProperties::fillGroups() {
	const auto entryGroup = qs(entry->getGroup());
	QStringList names;
	for(const auto& group : dcpp::FavoriteManager::getInstance()->getFavHubGroups()) {
		names << qs(group.first);
	}
	names.sort(Qt::CaseInsensitive);
	groups->addItem(QString());
	groups->addItems(names);
	const int index = groups->findText(entryGroup);
	groups->setCurrentIndex(index > 0 ? index : 0);
}

void FavHubProperties::updateInheritedShare() {
	const auto group = ss(groups->currentText());
	const auto& favHubGroups = dcpp::FavoriteManager::getInstance()->getFavHubGroups();
	const auto i = group.empty() ? favHubGroups.end() : favHubGroups.find(group);
	if(i != favHubGroups.end() && i->second.hasShareProfile()) {
		shareProfile->setInherited(tr("Use the share profile of the group \"%1\"").arg(qs(group)), i->second.getShareDirectories());
	} else {
		shareProfile->setInherited(tr("Use the default share on this hub"), std::nullopt);
	}
}

// FavHubGroupsDialog

FavHubGroupsDialog::FavHubGroupsDialog(QWidget* parent, dcpp::FavoriteHubEntry* parentEntry) : QDialog(parent), parentEntry(parentEntry) {
	setWindowTitle(tr("Favorite hub groups"));
	setSizeGripEnabled(true);
	auto* layout = new QVBoxLayout(this);

	setObjectName(QStringLiteral("favHubGroups"));
	setHelp(this, "IDH_FAV_HUB_GROUPS");
	list = new QTreeWidget(this);
	list->setAccessibleName(tr("Groups"));
	list->setObjectName(QStringLiteral("list"));
	list->setHeaderLabels({ tr("Group name") });
	list->setRootIsDecorated(false);
	list->setSelectionMode(QAbstractItemView::ExtendedSelection);
	list->setSortingEnabled(true);
	list->sortByColumn(0, Qt::AscendingOrder);
	setHelp(list, "IDH_FAV_HUB_GROUPS_LIST");
	list->setMinimumHeight(120);
	layout->addWidget(list, 1);

	{
		auto* row = new QHBoxLayout();
		auto* addButton = new QPushButton(tr("&Add"), this);
		addButton->setObjectName(QStringLiteral("add"));
		setHelp(addButton, "IDH_FAV_HUB_GROUPS_ADD");
		updateButton = new QPushButton(tr("&Update"), this);
		updateButton->setObjectName(QStringLiteral("update"));
		setHelp(updateButton, "IDH_FAV_HUB_GROUPS_UPDATE");
		removeButton = new QPushButton(tr("&Remove"), this);
		removeButton->setObjectName(QStringLiteral("remove"));
		setHelp(removeButton, "IDH_FAV_HUB_GROUPS_REMOVE");
		row->addWidget(addButton);
		row->addWidget(updateButton);
		row->addWidget(removeButton);
		row->addStretch(1);
		layout->addLayout(row);
		connect(addButton, &QPushButton::clicked, this, &FavHubGroupsDialog::add);
		connect(updateButton, &QPushButton::clicked, this, &FavHubGroupsDialog::update);
		connect(removeButton, &QPushButton::clicked, this, &FavHubGroupsDialog::removeSelected);
	}

	{
		// (the properties scroll when the screen is too low for them)
		auto* form = new QWidget(this);
		auto* row = new QHBoxLayout(form);
		row->setContentsMargins(0, 0, 0, 0);
		auto* box = new GroupBox(tr("Group properties"), this);
		auto* inner = new QVBoxLayout(box);
		auto* nameRow = new QFormLayout();
		name = makeBox(box, QString());
		name->setObjectName(QStringLiteral("name"));
		setHelp(name, "IDH_FAV_HUB_GROUPS_NAME");
		nameRow->addRow(tr("Name"), name);
		inner->addLayout(nameRow);
		inner->addWidget(identificationBox(box, fields, nullptr));
		inner->addWidget(defaultsBox(box, fields, nullptr));
		row->addWidget(box, 1);
		// The hubs of the group that have no share profile of their own share this one.
		shareProfile = new ShareProfileBox(this);
		setHelp(shareProfile, "IDH_FAV_HUB_GROUPS_SHARE");
		shareProfile->setInherited(tr("Use the default share on the hubs of this group"), std::nullopt);
		row->addWidget(shareProfile, 1);
		layout->addWidget(new FormArea(form, this));
	}

	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
	layout->addWidget(buttons);

	auto* favorites = dcpp::FavoriteManager::getInstance();
	for(const auto* hub : favorites->getFavoriteHubs()) {
		initialProfiles[const_cast<dcpp::FavoriteHubEntry*>(hub)] = shareOf(*hub);
	}
	for(const auto& group : favorites->getFavHubGroups()) {
		groups[group.first] = group.second;
		addRow(qs(group.first), group.second);
	}
	connect(list, &QTreeWidget::itemSelectionChanged, this, &FavHubGroupsDialog::selectionChanged);
	selectionChanged();
	fitToScreen(this, 880);
}

std::optional<std::set<std::string>> FavHubGroupsDialog::shareOf(const dcpp::FavoriteHubEntry& entry) const {
	std::set<std::string> directories;
	if(dcpp::FavoriteManager::getInstance()->getEffectiveShareProfile(entry, directories)) {
		return directories;
	}
	return std::nullopt;
}

void FavHubGroupsDialog::addRow(const QString& groupName, const dcpp::FavHubGroupSettings&) {
	auto* item = new QTreeWidgetItem(list);
	item->setText(0, groupName);
}

void FavHubGroupsDialog::select(const QString& groupName) {
	list->clearSelection();
	for(int i = 0; i < list->topLevelItemCount(); ++i) {
		if(list->topLevelItem(i)->text(0) == groupName) {
			list->topLevelItem(i)->setSelected(true);
			list->setCurrentItem(list->topLevelItem(i));
			list->scrollToItem(list->topLevelItem(i));
		}
	}
}

void FavHubGroupsDialog::selectionChanged() {
	const auto selected = list->selectedItems();
	updateButton->setEnabled(selected.size() == 1);
	removeButton->setEnabled(!selected.isEmpty());

	QString text;
	dcpp::FavHubGroupSettings current;
	if(selected.size() == 1) {
		text = selected.front()->text(0);
		const auto found = groups.find(ss(text));
		if(found != groups.end()) {
			current = found->second;
		}
	}
	name->setText(text);
	fields.read(current);
	shareProfile->setProfile(current.hasShareProfile() ? std::optional<std::set<std::string>>(current.getShareDirectories()) : std::nullopt);
}

dcpp::FavHubGroupSettings FavHubGroupsDialog::settings() const {
	dcpp::FavHubGroupSettings result;
	fields.write(result);
	if(const auto profile = shareProfile->profile()) {
		result.setShareDirectories(*profile);
	}
	return result;
}

bool FavHubGroupsDialog::addable(const QString& groupName, const QTreeWidgetItem* ignore) {
	if(groupName.isEmpty()) {
		QMessageBox::warning(this, QStringLiteral(APPNAME), tr("You must enter a name"));
		return false;
	}
	for(int i = 0; i < list->topLevelItemCount(); ++i) {
		if(list->topLevelItem(i) == ignore) {
			continue;
		}
		if(list->topLevelItem(i)->text(0) == groupName) {
			QMessageBox::warning(this, QStringLiteral(APPNAME), tr("Another group with the name \"%1\" already exists").arg(groupName));
			return false;
		}
	}
	return true;
}

void FavHubGroupsDialog::add() {
	const auto groupName = name->text();
	if(!addable(groupName)) {
		return;
	}
	groups[ss(groupName)] = settings();
	addRow(groupName, groups[ss(groupName)]);
	select(groupName);
}

void FavHubGroupsDialog::update() {
	const auto selected = list->selectedItems();
	if(selected.size() != 1) {
		return;
	}
	const auto groupName = name->text();
	if(!addable(groupName, selected.front())) {
		return;
	}
	const auto oldName = ss(selected.front()->text(0));
	if(groupName != selected.front()->text(0)) {
		// The hubs of the group move along with its settings at once, so that they never share what the group's
		// share profile doesn't have.
		dcpp::FavoriteManager::getInstance()->renameFavHubGroup(oldName, ss(groupName));
	}
	groups.erase(oldName);
	groups[ss(groupName)] = settings();
	delete selected.front();
	addRow(groupName, groups[ss(groupName)]);
	select(groupName);
}

void FavHubGroupsDialog::removeSelected() {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	for(auto* item : list->selectedItems()) {
		const auto groupName = ss(item->text(0));
		const auto hubs = favorites->getFavoriteHubs(groupName);
		if(!hubs.empty()) {
			const bool removeChildren = QMessageBox::question(this, QStringLiteral(APPNAME),
				tr("The group \"%1\" contains %2 hubs; remove all of the hubs as well?\n\n"
				   "If you select 'Yes', all of these hubs are going to be deleted!\n\n"
				   "If you select 'No', these hubs will simply be moved to the main default group.")
					.arg(item->text(0)).arg(hubs.size())) == QMessageBox::Yes;
			for(auto* hub : hubs) {
				if(removeChildren && hub != parentEntry) {
					favorites->removeFavorite(hub);
				} else {
					favorites->editFavorite(hub, [](dcpp::FavoriteHubEntry& e) { e.setGroup(std::string()); });
				}
			}
		}
		groups.erase(groupName);
		delete item;
	}
}

void FavHubGroupsDialog::done(int code) {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	dcpp::FavHubGroups result;
	for(const auto& group : groups) {
		result[group.first] = group.second;
	}
	favorites->setFavHubGroups(result);
	favorites->save();

	// Transfers that started under the share a hub had stop; new requests use the new one.
	bool changed = false;
	for(auto* hub : favorites->getFavoriteHubs()) {
		const auto initial = initialProfiles.find(hub);
		if(initial == initialProfiles.end() || initial->second == shareOf(*hub)) {
			continue;
		}
		changed = true;
		dcpp::ConnectionManager::getInstance()->disconnectUploads(hub->getServer());
		// (The hub itself can name others at this moment.)
		const auto failovers = [favorites, hub] { const auto lock = favorites->lock(); return hub->getFailoverServers(); }();
		for(const auto& failover : failovers) {
			dcpp::ConnectionManager::getInstance()->disconnectUploads(failover);
		}
	}
	if(changed) {
		dcpp::ClientManager::getInstance()->infoUpdated();
	}
	QDialog::done(code);
}

} // namespace nox
