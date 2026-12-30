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

// The password lock and the exit questions of the main window (win32/MainWindow.cpp: lock, unlock, tryUnlock, runUnlocked,
// confirmExit). While the client is locked the menus, the toolbars, the tabs, the transfers and the status bar are gone, and a
// panel asks for the lock password; nothing of the program can be reached, and what the program does meanwhile (balloons,
// links that arrive) waits for the unlock or says nothing of its content.

#include "Core.h"
#include "MainWindow.h"

#include "Convert.h"
#include "LockPanel.h"
#include "LockPassword.h"
#include "MainToolBar.h"
#include "Platform.h"
#include "settings/Dialogs.h"
#ifdef Q_OS_WIN
#include "win/Taskbar.h"
#endif

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QGuiApplication>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>

#include <dcpp/core/version.h>
#include <dcpp/settings/SettingsManager.h>

namespace nox {

using dcpp::SettingsManager;

bool MainWindow::lock() {
	if(locked) {
		return true;
	}
	if(closing || !lockpassword::isSet()) {
		return false;
	}
	if(QApplication::activeModalWidget()) {
		// A dialog is open and has the keyboard; the client locks as soon as it is closed.
		if(!lockPending) {
			lockPending = true;
			QTimer::singleShot(200, this, &MainWindow::lockWhenFree);
		}
		return true;
	}
	lockPending = false;

	// Set first: hiding the transfers must not look like the user's choice (see the setting's handler).
	locked = true;
	menuTemporary = false;
	altAlone = false;

	// The shortcuts of the menus belong to the window as well (so that they work with the menu bar hidden); nothing of that
	// may work now.
	lockedActions = actions();
	for(auto* action: lockedActions) {
		removeAction(action);
	}
	for(QWidget* widget: { static_cast<QWidget*>(menuBar()), static_cast<QWidget*>(toolbar), static_cast<QWidget*>(themeBar),
		static_cast<QWidget*>(statusBar()), static_cast<QWidget*>(transfersDock) })
	{
		if(widget) {
			widget->hide();
			widget->setEnabled(false);
		}
	}
	tabs->setEnabled(false);

	lockWidget->reset();
	centralStack->setCurrentWidget(lockWidget);
	// The caption shows on the taskbar and in the window lists; it does not name the hub or the user in view.
	setWindowTitle(tr("NoxDC++ - Locked"));
	platform::hideContents(this, true);
#ifdef Q_OS_WIN
	if(taskbar) {
		taskbar->setLocked(true);
	}
#endif
	// Taking the focus would activate a window that is hidden or in the background; the panel takes it when the window is
	// next activated.
	if(isActiveWindow()) {
		lockWidget->focusPassword();
	}
	if(isVisible() && !isMinimized()) {
		// The panel is painted now: when the window is minimized next, what is kept of it is what was painted last.
		QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
		repaint();
	}
	return true;
}

void MainWindow::lockWhenFree() {
	if(!lockPending) {
		return;
	}
	if(QApplication::activeModalWidget()) {
		QTimer::singleShot(200, this, &MainWindow::lockWhenFree);
		return;
	}
	lockPending = false;
	lock();
}

void MainWindow::tryUnlock() {
	if(!locked) {
		return;
	}
	const auto password = lockWidget->takePassword();
	if(!lockpassword::matches(password)) {
		lockWidget->showError(tr("Wrong password. Try again."));
		return;
	}
	unlock();
}

void MainWindow::unlock() {
	if(!locked) {
		return;
	}
	auto* settings = SettingsManager::getInstance();

	lockWidget->reset();
	centralStack->setCurrentWidget(tabs);
	tabs->setEnabled(true);
	// What the View menu chose is a setting, which says what comes back.
	menuBar()->setEnabled(true);
	menuBar()->setVisible(settings->get(SettingsManager::SHOW_MENU_BAR));
	for(auto* bar: { static_cast<QToolBar*>(toolbar), themeBar }) {
		if(bar) {
			bar->setEnabled(true);
			bar->setVisible(settings->get(SettingsManager::SHOW_TOOLBAR));
		}
	}
	statusBar()->setEnabled(true);
	statusBar()->setVisible(settings->get(SettingsManager::SHOW_STATUSBAR));
	transfersDock->setEnabled(true);
	transfersDock->setVisible(settings->get(SettingsManager::SHOW_TRANSFERVIEW));
	addActions(lockedActions);
	lockedActions.clear();
	locked = false;
	platform::hideContents(this, false);
#ifdef Q_OS_WIN
	if(taskbar) {
		taskbar->setLocked(false);
	}
#endif

	// The title, and what was in front has been seen now.
	onCurrentChanged();
	if(auto* page = tabs->currentWidget()) {
		page->setFocus();
	}

	// Balloon clicks and links that came while the client was locked.
	auto held = std::move(afterUnlock);
	afterUnlock.clear();
	for(auto& action: held) {
		QTimer::singleShot(0, this, std::move(action));
	}
}

void MainWindow::runUnlocked(std::function<void ()> f) {
	if(!locked) {
		f();
		return;
	}
	// Keep the most recent ones; a long lock should not open dozens of windows at once.
	static const size_t maxHeld = 16;
	if(afterUnlock.size() >= maxHeld) {
		afterUnlock.erase(afterUnlock.begin());
	}
	afterUnlock.push_back(std::move(f));
}

void MainWindow::closeNow() {
	exitWithoutAsking = true;
	close();
	// Not closed (the window ignored it for another reason): the questions are asked again next time.
	exitWithoutAsking = false;
}

bool MainWindow::confirmExit() {
	// The session ends, or the program was told to end: nothing can be asked.
	if(exitWithoutAsking || qGuiApp->isSavingSession()) {
		return true;
	}
	auto* settings = SettingsManager::getInstance();
	const auto title = QStringLiteral(APPNAME);

	if(settings->get(SettingsManager::LOCK_PASSWORD_TO_EXIT) && lockpassword::isSet()) {
		// The question is centered on the main window; bring that back from the tray first.
		if(isMinimized() || !isVisible()) {
			restoreFromTray();
		}
		QString password;
		bool given = false;
		if(exitPrompts.password) {
			password = exitPrompts.password(this);
			given = !password.isNull();
		} else {
			ParamDialog dialog(this, tr("Exit NoxDC++"), tr("Lock password"), QString(), true);
			if(dialog.exec() == QDialog::Accepted) {
				password = dialog.value();
				given = true;
			}
		}
		if(!given) {
			return false;
		}
		const bool match = lockpassword::matches(password);
		if(!match) {
			if(exitPrompts.wrongPassword) {
				exitPrompts.wrongPassword(this);
			} else {
				QMessageBox::warning(this, title, tr("Wrong password. NoxDC++ keeps running."));
			}
		}
		return match;
	}

	// An import closes the program too, and has been confirmed already.
	if(!importFolder.isEmpty() || !settings->get(SettingsManager::CONFIRM_EXIT)) {
		return true;
	}
	if(exitPrompts.reallyExit) {
		return exitPrompts.reallyExit(this);
	}
	return QMessageBox::question(this, title, tr("Really exit?"), QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes;
}

} // namespace nox
