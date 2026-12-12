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

#include "stdafx.h"
#include <win32/frames/experimental/WebServerTab.h>

#include <algorithm>

#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/web/WebServerManager.h>
#include <dcpp/web/api/WebUser.h>

#include <dwt/widgets/Button.h>
#include <dwt/widgets/CheckBox.h>
#include <dwt/widgets/ComboBox.h>
#include <dwt/widgets/Grid.h>
#include <dwt/widgets/GroupBox.h>
#include <dwt/widgets/Label.h>
#include <dwt/widgets/MessageBox.h>
#include <dwt/widgets/Spinner.h>
#include <dwt/widgets/Table.h>
#include <dwt/widgets/TextBox.h>

#include <win32/dialog/ParamDlg.h>
#include <win32/resource.h>
#include <win32/settings/base/LiveSettings.h>
#include <win32/util/ControlSeeds.h>
#include <win32/util/ShellActions.h>

using dwt::Grid;
using dwt::GridInfo;
using dwt::Label;
using dwt::Button;
using dwt::CheckBox;

using dcpp::web::Access;
using dcpp::web::WebServerManager;
using dcpp::web::WebServerSettings;
using dcpp::web::WebUser;

namespace {

/** The shortest password this window accepts for an account (the web API itself takes any). */
constexpr size_t minPasswordLength = 8;
/** Where the server listens when it accepts other devices. */
const char* const anyAddress = "0.0.0.0";

WebServerManager* manager() {
	return WebServerManager::getInstance();
}

/** The permissions in the order and with the words of the web interface's Accounts page. */
const struct {
	Access access;
	const char* text;
} permissionList[] = {
	{ Access::ADMIN, N_("Administrator (everything)") },
	{ Access::HUBS_VIEW, N_("See hubs and their chat") },
	{ Access::HUBS_SEND, N_("Write in hubs") },
	{ Access::HUBS_EDIT, N_("Connect to and close hubs") },
	{ Access::PRIVATE_CHAT_VIEW, N_("See private messages") },
	{ Access::PRIVATE_CHAT_SEND, N_("Send private messages") },
	{ Access::PRIVATE_CHAT_EDIT, N_("Open and close private chats") },
	{ Access::SEARCH, N_("Search") },
	{ Access::DOWNLOAD, N_("Download") },
	{ Access::QUEUE_VIEW, N_("See the queue") },
	{ Access::QUEUE_EDIT, N_("Change the queue") },
	{ Access::TRANSFERS, N_("See and disconnect transfers") },
	{ Access::FILELISTS_VIEW, N_("See file lists") },
	{ Access::FILELISTS_EDIT, N_("Open and close file lists") },
	{ Access::VIEW_FILES_VIEW, N_("See viewed files") },
	{ Access::VIEW_FILES_EDIT, N_("View files") },
	{ Access::FAVORITE_HUBS_VIEW, N_("See favorite hubs") },
	{ Access::FAVORITE_HUBS_EDIT, N_("Change favorite hubs") },
	{ Access::SHARE_VIEW, N_("See the share") },
	{ Access::SHARE_EDIT, N_("Change and refresh the share") },
	{ Access::FILESYSTEM_VIEW, N_("Browse the computer's folders") },
	{ Access::FILESYSTEM_EDIT, N_("Create folders on the computer") },
	{ Access::SETTINGS_VIEW, N_("See the settings") },
	{ Access::SETTINGS_EDIT, N_("Change the settings and ignore users") },
	{ Access::EVENTS_VIEW, N_("See the event log") },
	{ Access::EVENTS_EDIT, N_("Clear the event log") }
};
static_assert(sizeof(permissionList) / sizeof(permissionList[0]) == static_cast<size_t>(Access::LAST),
	"Every permission needs a line in the list");

}

WebServerTab::WebServerTab(TabViewPtr parent, LiveSettings& live) :
	ExperimentalTab(parent, T_("Web server"), IDH_EXPERIMENTALPAGE, live)
{
}

void WebServerTab::build() {
	auto* web = manager();
	auto& settings = web->getSettings();

	{
		auto group = addGroup(LEFT, T_("Web server"), IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED);
		auto cur = group->addChild(Grid::Seed(8, 1));
		cur->column(0).mode = GridInfo::FILL;

		enabled = cur->addChild(CheckBox::Seed(T_("Run the web server (web interface, and programs that use its web API)")));
		enabled->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED);
		enabled->setChecked(SETTING(WEB_SERVER_ENABLED));
		enabled->onClicked([this] { handleEnabled(); });

		auto ports = cur->addChild(Grid::Seed(2, 3));
		ports->column(1).size = 72;
		ports->column(1).mode = GridInfo::STATIC;
		ports->column(2).mode = GridInfo::FILL;
		ports->row(0).align = GridInfo::CENTER;
		ports->row(1).align = GridInfo::CENTER;
		ports->setSpacing(6);

		ports->addChild(Label::Seed(T_("HTTPS port")))->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PORTS);
		tlsPort = ports->addChild(ControlSeeds::Dialog::textBox);
		tlsPort->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PORTS);
		tlsPort->setAccessibleName(T_("Web server HTTPS port"));
		live.addText(tlsPort, SettingsManager::WEB_SERVER_ENABLED, [&settings] {
			return Text::toT(std::to_string(settings.get(WebServerSettings::TLS_PORT).num()));
		}, [this](const tstring& text) { return writePort(true, text); });
		ports->addChild(Label::Seed(T_("0 turns this port off")));

		ports->addChild(Label::Seed(T_("HTTP port")))->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PORTS);
		httpPort = ports->addChild(ControlSeeds::Dialog::textBox);
		httpPort->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PORTS);
		httpPort->setAccessibleName(T_("Web server HTTP port"));
		live.addText(httpPort, SettingsManager::WEB_SERVER_ENABLED, [&settings] {
			return Text::toT(std::to_string(settings.get(WebServerSettings::PLAIN_PORT).num()));
		}, [this](const tstring& text) { return writePort(false, text); });
		ports->addChild(Label::Seed(T_("Sends passwords unprotected")));

		allowOthers = cur->addChild(CheckBox::Seed(T_("Let other devices connect to the HTTPS port")));
		allowOthers->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ALLOW_OTHERS);
		allowOthers->onClicked([this] { handleAllowOthers(); });

		allowHttp = cur->addChild(CheckBox::Seed(T_("Let other devices connect to the HTTP port (testing only, not encrypted)")));
		allowHttp->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ALLOW_HTTP);
		allowHttp->onClicked([this] { handleAllowHttp(); });
		updateBindChecks();

		cur->addChild(Label::Seed(T_("A phone or another computer opens https://<this computer's address>:<HTTPS port>/ and\r\n"
			"accepts the certificate warning once: the certificate is made by NoxDC++ and not signed by an authority.")))
			->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ALLOW_OTHERS);

		status = cur->addChild(Label::Seed(_T(" ")));
		status->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED);
		fingerprint = cur->addChild(Label::Seed(_T(" ")));
		fingerprint->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED);

		auto row = cur->addChild(Grid::Seed(1, 2));
		row->column(1).mode = GridInfo::FILL;
		open = row->addChild(Button::Seed(T_("&Open in the browser")));
		open->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED);
		open->onClicked([this] { handleOpen(); });
	}

	{
		auto group = addGroup(RIGHT, T_("Accounts"), IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS);
		auto cur = group->addChild(Grid::Seed(6, 1));
		cur->column(0).mode = GridInfo::FILL;

		cur->addChild(Label::Seed(T_("Only these accounts can log in to the web server.")))
			->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS);

		accounts = cur->addChild(ControlSeeds::Dialog::comboBox);
		accounts->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS);
		accounts->setAccessibleName(T_("Web server accounts"));
		accounts->onSelectionChanged([this] { updatePermissions(); });

		auto row = cur->addChild(Grid::Seed(1, 3));
		row->setSpacing(6);
		auto add = row->addChild(Button::Seed(T_("&Add account...")));
		add->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS);
		add->onClicked([this] { handleAddAccount(); });
		changePassword = row->addChild(Button::Seed(T_("&Change password...")));
		changePassword->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS);
		changePassword->onClicked([this] { handleChangePassword(); });
		removeAccount = row->addChild(Button::Seed(T_("&Remove...")));
		removeAccount->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS);
		removeAccount->onClicked([this] { handleRemoveAccount(); });

		cur->addChild(Label::Seed(T_("The chosen account may (a change signs it out):")))
			->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PERMISSIONS);

		cur->row(4).mode = GridInfo::FILL;
		cur->row(4).size = cur->scale(260);
		cur->row(4).align = GridInfo::STRETCH;
		auto seed = ControlSeeds::Dialog::optionsTable;
		permissions = cur->addChild(seed);
		permissions->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PERMISSIONS);
		permissions->setAccessibleName(T_("What the chosen account may do"));
		permissions->addColumn();
		loading = true;
		for(const auto& p: permissionList) {
			permissions->insert({ T_(p.text) });
		}
		loading = false;
		permissions->setColumnWidth(0, LVSCW_AUTOSIZE);
		permissions->onRaw([this](WPARAM, LPARAM l) { return handlePermissionChanged(l); },
			dwt::Message(WM_NOTIFY, LVN_ITEMCHANGED));

		cur->addChild(Label::Seed(T_("The server starts only when there is an administrator account.")))
			->setHelpId(IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS);
	}

	{
		auto group = addGroup(LEFT, T_("Sessions and connections"), IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SESSIONS);
		auto cur = group->addChild(Grid::Seed(5, 1));
		cur->column(0).mode = GridInfo::FILL;

		const auto help = IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SESSIONS;
		addNumber(cur, T_("End an unused session after (0: never)"), WebServerSettings::DEFAULT_SESSION_IDLE_TIMEOUT,
			help, T_("minutes"));
		addNumber(cur, T_("Server threads"), WebServerSettings::SERVER_THREADS, help, Util::emptyStringT, true);
		addNumber(cur, T_("Check that a connection is alive every"), WebServerSettings::PING_INTERVAL, help,
			T_("seconds"), true);
		addNumber(cur, T_("Drop it when it has not answered in"), WebServerSettings::PING_TIMEOUT, help,
			T_("seconds"), true);
		cur->addChild(Label::Seed(T_("Changing one of the last three starts the server again.")))->setHelpId(help);
	}

	{
		auto group = addGroup(LEFT, T_("Kept for web clients"), IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_KEPT);
		auto cur = group->addChild(Grid::Seed(4, 1));
		cur->column(0).mode = GridInfo::FILL;

		const auto help = IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_KEPT;
		addNumber(cur, T_("Messages for each hub"), WebServerSettings::HUB_CHAT_KEPT, help, Util::emptyStringT);
		addNumber(cur, T_("Messages for each private chat"), WebServerSettings::PRIVATE_CHAT_KEPT, help, Util::emptyStringT);
		addNumber(cur, T_("System log messages"), WebServerSettings::EVENT_LOG_KEPT, help, Util::emptyStringT);
		addNumber(cur, T_("Finished downloads in the queue"), WebServerSettings::FINISHED_FILES_KEPT, help, Util::emptyStringT);
	}

	{
		auto group = addGroup(RIGHT, T_("Shown by the web interface"), IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SHOWN);
		auto cur = group->addChild(Grid::Seed(7, 1));
		cur->column(0).mode = GridInfo::FILL;

		const auto help = IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SHOWN;
		addNumber(cur, T_("Messages in a chat"), WebServerSettings::UI_CHAT_MESSAGES, help, Util::emptyStringT);
		addNumber(cur, T_("Search results"), WebServerSettings::UI_SEARCH_RESULTS, help, Util::emptyStringT);
		addNumber(cur, T_("Queue entries"), WebServerSettings::UI_QUEUE_ENTRIES, help, Util::emptyStringT);
		addNumber(cur, T_("Entries of a file list folder"), WebServerSettings::UI_FOLDER_ENTRIES, help, Util::emptyStringT);
		addNumber(cur, T_("Hub users loaded"), WebServerSettings::UI_USERS_LOADED, help, Util::emptyStringT);
		addNumber(cur, T_("Hub users listed at once"), WebServerSettings::UI_USERS_SHOWN, help, Util::emptyStringT);
		cur->addChild(Label::Seed(T_("Reload the page in the browser to use new values.")))->setHelpId(help);
	}

	updateAccounts();
	updateStatus();
	// The accounts can be changed in the web interface too.
	setTimer([this] { updateAccounts(); updateStatus(); return true; }, 1000);
}

void WebServerTab::addNumber(GridPtr parent, const tstring& text, WebServerSettings::Key key, unsigned helpId,
	const tstring& unit, bool restart)
{
	auto& item = manager()->getSettings().get(key);

	auto row = parent->addChild(Grid::Seed(1, 4));
	row->column(0).mode = GridInfo::FILL;
	row->column(1).size = 72;
	row->column(1).mode = GridInfo::STATIC;
	auto label = row->addChild(Label::Seed(text));
	label->setHelpId(helpId);
	row->column(0).size = static_cast<size_t>(label->getPreferredSize().x);
	auto box = row->addChild(ControlSeeds::Dialog::intTextBox);
	box->setHelpId(helpId);
	box->setAccessibleName(text);
	auto spin = row->addChild(dwt::Spinner::Seed(item.minMax.min, item.minMax.max == noLimit ? UD_MAXVAL : item.minMax.max, box));
	row->setWidget(spin);
	spin->setHelpId(helpId);
	row->addChild(Label::Seed(unit))->setHelpId(helpId);

	live.addNumber(box, SettingsManager::WEB_SERVER_ENABLED, item.minMax.min, item.minMax.max,
		[&item] { return item.num(); },
		[this, &item, restart](int value) {
			if(item.num() == value) {
				return false;
			}

			manager()->getSettings().setValue(item, value);
			saveWebFiles();
			if(restart && SETTING(WEB_SERVER_ENABLED)) {
				applyServerState();
			}
			return true;
		});
}

void WebServerTab::updateBindChecks() {
	auto& settings = manager()->getSettings();
	loading = true;
	allowOthers->setChecked(!WebServerManager::isLoopbackBind(settings.get(WebServerSettings::TLS_BIND).str()));
	allowHttp->setChecked(!WebServerManager::isLoopbackBind(settings.get(WebServerSettings::PLAIN_BIND).str()));
	loading = false;
}

void WebServerTab::layout() {
	ExperimentalTab::layout();
	if(permissions) {
		permissions->setColumnWidth(0, LVSCW_AUTOSIZE);
	}
}

void WebServerTab::refresh() {
	if(!enabled) {
		return;
	}

	loading = true;
	enabled->setChecked(SETTING(WEB_SERVER_ENABLED));
	loading = false;
	updateBindChecks();
	live.reload();
	updateAccounts();
	updateStatus();
}

void WebServerTab::showError(const tstring& message) {
	dwt::MessageBox(this).show(message, T_("Web server"), dwt::MessageBox::BOX_OK, dwt::MessageBox::BOX_ICONEXCLAMATION);
}

void WebServerTab::saveWebFiles() {
	manager()->save();
}

void WebServerTab::applyServerState() {
	manager()->applyAsync(SETTING(WEB_SERVER_ENABLED));
}

void WebServerTab::handleEnabled() {
	if(loading) {
		return;
	}

	const bool on = enabled->getChecked();
	if(on && !manager()->getUserManager().hasUsers()) {
		// Nobody could log in, so ask for the first account now.
		handleAddAccount();
		if(!manager()->getUserManager().hasUsers()) {
			enabled->setChecked(false);
			return;
		}
	}

	SettingsManager::getInstance()->set(SettingsManager::WEB_SERVER_ENABLED, on);
	live.notify(SettingsManager::WEB_SERVER_ENABLED);
	applyServerState();
	updateStatus();
}

void WebServerTab::handleAllowHttp() {
	if(loading) {
		return;
	}

	const bool on = allowHttp->getChecked();
	if(on && dwt::MessageBox(this).show(T_("Anyone who can see the traffic between a device and this computer can read the "
		"password and everything else sent over HTTP, and use the account. Use this for testing only, and turn it off "
		"afterwards.\r\n\r\nOpen the HTTP port to other devices?"), T_("Web server"), dwt::MessageBox::BOX_YESNO,
		dwt::MessageBox::BOX_ICONEXCLAMATION) != IDYES)
	{
		allowHttp->setChecked(false);
		return;
	}

	auto& settings = manager()->getSettings();
	settings.setValue(settings.get(WebServerSettings::PLAIN_BIND), on ? anyAddress : "localhost");
	saveWebFiles();
	if(SETTING(WEB_SERVER_ENABLED)) {
		applyServerState();
	}
}

void WebServerTab::handleAllowOthers() {
	if(loading) {
		return;
	}

	auto& settings = manager()->getSettings();
	settings.setValue(settings.get(WebServerSettings::TLS_BIND), allowOthers->getChecked() ? anyAddress : "localhost");
	saveWebFiles();
	if(SETTING(WEB_SERVER_ENABLED)) {
		applyServerState();
	}
}

bool WebServerTab::writePort(bool tls, const tstring& text) {
	auto value = Text::fromT(text);
	Util::trim(value);
	auto& settings = manager()->getSettings();
	auto& item = settings.get(tls ? WebServerSettings::TLS_PORT : WebServerSettings::PLAIN_PORT);
	const auto port = std::clamp(Util::toInt(value), 0, 65535);
	if(item.num() == port) {
		return false;
	}

	settings.setValue(item, port);
	saveWebFiles();
	if(SETTING(WEB_SERVER_ENABLED)) {
		applyServerState();
	}
	return true;
}

void WebServerTab::updateStatus() {
	if(!status) {
		return;
	}

	auto* web = manager();
	tstring text;
	tstring print;
	const bool running = web->isRunning();
	if(running) {
		const auto tlsPortNow = web->getTlsPort();
		const auto plainPortNow = web->getPlainPort();
		text = T_("Running");
		if(!tlsPortNow.empty()) {
			text += T_(": HTTPS on port ") + Text::toT(tlsPortNow);
		}
		if(!plainPortNow.empty()) {
			text += (tlsPortNow.empty() ? T_(": HTTP on port ") : T_(", HTTP on port ")) + Text::toT(plainPortNow);
			if(!WebServerManager::isLoopbackBind(web->getSettings().get(WebServerSettings::PLAIN_BIND).str())) {
				text += T_(" (open to other devices, not encrypted)");
			}
		}
		const auto sha = web->getTlsFingerprint();
		if(!sha.empty()) {
			print = T_("Certificate fingerprint (SHA-256): ") + Text::toT(sha);
		}
	} else if(SETTING(WEB_SERVER_ENABLED)) {
		text = T_("Starting, or not running: see the System Log for the reason.");
	} else {
		text = T_("Not running.");
	}

	if(text + print != shownStatus) {
		shownStatus = text + print;
		status->setText(text);
		fingerprint->setText(print.empty() ? tstring(_T(" ")) : print);
	}

	open->setEnabled(running);
}

void WebServerTab::handleOpen() {
	auto* web = manager();
	if(!web->getTlsPort().empty()) {
		ShellActions::openLink(_T("https://localhost:") + Text::toT(web->getTlsPort()) + _T("/"));
	} else if(!web->getPlainPort().empty()) {
		ShellActions::openLink(_T("http://localhost:") + Text::toT(web->getPlainPort()) + _T("/"));
	}
}

string WebServerTab::selectedAccount() const {
	const auto index = accounts->getSelected();
	if(index < 0 || static_cast<size_t>(index) >= listedAccounts.size()) {
		return string();
	}
	return listedAccounts[static_cast<size_t>(index)].first;
}

void WebServerTab::updateAccounts(const string& select) {
	if(!accounts) {
		return;
	}

	std::vector<std::pair<string, bool>> users;
	for(const auto& u: manager()->getUserManager().getUsers()) {
		users.emplace_back(u->getUserName(), u->isAdmin());
	}
	std::sort(users.begin(), users.end());

	const auto wanted = select.empty() ? selectedAccount() : select;
	if(users != listedAccounts || !select.empty()) {
		listedAccounts = users;
		accounts->clear();
		int chosen = users.empty() ? -1 : 0;
		for(size_t i = 0; i < users.size(); ++i) {
			accounts->addValue(Text::toT(users[i].first) + (users[i].second ? T_(" (administrator)") : tstring()));
			if(users[i].first == wanted) {
				chosen = static_cast<int>(i);
			}
		}
		accounts->setSelected(chosen);
	}

	changePassword->setEnabled(!users.empty());
	removeAccount->setEnabled(!users.empty());
	updatePermissions();
}

void WebServerTab::updatePermissions() {
	if(!permissions) {
		return;
	}

	const auto user = manager()->getUserManager().getUser(selectedAccount());
	const auto granted = user ? user->getPermissions() : dcpp::web::AccessList();

	loading = true;
	int row = 0;
	for(const auto& p: permissionList) {
		const bool checked = std::find(granted.begin(), granted.end(), p.access) != granted.end();
		if(permissions->isChecked(row) != checked) {
			permissions->setChecked(row, checked);
		}
		++row;
	}
	loading = false;
}

LRESULT WebServerTab::handlePermissionChanged(LPARAM lParam) {
	const auto item = reinterpret_cast<LPNMLISTVIEW>(lParam);
	// Only a check box that went from one state to another; selecting a row also lands here.
	if(loading || !(item->uChanged & LVIF_STATE) || !(item->uOldState & LVIS_STATEIMAGEMASK) ||
		(item->uOldState & LVIS_STATEIMAGEMASK) == (item->uNewState & LVIS_STATEIMAGEMASK))
	{
		return 0;
	}

	auto& users = manager()->getUserManager();
	const auto user = users.getUser(selectedAccount());
	if(!user) {
		return 0;
	}

	std::vector<string> names;
	bool admin = false;
	int row = 0;
	for(const auto& p: permissionList) {
		if(permissions->isChecked(row++)) {
			names.push_back(dcpp::web::accessToString(p.access));
			admin = admin || p.access == Access::ADMIN;
		}
	}

	if(users.wouldLeaveNoAdmin(user, admin)) {
		// The list is still handling the click; put the check back and explain once it is done.
		callAsync([this] {
			updatePermissions();
			showError(T_("This is the last administrator. Make another account an administrator first: the server "
				"can't run without."));
		});
		return 0;
	}

	user->setPermissions(names);
	// As in the web interface: whoever is logged in to the account has to log in again.
	users.updateUser(user, true);
	saveWebFiles();
	return 0;
}

void WebServerTab::handleAddAccount() {
	// The server can't run without an administrator, so the first one is made as such. Others start
	// with no permissions, to be checked in the list.
	const auto all = manager()->getUserManager().getUsers();
	const bool admin = std::none_of(all.begin(), all.end(), [](const dcpp::web::WebUserPtr& u) { return u->isAdmin(); });

	ParamDlg dlg(this, admin ? T_("Add a web server administrator") : T_("Add a web server account"));
	dlg.addTextBox(T_("User name (letters, digits and _)"));
	dlg.addTextBox(T_("Password"), Util::emptyStringT, true);
	dlg.addTextBox(T_("Type the password again"), Util::emptyStringT, true);
	if(dlg.run() != IDOK) {
		return;
	}

	const auto& values = dlg.getValues();
	auto name = Text::fromT(values[0]);
	Util::trim(name);
	if(!WebUser::validateUsername(name)) {
		showError(T_("The user name may only have letters, digits and underscores, up to 64 of them."));
		return;
	}
	if(values[1].size() < minPasswordLength) {
		showError(str(TF_("The password must have at least %1% characters.") % minPasswordLength));
		return;
	}
	if(values[1] != values[2]) {
		showError(T_("The two passwords don't match."));
		return;
	}

	auto user = std::make_shared<WebUser>(name, admin);
	{
		auto utf8 = Text::fromT(values[1]);
		user->setPassword(utf8);
		::SecureZeroMemory(&utf8[0], utf8.size());
	}

	if(!manager()->getUserManager().addUser(user)) {
		showError(T_("An account with this name exists already."));
		return;
	}

	saveWebFiles();
	updateAccounts(name);
}

void WebServerTab::handleChangePassword() {
	const auto name = selectedAccount();
	auto user = manager()->getUserManager().getUser(name);
	if(!user) {
		return;
	}

	ParamDlg dlg(this, T_("Change the password of ") + Text::toT(name));
	dlg.addTextBox(T_("New password"), Util::emptyStringT, true);
	dlg.addTextBox(T_("Type the password again"), Util::emptyStringT, true);
	if(dlg.run() != IDOK) {
		return;
	}

	const auto& values = dlg.getValues();
	if(values[0].size() < minPasswordLength) {
		showError(str(TF_("The password must have at least %1% characters.") % minPasswordLength));
		return;
	}
	if(values[0] != values[1]) {
		showError(T_("The two passwords don't match."));
		return;
	}

	{
		auto utf8 = Text::fromT(values[0]);
		user->setPassword(utf8);
		::SecureZeroMemory(&utf8[0], utf8.size());
	}

	// The account's sessions end: whoever was logged in with the old password has to log in again.
	manager()->getUserManager().updateUser(user, true);
	saveWebFiles();
}

void WebServerTab::handleRemoveAccount() {
	const auto name = selectedAccount();
	auto& users = manager()->getUserManager();
	auto user = users.getUser(name);
	if(!user) {
		return;
	}

	if(users.wouldLeaveNoAdmin(user, false)) {
		showError(T_("This is the last administrator. Add another one first: the server can't run without."));
		return;
	}

	if(dwt::MessageBox(this).show(T_("Remove the account ") + Text::toT(name) + T_("? Its sessions end now."),
		T_("Web server"), dwt::MessageBox::BOX_YESNO, dwt::MessageBox::BOX_ICONQUESTION) != IDYES)
	{
		return;
	}

	users.removeUser(name);
	saveWebFiles();
	updateAccounts();
}
