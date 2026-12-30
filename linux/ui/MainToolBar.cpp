/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "MainToolBar.h"

#include "settings/HelpViewer.h"
#include "settings/SettingsPage.h"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace nox {

namespace {

const int idRole = Qt::UserRole;

/** The dialog of the customizing: the buttons that are left on the one side, the toolbar on the other, with the buttons
between them to add, remove and move. */
class CustomizeDialog : public QDialog {
public:
	/** `known` are the ids of the buttons there are, with their `texts` and `icons` in the same order; `chosen` is what is on
	the toolbar now and `defaults` what "Reset" goes back to. */
	CustomizeDialog(QWidget* parent, const QStringList& known, const QStringList& texts, const QVector<QIcon>& icons, const QStringList& chosen, const QStringList& defaults) :
		QDialog(parent), known(known), texts(texts), icons(icons), defaults(defaults)
	{
		setWindowTitle(tr("Customize the toolbar"));
		setObjectName(QStringLiteral("customizeToolbar"));
		setHelp(this, "IDH_CUSTOMIZE_TB");

		left = new QListWidget(this);
		left->setAccessibleName(tr("Available buttons"));
		left->setObjectName(QStringLiteral("available"));
		left->setSelectionMode(QAbstractItemView::SingleSelection);
		right = new QListWidget(this);
		right->setAccessibleName(tr("Buttons on the toolbar"));
		right->setObjectName(QStringLiteral("chosen"));
		right->setSelectionMode(QAbstractItemView::SingleSelection);

		auto* add = new QPushButton(tr("&Add >>"), this);
		add->setObjectName(QStringLiteral("addButton"));
		auto* remove = new QPushButton(tr("<< &Remove"), this);
		remove->setObjectName(QStringLiteral("removeButton"));
		auto* separator = new QPushButton(tr("Add a &separator"), this);
		separator->setObjectName(QStringLiteral("separatorButton"));
		auto* up = new QPushButton(tr("Move &Up"), this);
		up->setObjectName(QStringLiteral("upButton"));
		auto* down = new QPushButton(tr("Move &Down"), this);
		down->setObjectName(QStringLiteral("downButton"));
		auto* reset = new QPushButton(tr("Re&set"), this);
		reset->setObjectName(QStringLiteral("resetButton"));

		connect(add, &QPushButton::clicked, this, [this] { addSelected(); });
		connect(left, &QListWidget::itemDoubleClicked, this, [this] { addSelected(); });
		connect(remove, &QPushButton::clicked, this, [this] { removeSelected(); });
		connect(right, &QListWidget::itemDoubleClicked, this, [this] { removeSelected(); });
		connect(separator, &QPushButton::clicked, this, [this] { insertAtSelection(makeItem(QString())); });
		connect(up, &QPushButton::clicked, this, [this] { move(-1); });
		connect(down, &QPushButton::clicked, this, [this] { move(1); });
		connect(reset, &QPushButton::clicked, this, [this] { fill(this->defaults); });

		auto* middle = new QVBoxLayout;
		middle->addStretch();
		middle->addWidget(add);
		middle->addWidget(remove);
		middle->addWidget(separator);
		middle->addSpacing(12);
		middle->addWidget(up);
		middle->addWidget(down);
		middle->addSpacing(12);
		middle->addWidget(reset);
		middle->addStretch();

		auto* leftColumn = new QVBoxLayout;
		leftColumn->addWidget(new QLabel(tr("Available buttons:"), this));
		leftColumn->addWidget(left);
		auto* rightColumn = new QVBoxLayout;
		rightColumn->addWidget(new QLabel(tr("Buttons on the toolbar:"), this));
		rightColumn->addWidget(right);
		auto* lists = new QHBoxLayout;
		lists->addLayout(leftColumn);
		lists->addLayout(middle);
		lists->addLayout(rightColumn);

		auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Help, this);
		connect(buttons, &QDialogButtonBox::helpRequested, this, [this] { showHelp(this, QStringLiteral("IDH_CUSTOMIZE_TB")); });
		connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
		connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

		auto* layout = new QVBoxLayout(this);
		layout->addLayout(lists);
		layout->addWidget(buttons);
		resize(560, 420);

		fill(chosen);
	}

	/** The ids on the toolbar side, in order ("" for a separator). */
	QStringList result() const {
		QStringList ids;
		for(int i = 0; i < right->count(); ++i) {
			ids << right->item(i)->data(idRole).toString();
		}
		return ids;
	}

private:
	QListWidgetItem* makeItem(const QString& id) const {
		auto* item = new QListWidgetItem;
		item->setData(idRole, id);
		if(id.isEmpty()) {
			item->setText(tr("-------- separator --------"));
			item->setTextAlignment(Qt::AlignCenter);
		} else {
			const int index = known.indexOf(id);
			item->setText(index >= 0 ? texts.at(index) : id);
			if(index >= 0) {
				item->setIcon(icons.at(index));
			}
		}
		return item;
	}

	void fill(const QStringList& chosen) {
		left->clear();
		right->clear();
		QStringList used;
		for(const auto& id: chosen) {
			if(id.isEmpty() || known.contains(id)) {
				right->addItem(makeItem(id));
				used << id;
			}
		}
		for(const auto& id: known) {
			if(!used.contains(id)) {
				left->addItem(makeItem(id));
			}
		}
	}

	void insertAtSelection(QListWidgetItem* item) {
		const int row = right->currentRow();
		const int at = row < 0 ? right->count() : row + 1;
		right->insertItem(at, item);
		right->setCurrentRow(at);
	}

	void addSelected() {
		const int row = left->currentRow();
		if(row < 0) {
			return;
		}
		const auto id = left->item(row)->data(idRole).toString();
		delete left->takeItem(row);
		insertAtSelection(makeItem(id));
	}

	void removeSelected() {
		const int row = right->currentRow();
		if(row < 0) {
			return;
		}
		const auto id = right->item(row)->data(idRole).toString();
		delete right->takeItem(row);
		if(!id.isEmpty()) {
			// Back among the available ones, where it is in the order of the buttons.
			int at = 0;
			while(at < left->count() && known.indexOf(left->item(at)->data(idRole).toString()) < known.indexOf(id)) {
				++at;
			}
			left->insertItem(at, makeItem(id));
		}
	}

	void move(int by) {
		const int row = right->currentRow();
		const int to = row + by;
		if(row < 0 || to < 0 || to >= right->count()) {
			return;
		}
		auto* item = right->takeItem(row);
		right->insertItem(to, item);
		right->setCurrentRow(to);
	}

	QListWidget* left = nullptr;
	QListWidget* right = nullptr;
	QStringList known;
	QStringList texts;
	QVector<QIcon> icons;
	QStringList defaults;
};

} // namespace

MainToolBar::MainToolBar(QWidget* parent) : QToolBar(parent) {
	setObjectName(QStringLiteral("toolbar"));
	setAccessibleName(tr("Toolbar"));
	setMovable(false);
	setFloatable(false);
	setToolButtonStyle(Qt::ToolButtonIconOnly);
	setContextMenuPolicy(Qt::DefaultContextMenu);
}

void MainToolBar::addButton(const QString& id, const QIcon& icon, const QString& text, std::function<void ()> action, bool checkable, std::function<void (QMenu*)> fillMenu) {
	Button button;
	button.id = id;
	button.text = text;
	button.icon = icon;
	button.action = new QAction(icon, text, this);
	button.action->setToolTip(text);
	button.action->setCheckable(checkable);
	button.dropDown = static_cast<bool>(fillMenu);
	button.menuOnly = fillMenu && !action;
	connect(button.action, &QAction::triggered, this, [this, action, id](bool) {
		if(action) {
			action();
		}
		// A click turned the button over; what the window says (setButtonChecked) is what counts.
		if(auto* self = buttonAction(id); self && self->isCheckable()) {
			self->setChecked(self->property("open").toBool());
		}
	});
	if(fillMenu) {
		auto* menu = new QMenu(this);
		connect(menu, &QMenu::aboutToShow, menu, [menu, fillMenu] {
			menu->clear();
			// The submenus that the last filling made are children of the menu: they go with what they were made for.
			qDeleteAll(menu->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly));
			fillMenu(menu);
		});
		button.action->setMenu(menu);
	}
	all.push_back(button);
}

const MainToolBar::Button* MainToolBar::find(const QString& id) const {
	for(const auto& button: all) {
		if(button.id == id) {
			return &button;
		}
	}
	return nullptr;
}

QAction* MainToolBar::buttonAction(const QString& id) const {
	const auto* button = find(id);
	return button ? button->action : nullptr;
}

void MainToolBar::setButtonHelp(const QString& id, const char* help) {
	if(auto* action = buttonAction(id)) {
		setHelp(action, help);
	}
}

QStringList MainToolBar::buttons() const {
	QStringList ids;
	for(const auto& button: all) {
		ids << button.id;
	}
	return ids;
}

void MainToolBar::setLayout(const QStringList& list) {
	tokens = list;

	// What is shown: the buttons there are, and separators only between them.
	QStringList display;
	for(const auto& token: list) {
		if(token.isEmpty()) {
			if(!display.isEmpty() && !display.last().isEmpty()) {
				display << QString();
			}
		} else if(find(token)) {
			display << token;
		}
	}
	while(!display.isEmpty() && display.last().isEmpty()) {
		display.removeLast();
	}

	clear();
	qDeleteAll(separators);
	separators.clear();
	for(const auto& token: display) {
		if(token.isEmpty()) {
			separators.push_back(addSeparator());
			continue;
		}
		auto* action = find(token)->action;
		addAction(action);
		if(find(token)->dropDown) {
			if(auto* widget = qobject_cast<QToolButton*>(widgetForAction(action))) {
				widget->setPopupMode(find(token)->menuOnly ? QToolButton::InstantPopup : QToolButton::MenuButtonPopup);
			}
		}
	}
}

QStringList MainToolBar::shown() const {
	QStringList list;
	for(auto* action: actions()) {
		if(action->isSeparator()) {
			list << QString();
			continue;
		}
		for(const auto& button: all) {
			if(button.action == action) {
				list << button.id;
				break;
			}
		}
	}
	return list;
}

void MainToolBar::setButtonChecked(const QString& id, bool checked) {
	if(auto* action = buttonAction(id)) {
		action->setProperty("open", checked);
		action->setChecked(checked);
	}
}

bool MainToolBar::isButtonChecked(const QString& id) const {
	auto* action = buttonAction(id);
	return action && action->isChecked();
}

QStringList MainToolBar::mergeUnknown(const QStringList& previous, const QStringList& chosen, const QStringList& known) {
	QStringList result = chosen;
	QString before;
	for(const auto& token: previous) {
		if(token.isEmpty()) {
			continue;
		}
		if(known.contains(token)) {
			before = token;
			continue;
		}
		// An id of a button this program has not: it stays after the button that was in front of it.
		int at = 0;
		if(!before.isEmpty()) {
			const int index = result.indexOf(before);
			at = index < 0 ? result.size() : index + 1;
		}
		result.insert(at, token);
		before = token;
	}
	return result;
}

void MainToolBar::customize() {
	QStringList texts;
	QVector<QIcon> icons;
	for(const auto& button: all) {
		texts << button.text;
		icons << button.icon;
	}
	// The dialog starts from what is shown (the separators that are left out are not there).
	const auto chosen = shown();
	CustomizeDialog dialog(this, buttons(), texts, icons, chosen, defaultTokens);
	if(dialog.exec() != QDialog::Accepted || dialog.result() == chosen) {
		return;
	}
	setLayout(mergeUnknown(tokens, dialog.result(), buttons()));
	Q_EMIT customized();
}

void MainToolBar::contextMenuEvent(QContextMenuEvent* event) {
	Q_EMIT menuRequested(event->globalPos());
	event->accept();
}

void MainToolBar::mouseDoubleClickEvent(QMouseEvent* event) {
	if(!actionAt(event->position().toPoint())) {
		customize();
		event->accept();
		return;
	}
	QToolBar::mouseDoubleClickEvent(event);
}

} // namespace nox
