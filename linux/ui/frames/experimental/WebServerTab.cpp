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
#include "WebServerTab.h"

#include "Convert.h"
#include "LiveSettings.h"
#include "settings/Dialogs.h"
#include "settings/SettingsPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QUrl>

#include <algorithm>

#include <openssl/crypto.h>

#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/web/WebServerManager.h>
#include <dcpp/web/api/WebUser.h>

namespace nox {

using dcpp::SettingsManager;
using dcpp::web::Access;
using dcpp::web::WebServerManager;
using dcpp::web::WebServerSettings;
using dcpp::web::WebUser;

namespace {

/** The shortest password this window accepts for an account (the web API itself takes any). */
constexpr int minPasswordLength = 8;
/** Where the server listens when it accepts other devices. */
const char* const anyAddress = "0.0.0.0";

WebServerManager* manager() {
	return WebServerManager::getInstance();
}

QString say(const char* text) {
	return QCoreApplication::translate("nox::WebServerTab", text);
}

/** The permissions in the order and with the words of the web interface's Accounts page. */
const struct {
	Access access;
	const char* text;
} permissionList[] = {
	{ Access::ADMIN, QT_TRANSLATE_NOOP("nox::WebServerTab", "Administrator (everything)") },
	{ Access::HUBS_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See hubs and their chat") },
	{ Access::HUBS_SEND, QT_TRANSLATE_NOOP("nox::WebServerTab", "Write in hubs") },
	{ Access::HUBS_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Connect to and close hubs") },
	{ Access::PRIVATE_CHAT_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See private messages") },
	{ Access::PRIVATE_CHAT_SEND, QT_TRANSLATE_NOOP("nox::WebServerTab", "Send private messages") },
	{ Access::PRIVATE_CHAT_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Open and close private chats") },
	{ Access::SEARCH, QT_TRANSLATE_NOOP("nox::WebServerTab", "Search") },
	{ Access::DOWNLOAD, QT_TRANSLATE_NOOP("nox::WebServerTab", "Download") },
	{ Access::QUEUE_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See the queue") },
	{ Access::QUEUE_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Change the queue") },
	{ Access::TRANSFERS, QT_TRANSLATE_NOOP("nox::WebServerTab", "See and disconnect transfers") },
	{ Access::FILELISTS_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See file lists") },
	{ Access::FILELISTS_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Open and close file lists") },
	{ Access::VIEW_FILES_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See viewed files") },
	{ Access::VIEW_FILES_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "View files") },
	{ Access::FAVORITE_HUBS_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See favorite hubs") },
	{ Access::FAVORITE_HUBS_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Change favorite hubs") },
	{ Access::SHARE_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See the share") },
	{ Access::SHARE_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Change and refresh the share") },
	{ Access::FILESYSTEM_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "Browse the computer's folders") },
	{ Access::FILESYSTEM_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Create folders on the computer") },
	{ Access::SETTINGS_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See the settings") },
	{ Access::SETTINGS_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Change the settings and ignore users") },
	{ Access::EVENTS_VIEW, QT_TRANSLATE_NOOP("nox::WebServerTab", "See the event log") },
	{ Access::EVENTS_EDIT, QT_TRANSLATE_NOOP("nox::WebServerTab", "Clear the event log") }
};
static_assert(sizeof(permissionList) / sizeof(permissionList[0]) == static_cast<size_t>(Access::LAST),
	"Every permission needs a line in the list");

std::function<void (const QString&)>& linkOpener() {
	static std::function<void (const QString&)> opener = [](const QString& address) {
		QDesktopServices::openUrl(QUrl(address));
	};
	return opener;
}

WebServerTab::Prompts defaultPrompts() {
	return {
		[](QWidget* parent, const QString& title, bool withName) {
			ParamDialog dialog(parent, title);
			if(withName) {
				dialog.addTextBox(say("User name (letters, digits and _)"), QString());
			}
			dialog.addTextBox(withName ? say("Password") : say("New password"), QString(), true);
			dialog.addTextBox(say("Type the password again"), QString(), true);
			if(dialog.exec() != QDialog::Accepted) {
				return QStringList();
			}
			return dialog.values();
		},
		[](QWidget* parent, const QString& text) {
			return QMessageBox::question(parent, say("Web server"), text) == QMessageBox::Yes;
		},
		[](QWidget* parent, const QString& text) {
			QMessageBox::warning(parent, say("Web server"), text);
		}
	};
}

WebServerTab::Prompts& prompts() {
	static WebServerTab::Prompts current = defaultPrompts();
	return current;
}

/** A password in a std::string that is wiped when it goes out of scope. */
class Secret {
public:
	explicit Secret(const QString& text) : value(ss(text)) { }
	~Secret() { OPENSSL_cleanse(&value[0], value.size()); }
	Secret(const Secret&) = delete;
	Secret& operator=(const Secret&) = delete;

	const std::string& get() const { return value; }

private:
	std::string value;
};

}

WebServerTab::WebServerTab(LiveSettings& live, QWidget* parent) :
	ExperimentalTab(tr("Web server"), live, parent)
{
}

void WebServerTab::setLinkOpener(std::function<void (const QString&)> opener) {
	linkOpener() = opener ? std::move(opener) : [](const QString& address) { QDesktopServices::openUrl(QUrl(address)); };
}

void WebServerTab::setPrompts(Prompts replacement) {
	auto& current = prompts();
	if(!replacement.password && !replacement.ask && !replacement.error) {
		current = defaultPrompts();
		return;
	}
	if(replacement.password) {
		current.password = std::move(replacement.password);
	}
	if(replacement.ask) {
		current.ask = std::move(replacement.ask);
	}
	if(replacement.error) {
		current.error = std::move(replacement.error);
	}
}

void WebServerTab::build() {
	auto* web = manager();
	if(!web) {
		auto* group = addGroup(Left, tr("Web server"), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED");
		addNote(group, tr("The web server is not available."));
		return;
	}
	auto& settings = web->getSettings();

	{
		auto* group = addGroup(Left, tr("Web server"), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED");
		auto* grid = groupGrid(group);

		enabled = new QCheckBox(tr("Run the web server (web interface, and programs that use its web API)"), group);
		setHelp(enabled, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED");
		enabled->setChecked(SETTING(WEB_SERVER_ENABLED));
		connect(enabled, &QCheckBox::clicked, this, [this] { handleEnabled(); });
		grid->addWidget(enabled, nextRow(group), 0, 1, 4);

		const auto portRow = [&](QLineEdit*& box, const QString& text, const QString& name, const QString& note, bool tls) {
			const int row = nextRow(group);
			auto* label = new QLabel(text, group);
			setHelp(label, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PORTS");
			box = makeNumberBox(group);
			box->setMaximumWidth(box->fontMetrics().horizontalAdvance(QStringLiteral("000000")) + 30);
			box->setMinimumWidth(box->maximumWidth());
			setHelp(box, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PORTS");
			box->setAccessibleName(name);
			auto* noteLabel = new QLabel(note, group);
			setHelp(noteLabel, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PORTS");
			grid->addWidget(label, row, 0);
			grid->addWidget(box, row, 1);
			grid->addWidget(noteLabel, row, 2, 1, 2);
			const auto key = tls ? WebServerSettings::TLS_PORT : WebServerSettings::PLAIN_PORT;
			live.addText(box, SettingsManager::WEB_SERVER_ENABLED, [&settings, key] {
				return QString::number(settings.get(key).num());
			}, [this, tls](const QString& entered) { return writePort(tls, entered); });
		};
		portRow(tlsPort, tr("HTTPS port"), tr("Web server HTTPS port"), tr("0 turns this port off"), true);
		portRow(httpPort, tr("HTTP port"), tr("Web server HTTP port"), tr("Sends passwords unprotected"), false);

		allowOthers = new QCheckBox(tr("Let other devices connect to the HTTPS port"), group);
		setHelp(allowOthers, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ALLOW_OTHERS");
		connect(allowOthers, &QCheckBox::clicked, this, [this] { handleAllowOthers(); });
		grid->addWidget(allowOthers, nextRow(group), 0, 1, 4);

		allowHttp = new QCheckBox(tr("Let other devices connect to the HTTP port (testing only, not encrypted)"), group);
		setHelp(allowHttp, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ALLOW_HTTP");
		connect(allowHttp, &QCheckBox::clicked, this, [this] { handleAllowHttp(); });
		grid->addWidget(allowHttp, nextRow(group), 0, 1, 4);
		updateBindChecks();

		addNote(group, tr("A phone or another computer opens https://<this computer's address>:<HTTPS port>/ and accepts "
			"the certificate warning once: the certificate is made by NoxDC++ and not signed by an authority."),
			"IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ALLOW_OTHERS");

		status = addNote(group, QStringLiteral(" "), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED");
		status->setTextInteractionFlags(Qt::TextSelectableByMouse);
		fingerprint = addNote(group, QStringLiteral(" "), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED");
		fingerprint->setTextInteractionFlags(Qt::TextSelectableByMouse);

		open = new QPushButton(tr("&Open in the browser"), group);
		setHelp(open, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ENABLED");
		connect(open, &QPushButton::clicked, this, [this] { handleOpen(); });
		grid->addWidget(open, nextRow(group), 0, 1, 2, Qt::AlignLeft);
	}

	{
		auto* group = addGroup(Right, tr("Accounts"), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS", true);
		auto* grid = groupGrid(group);

		addNote(group, tr("Only these accounts can log in to the web server."), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS");

		accounts = new QComboBox(group);
		setHelp(accounts, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS");
		accounts->setAccessibleName(tr("Web server accounts"));
		limitWidth(accounts, 16);
		connect(accounts, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { updatePermissions(); });
		grid->addWidget(accounts, nextRow(group), 0, 1, 4);

		auto* row = new QHBoxLayout;
		addAccount = new QPushButton(tr("&Add account..."), group);
		changePassword = new QPushButton(tr("&Change password..."), group);
		removeAccount = new QPushButton(tr("&Remove..."), group);
		for(auto* button: { addAccount, changePassword, removeAccount }) {
			setHelp(button, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS");
			row->addWidget(button);
		}
		row->addStretch(1);
		connect(addAccount, &QPushButton::clicked, this, [this] { addAccountNow(); });
		connect(changePassword, &QPushButton::clicked, this, [this] { changePasswordNow(); });
		connect(removeAccount, &QPushButton::clicked, this, [this] { removeAccountNow(); });
		grid->addLayout(row, nextRow(group), 0, 1, 4);

		addNote(group, tr("The chosen account may (a change signs it out):"), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PERMISSIONS");

		permissions = new QListWidget(group);
		setHelp(permissions, "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_PERMISSIONS");
		permissions->setAccessibleName(tr("What the chosen account may do"));
		permissions->setMinimumHeight(260);
		permissions->setSelectionMode(QAbstractItemView::SingleSelection);
		loading = true;
		for(const auto& p: permissionList) {
			auto* item = new QListWidgetItem(QCoreApplication::translate("nox::WebServerTab", p.text), permissions);
			item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
			item->setCheckState(Qt::Unchecked);
		}
		loading = false;
		connect(permissions, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) { permissionChanged(item); });
		const int listRow = nextRow(group);
		grid->addWidget(permissions, listRow, 0, 1, 4);
		grid->setRowStretch(listRow, 1);

		addNote(group, tr("The server starts only when there is an administrator account."),
			"IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_ACCOUNTS");
	}

	{
		auto* group = addGroup(Left, tr("Sessions and connections"), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SESSIONS");
		const auto help = "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SESSIONS";
		addNumber(group, tr("End an unused session after (0: never)"), WebServerSettings::DEFAULT_SESSION_IDLE_TIMEOUT, help,
			tr("minutes"));
		addNumber(group, tr("Server threads"), WebServerSettings::SERVER_THREADS, help, QString(), true);
		addNumber(group, tr("Check that a connection is alive every"), WebServerSettings::PING_INTERVAL, help, tr("seconds"),
			true);
		addNumber(group, tr("Drop it when it has not answered in"), WebServerSettings::PING_TIMEOUT, help, tr("seconds"), true);
		addNote(group, tr("Changing one of the last three starts the server again."), help);
	}

	{
		auto* group = addGroup(Left, tr("Kept for web clients"), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_KEPT");
		const auto help = "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_KEPT";
		addNumber(group, tr("Messages for each hub"), WebServerSettings::HUB_CHAT_KEPT, help, QString());
		addNumber(group, tr("Messages for each private chat"), WebServerSettings::PRIVATE_CHAT_KEPT, help, QString());
		addNumber(group, tr("System log messages"), WebServerSettings::EVENT_LOG_KEPT, help, QString());
		addNumber(group, tr("Finished downloads in the queue"), WebServerSettings::FINISHED_FILES_KEPT, help, QString());
	}

	{
		auto* group = addGroup(Right, tr("Shown by the web interface"), "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SHOWN");
		const auto help = "IDH_SETTINGS_EXPERIMENTAL_WEB_SERVER_SHOWN";
		addNumber(group, tr("Messages in a chat"), WebServerSettings::UI_CHAT_MESSAGES, help, QString());
		addNumber(group, tr("Search results"), WebServerSettings::UI_SEARCH_RESULTS, help, QString());
		addNumber(group, tr("Queue entries"), WebServerSettings::UI_QUEUE_ENTRIES, help, QString());
		addNumber(group, tr("Entries of a file list folder"), WebServerSettings::UI_FOLDER_ENTRIES, help, QString());
		addNumber(group, tr("Hub users loaded"), WebServerSettings::UI_USERS_LOADED, help, QString());
		addNumber(group, tr("Hub users listed at once"), WebServerSettings::UI_USERS_SHOWN, help, QString());
		addNote(group, tr("Reload the page in the browser to use new values."), help);
	}

	updateAccounts();
	updateStatus();
	// The accounts can be changed in the web interface too.
	timer = new QTimer(this);
	timer->setInterval(1000);
	connect(timer, &QTimer::timeout, this, [this] { updateAccounts(); updateStatus(); });
	timer->start();
}

void WebServerTab::addNumber(QGroupBox* group, const QString& text, int key, const char* helpId, const QString& unit,
	bool restart)
{
	auto& item = manager()->getSettings().get(static_cast<WebServerSettings::Key>(key));

	const int row = nextRow(group);
	auto* label = new QLabel(text, group);
	auto* spin = new QSpinBox(group);
	spin->setRange(item.minMax.min, item.minMax.max);
	spin->setAccessibleName(text);
	spin->setKeyboardTracking(true);
	spin->setMinimumWidth(110);
	auto* unitLabel = new QLabel(unit, group);
	setHelp(label, helpId);
	setHelp(spin, helpId);
	setHelp(unitLabel, helpId);
	auto* grid = groupGrid(group);
	grid->addWidget(label, row, 0);
	grid->addWidget(spin, row, 1);
	grid->addWidget(unitLabel, row, 2, 1, 2);
	numbers.push_back(spin);

	live.addNumber(spin, SettingsManager::WEB_SERVER_ENABLED, [&item] { return item.num(); },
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

	const bool on = enabled->isChecked();
	if(on && !manager()->getUserManager().hasUsers()) {
		// Nobody could log in, so ask for the first account now.
		addAccountNow();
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

	const bool on = allowHttp->isChecked();
	if(on && !prompts().ask(this, tr("Anyone who can see the traffic between a device and this computer can read the "
		"password and everything else sent over HTTP, and use the account. Use this for testing only, and turn it off "
		"afterward.\n\nOpen the HTTP port to other devices?")))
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
	settings.setValue(settings.get(WebServerSettings::TLS_BIND), allowOthers->isChecked() ? anyAddress : "localhost");
	saveWebFiles();
	if(SETTING(WEB_SERVER_ENABLED)) {
		applyServerState();
	}
}

bool WebServerTab::writePort(bool tls, const QString& text) {
	auto value = ss(text);
	dcpp::Util::trim(value);
	auto& settings = manager()->getSettings();
	auto& item = settings.get(tls ? WebServerSettings::TLS_PORT : WebServerSettings::PLAIN_PORT);
	const auto port = std::clamp(dcpp::Util::toInt(value), 0, 65535);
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
	QString text;
	QString print;
	const bool running = web->isRunning();
	if(running) {
		const auto tlsPortNow = web->getTlsPort();
		const auto plainPortNow = web->getPlainPort();
		text = tr("Running");
		if(!tlsPortNow.empty()) {
			text += tr(": HTTPS on port ") + qs(tlsPortNow);
		}
		if(!plainPortNow.empty()) {
			text += (tlsPortNow.empty() ? tr(": HTTP on port ") : tr(", HTTP on port ")) + qs(plainPortNow);
			if(!WebServerManager::isLoopbackBind(web->getSettings().get(WebServerSettings::PLAIN_BIND).str())) {
				text += tr(" (open to other devices, not encrypted)");
			}
		}
		const auto sha = web->getTlsFingerprint();
		if(!sha.empty()) {
			print = tr("Certificate fingerprint (SHA-256): ") + qs(sha);
		}
	} else if(SETTING(WEB_SERVER_ENABLED)) {
		text = tr("Starting, or not running: see the System Log for the reason.");
	} else {
		text = tr("Not running.");
	}

	if(text + print != shownStatus) {
		shownStatus = text + print;
		status->setText(text);
		fingerprint->setText(print.isEmpty() ? QStringLiteral(" ") : print);
	}

	open->setEnabled(running);
}

void WebServerTab::handleOpen() {
	auto* web = manager();
	if(!web->getTlsPort().empty()) {
		linkOpener()(QStringLiteral("https://localhost:") + qs(web->getTlsPort()) + QStringLiteral("/"));
	} else if(!web->getPlainPort().empty()) {
		linkOpener()(QStringLiteral("http://localhost:") + qs(web->getPlainPort()) + QStringLiteral("/"));
	}
}

std::string WebServerTab::selectedAccount() const {
	const auto index = accounts ? accounts->currentIndex() : -1;
	if(index < 0 || static_cast<size_t>(index) >= listedAccounts.size()) {
		return std::string();
	}
	return listedAccounts[static_cast<size_t>(index)].first;
}

void WebServerTab::updateAccounts(const std::string& select) {
	if(!accounts) {
		return;
	}

	std::vector<std::pair<std::string, bool>> users;
	for(const auto& u: manager()->getUserManager().getUsers()) {
		users.emplace_back(u->getUserName(), u->isAdmin());
	}
	std::sort(users.begin(), users.end());

	const auto wanted = select.empty() ? selectedAccount() : select;
	if(users != listedAccounts || !select.empty()) {
		listedAccounts = users;
		{
			QSignalBlocker blocker(accounts);
			accounts->clear();
			int chosen = users.empty() ? -1 : 0;
			for(size_t i = 0; i < users.size(); ++i) {
				accounts->addItem(qs(users[i].first) + (users[i].second ? tr(" (administrator)") : QString()));
				if(users[i].first == wanted) {
					chosen = static_cast<int>(i);
				}
			}
			accounts->setCurrentIndex(chosen);
		}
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
		auto* item = permissions->item(row++);
		const auto state = checked ? Qt::Checked : Qt::Unchecked;
		if(item->checkState() != state) {
			item->setCheckState(state);
		}
	}
	// Without an account there is nobody to give permissions to.
	permissions->setEnabled(user != nullptr);
	loading = false;
}

void WebServerTab::setPermission(int row, bool checked) {
	if(permissions && row >= 0 && row < permissions->count()) {
		permissions->item(row)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
	}
}

void WebServerTab::permissionChanged(QListWidgetItem*) {
	if(loading) {
		return;
	}

	auto& users = manager()->getUserManager();
	const auto user = users.getUser(selectedAccount());
	if(!user) {
		return;
	}

	std::vector<std::string> names;
	bool admin = false;
	int row = 0;
	for(const auto& p: permissionList) {
		if(permissions->item(row++)->checkState() == Qt::Checked) {
			names.push_back(dcpp::web::accessToString(p.access));
			admin = admin || p.access == Access::ADMIN;
		}
	}

	if(users.wouldLeaveNoAdmin(user, admin)) {
		// The list is still handling the click; put the check back and explain once it is done.
		updatePermissions();
		QTimer::singleShot(0, this, [this] {
			prompts().error(this, tr("This is the last administrator. Make another account an administrator first: the "
				"server can't run without."));
		});
		return;
	}

	user->setPermissions(names);
	// As in the web interface: whoever is logged in to the account has to log in again.
	users.updateUser(user, true);
	saveWebFiles();
}

void WebServerTab::addAccountNow() {
	// The server can't run without an administrator, so the first one is made as such. Others start with no permissions,
	// to be checked in the list.
	const auto all = manager()->getUserManager().getUsers();
	const bool admin = std::none_of(all.begin(), all.end(), [](const dcpp::web::WebUserPtr& u) { return u->isAdmin(); });

	const auto values = prompts().password(this, admin ? tr("Add a web server administrator") : tr("Add a web server account"),
		true);
	if(values.size() < 3) {
		return;
	}

	auto name = ss(values[0]);
	dcpp::Util::trim(name);
	if(!WebUser::validateUsername(name)) {
		prompts().error(this, tr("The user name may only have letters, digits and underscores, up to 64 of them."));
		return;
	}
	if(values[1].size() < minPasswordLength) {
		prompts().error(this, tr("The password must have at least %1 characters.").arg(minPasswordLength));
		return;
	}
	if(values[1] != values[2]) {
		prompts().error(this, tr("The two passwords don't match."));
		return;
	}

	auto user = std::make_shared<WebUser>(name, admin);
	{
		Secret secret(values[1]);
		user->setPassword(secret.get());
	}

	if(!manager()->getUserManager().addUser(user)) {
		prompts().error(this, tr("An account with this name exists already."));
		return;
	}

	saveWebFiles();
	updateAccounts(name);
}

void WebServerTab::changePasswordNow() {
	const auto name = selectedAccount();
	auto user = manager()->getUserManager().getUser(name);
	if(!user) {
		return;
	}

	const auto values = prompts().password(this, tr("Change the password of %1").arg(qs(name)), false);
	if(values.size() < 2) {
		return;
	}

	if(values[0].size() < minPasswordLength) {
		prompts().error(this, tr("The password must have at least %1 characters.").arg(minPasswordLength));
		return;
	}
	if(values[0] != values[1]) {
		prompts().error(this, tr("The two passwords don't match."));
		return;
	}

	{
		Secret secret(values[0]);
		user->setPassword(secret.get());
	}

	// The account's sessions end: whoever was logged in with the old password has to log in again.
	manager()->getUserManager().updateUser(user, true);
	saveWebFiles();
}

void WebServerTab::removeAccountNow() {
	const auto name = selectedAccount();
	auto& users = manager()->getUserManager();
	auto user = users.getUser(name);
	if(!user) {
		return;
	}

	if(users.wouldLeaveNoAdmin(user, false)) {
		prompts().error(this, tr("This is the last administrator. Add another one first: the server can't run without."));
		return;
	}

	if(!prompts().ask(this, tr("Remove the account %1? Its sessions end now.").arg(qs(name)))) {
		return;
	}

	users.removeUser(name);
	saveWebFiles();
	updateAccounts();
}

}
