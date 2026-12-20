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

// The web server tab of the Experimental window: the server's switch and ports, the accounts that may log in and what each
// may do, and the limits of the web interface (win32/frames/experimental/WebServerTab).

#pragma once

#include "ExperimentalTab.h"

#include <QStringList>

#include <functional>
#include <string>
#include <utility>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSpinBox;
class QTimer;

namespace nox {

class WebServerTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit WebServerTab(LiveSettings& live, QWidget* parent = nullptr);

	void refresh() override;

	/** What opens the address of the server ("Open in the browser"); the system's browser unless a test says otherwise. */
	static void setLinkOpener(std::function<void (const QString& address)> opener);

	/** The window's own message boxes and password dialogs are made by these, so a test can answer them. */
	struct Prompts {
		/** The user name and the password, twice (empty when the dialog was canceled). */
		std::function<QStringList (QWidget* parent, const QString& title, bool withName)> password;
		/** A question with Yes and No; true for Yes. */
		std::function<bool (QWidget* parent, const QString& text)> ask;
		/** A message with OK. */
		std::function<void (QWidget* parent, const QString& text)> error;
	};
	/** Replace what is set (a test answers the dialogs); with nothing set, the real dialogs are back. */
	static void setPrompts(Prompts prompts);

	QCheckBox* enabledBox() const { return enabled; }
	QLineEdit* tlsPortBox() const { return tlsPort; }
	QLineEdit* httpPortBox() const { return httpPort; }
	QCheckBox* allowOthersBox() const { return allowOthers; }
	QCheckBox* allowHttpBox() const { return allowHttp; }
	QLabel* statusLabel() const { return status; }
	QLabel* fingerprintLabel() const { return fingerprint; }
	QPushButton* openButton() const { return open; }
	QComboBox* accountBox() const { return accounts; }
	QListWidget* permissionBox() const { return permissions; }
	QPushButton* addAccountButton() const { return addAccount; }
	QPushButton* changePasswordButton() const { return changePassword; }
	QPushButton* removeAccountButton() const { return removeAccount; }
	/** The number fields in the order they are shown. */
	const std::vector<QSpinBox*>& numberBoxes() const { return numbers; }

	/** What the buttons do (they ask through the prompts). */
	void addAccountNow();
	void changePasswordNow();
	void removeAccountNow();
	/** Check or uncheck a permission of the chosen account, as a click on its check box does. */
	void setPermission(int row, bool checked);

protected:
	void build() override;

private:
	void addNumber(QGroupBox* group, const QString& text, int key, const char* helpId, const QString& unit, bool restart = false);
	void updateBindChecks();
	void updateStatus();
	void updateAccounts(const std::string& select = std::string());
	void updatePermissions();
	void permissionChanged(QListWidgetItem* item);
	std::string selectedAccount() const;
	bool writePort(bool tls, const QString& text);
	void saveWebFiles();
	void applyServerState();
	void handleEnabled();
	void handleAllowHttp();
	void handleAllowOthers();
	void handleOpen();

	QCheckBox* enabled = nullptr;
	QLineEdit* tlsPort = nullptr;
	QLineEdit* httpPort = nullptr;
	QCheckBox* allowOthers = nullptr;
	QCheckBox* allowHttp = nullptr;
	QLabel* status = nullptr;
	QLabel* fingerprint = nullptr;
	QPushButton* open = nullptr;
	QComboBox* accounts = nullptr;
	QListWidget* permissions = nullptr;
	QPushButton* addAccount = nullptr;
	QPushButton* changePassword = nullptr;
	QPushButton* removeAccount = nullptr;
	QTimer* timer = nullptr;
	std::vector<QSpinBox*> numbers;
	/** The accounts the list shows (name, administrator), so it is filled again only when they changed. */
	std::vector<std::pair<std::string, bool>> listedAccounts;
	QString shownStatus;
	/** The controls are being filled in, not clicked. */
	bool loading = false;
};

}
