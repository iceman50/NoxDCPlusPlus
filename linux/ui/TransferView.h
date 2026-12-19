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

// The list of what is going on between us and other clients (win32/TransferView): a row for each file that is
// downloaded or uploaded, with a row for each user under it when there are several, and the direct chat channels.

#pragma once

#include <QSet>
#include <QString>
#include <QWidget>

#include <memory>
#include <vector>

class QMenu;
class QTreeView;

namespace nox {

struct TransferUpdate;
class TransferModel;
class TransferProxy;
struct TransferItem;
struct TransferRow;

class TransferView : public QWidget {
	Q_OBJECT

public:
	explicit TransferView(QWidget* parent = nullptr);
	~TransferView() override;

	/** Applies what the core says (the listener of the core calls these, one by one in the order of the events).
	A connection or a transfer that is new; one that changed; many that changed at once (a tick); one that went. */
	void added(const TransferUpdate& update);
	void updated(const TransferUpdate& update);
	void updatedMany(const std::vector<TransferUpdate>& updates);
	void removed(const TransferUpdate& update);

	QTreeView* view() const { return list; }
	/** The rows of the first level, and what a row says in a column (the child rows when `parent` is a row of the first level). */
	int rowCount() const;
	/** The menu the right button gives on the chosen rows (null when none is chosen); the caller deletes it. */
	QMenu* makeMenu();
	/** Looks the country of the addresses up again (the country format or the database changed). */
	void refreshCountries();

public Q_SLOTS:
	void disconnectSelected();
	void forceSelected();
	void removeSelectedFromQueue();
	void setPriority(int priority);

Q_SIGNALS:
	void privateChatRequested(const QString& cid, const QString& hub, const QString& nick);
	void searchRequested(const QString& text, int type, const QString& hub);

private:
	class Listener;
	friend class Listener;

	void contextMenu(const QPoint& position);
	void doubleClicked();
	void flush();
	void addConn(const TransferUpdate& update);
	void updateConn(const TransferUpdate& update);
	void removeConn(const TransferUpdate& update);
	void addHttp(const TransferUpdate& update);
	void updateHttp(const TransferUpdate& update);
	void removeHttp(const TransferUpdate& update);
	std::vector<TransferRow*> selectedItems() const;

	QTreeView* list;
	TransferModel* model;
	TransferProxy* proxy;
	QSet<TransferItem*> pending;
	std::unique_ptr<Listener> listener;
};

} // namespace nox
