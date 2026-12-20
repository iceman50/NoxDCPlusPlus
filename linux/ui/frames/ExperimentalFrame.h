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

// The Experimental window (View > Experimental): the options NoxDC++ adds, in tabs. Every change applies at once and
// is saved a moment later, and the help of the option with the focus is shown below the tabs.

#pragma once

#include "Frame.h"

#include <memory>
#include <vector>

class QTabWidget;
class QTextBrowser;
class QTimer;

namespace nox {

class ExperimentalTab;
class LiveSettings;

class ExperimentalFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	/** The tabs, in this order. */
	enum Page { Themes, Icons, Emoticons, ChatSharing, Stats, Transfers, PrivateSend, ProtocolLimits, WebServer, Other, PageCount };

	explicit ExperimentalFrame(QWidget* parent = nullptr);
	~ExperimentalFrame() override;

	/** Brings a tab to the front (it is built when it is first shown). */
	void showPage(Page page);
	Page currentPage() const;
	/** A tab, or null when it does not exist (yet) in this version. */
	ExperimentalTab* tab(Page page) const;
	QTabWidget* tabWidget() const { return tabs; }
	QTextBrowser* helpBox() const { return help; }
	LiveSettings& liveSettings() { return *live; }

	/** What the status line says: when the changes were last saved. */
	QString statusText() const { return status; }

	/** The settings may have changed somewhere else (the Settings dialog, a theme): show them again. */
	void refresh();

	/** Saves the changes that wait for the end of the pause. */
	void saveNow();

Q_SIGNALS:
	/** A setting (SettingsManager index) was changed here and has taken effect. */
	void settingApplied(int setting);
	/** The user asks for the definitions of the user matching (the Settings dialog's page for them). */
	void userMatchingRequested();

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void showEvent(QShowEvent* event) override;

private:
	void changed(int setting);
	void watch(QWidget* root);
	void showHelp(const QString& helpId);
	void built(ExperimentalTab* tab);
	void prebuildNext();

	std::unique_ptr<LiveSettings> live;
	QTabWidget* tabs = nullptr;
	QTextBrowser* help = nullptr;
	QTimer* saveTimer = nullptr;
	QTimer* buildTimer = nullptr;
	std::vector<std::pair<Page, ExperimentalTab*>> pages;
	QString status;
	bool savePending = false;
};

}
