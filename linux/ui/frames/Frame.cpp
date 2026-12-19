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

#include "Frame.h"

#include "Convert.h"
#include "Core.h"
#include "settings/HelpViewer.h"
#include "settings/Icons.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QApplication>
#include <QClipboard>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMenu>
#include <QShortcut>
#include <QTreeView>

#include <dcpp/hub/ClientManager.h>

namespace nox {

Frame::Frame(const QString& id, QWidget* parent) : QWidget(parent), id(id) {
	auto* f1 = new QShortcut(QKeySequence(Qt::Key_F1), this);
	f1->setContext(Qt::WidgetWithChildrenShortcut);
	connect(f1, &QShortcut::activated, this, [this] {
		if(help) {
			showHelp(this, QString::fromLatin1(help));
		}
	});
}

void Frame::setTitle(const QString& text) {
	if(text != titleText) {
		titleText = text;
		Q_EMIT titleChanged();
	}
}

void addCopyMenu(QMenu* menu, QAbstractItemView* view) {
	auto* selection = view->selectionModel();
	if(!selection || selection->selectedRows().isEmpty()) {
		return;
	}
	menu->addSeparator();
	auto* copy = menu->addMenu(QObject::tr("Copy"));
	auto* model = view->model();

	QVector<int> order;
	if(auto* tree = qobject_cast<QTreeView*>(view)) {
		for(int visual = 0; visual < tree->header()->count(); ++visual) {
			const int column = tree->header()->logicalIndex(visual);
			if(!tree->isColumnHidden(column)) {
				order.push_back(column);
			}
		}
	} else {
		for(int column = 0; column < model->columnCount(); ++column) {
			order.push_back(column);
		}
	}
	auto rows = [view]() {
		auto list = view->selectionModel()->selectedRows();
		std::sort(list.begin(), list.end(), [view](const QModelIndex& a, const QModelIndex& b) {
			return view->visualRect(a).top() < view->visualRect(b).top();
		});
		return list;
	};
	for(const int column : order) {
		copy->addAction(model->headerData(column, Qt::Horizontal).toString(), [=] {
			QStringList lines;
			for(const auto& row : rows()) {
				lines << model->index(row.row(), column, row.parent()).data().toString();
			}
			QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
		});
	}
	copy->addSeparator();
	copy->addAction(QObject::tr("All columns"), [=] {
		QStringList blocks;
		for(const auto& row : rows()) {
			QStringList lines;
			for(const int column : order) {
				lines << QObject::tr("%1: %2").arg(model->headerData(column, Qt::Horizontal).toString(),
					model->index(row.row(), column, row.parent()).data().toString());
			}
			blocks << lines.join(QLatin1Char('\n'));
		}
		QApplication::clipboard()->setText(blocks.join(QStringLiteral("\n\n")));
	});
}

HubStatus hubStatus(const QString& url) {
	HubStatus status;
	auto* clients = dcpp::ClientManager::getInstance();
	const auto address = ss(url);
	// This checks if the hub is opened at all, but does not say whether it is connected or not.
	if(clients->isConnected(address)) {
		// This checks the actual connection to the hub.
		if(clients->isHubConnected(address)) {
			status.text = QObject::tr("Connected");
			status.icon = resIcon("HubOn");
		} else {
			status.text = QObject::tr("Disconnected");
			status.icon = resIcon("HubOff");
		}
	}
	return status;
}

} // namespace nox
