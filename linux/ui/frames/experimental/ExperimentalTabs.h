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

// The tabs of the Experimental window that hold plain options (win32/frames/experimental/ExperimentalTabs).

#pragma once

#include "ExperimentalTab.h"

#include <QStringList>

#include <functional>

class QCheckBox;
class QLabel;
class QPushButton;
class QTreeWidget;

namespace nox {

/** Rich text and temporary shares in chats, the ignored users' file list and the temporary shares that are active. */
class ChatSharingTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit ChatSharingTab(LiveSettings& live, QWidget* parent = nullptr);

	void refresh() override;

	QTreeWidget* tempShares() const { return list; }
	QPushButton* removeButton() const { return remove; }
	QPushButton* clearButton() const { return clear; }
	/** Removes the selected shares, or all of them (without asking). */
	void removeSelected();
	void clearAll();
	/** The magnet link of the selected share, or an empty string. */
	QString selectedMagnet() const;

protected:
	void build() override;

private:
	void selectionChanged();
	void contextMenu(const QPoint& at);

	QTreeWidget* list = nullptr;
	QLabel* summary = nullptr;
	QPushButton* remove = nullptr;
	QPushButton* clear = nullptr;
	/** What the list shows, so that it is filled again only when a row changed (the selection stays). */
	QList<QStringList> listed;
	bool filled = false;
};

/** File lists, multi-connection transfers, hashing and the hash database. */
class TransfersTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit TransfersTab(LiveSettings& live, QWidget* parent = nullptr);

	QLabel* hashStatus() const { return status; }
	QList<QPushButton*> hashButtons() const { return buttons; }
	bool maintenanceRunning() const { return running; }

protected:
	void build() override;

private:
	enum Task { Verify, FullCheck, Optimize, Compact };
	void start(Task task);
	void finished(bool ok, const QString& error, const QString& success, const QString& failure);

	QLabel* status = nullptr;
	QList<QPushButton*> buttons;
	bool running = false;
};

/** Private Send and the key exchange of private chats. */
class PrivateSendTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit PrivateSendTab(LiveSettings& live, QWidget* parent = nullptr);

protected:
	void build() override;
};

/** Reconnect delays, hub authentication, NMDC encoding, LAN peers and the protocol resource limits. */
class ProtocolLimitsTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit ProtocolLimitsTab(LiveSettings& live, QWidget* parent = nullptr);

protected:
	void build() override;
};

/** The offline message outbox, the hub user icon size, the System Log's length, the country database and the password
 * lock. */
class OtherTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit OtherTab(LiveSettings& live, QWidget* parent = nullptr);

	void refresh() override;

	/** What the lock dialogs ask and say. The real ones are the settings dialogs' password boxes and a message box; a
	 * test replaces them. `ask` shows the title and a password box for each label and returns what they hold (nothing
	 * when canceled). */
	struct Prompts {
		std::function<QStringList (QWidget* parent, const QString& title, const QStringList& labels)> ask;
		std::function<void (QWidget* parent, const QString& text)> error;
	};
	static void setPrompts(Prompts prompts);

	QLabel* lockStateLabel() const { return lockState; }
	QPushButton* lockSetButton() const { return lockSet; }
	QPushButton* lockRemoveButton() const { return lockRemove; }
	/** "Lock when minimized", "Lock when it starts" and "Ask for the lock password before exiting". */
	QList<QCheckBox*> lockOptionBoxes() const { return lockOptions; }

protected:
	void build() override;

private:
	void setLockPassword();
	void removeLockPassword();
	void showLockError(const QString& text);
	void updateLockControls();

	QLabel* lockState = nullptr;
	QPushButton* lockSet = nullptr;
	QPushButton* lockRemove = nullptr;
	QList<QCheckBox*> lockOptions;
};

}
