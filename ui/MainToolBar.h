/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The toolbar of the main window (the toolbar of the older Windows program): buttons for the windows and the things to do,
// in a layout the user chooses. The layout is a list of the ids of the buttons, where an empty one is a separator; an
// id that no button has is kept in it (a button of a window that this program does not have yet), but not shown.

#pragma once

#include <functional>

#include <QHash>
#include <QIcon>
#include <QStringList>
#include <QToolBar>
#include <QVector>

class QAction;
class QMenu;

namespace nox {

class MainToolBar : public QToolBar {
	Q_OBJECT

public:
	explicit MainToolBar(QWidget* parent = nullptr);

	/** Adds a button that can be shown. `checkable` is for the button of a window that exists once: it is down while
	the window is open (see setButtonChecked). `fillMenu` makes the button a drop-down one: the menu it is given is
	filled each time before it is shown; with no `action` a click on the button shows the menu, too. */
	void addButton(const QString& id, const QIcon& icon, const QString& text, std::function<void ()> action, bool checkable = false, std::function<void (QMenu*)> fillMenu = nullptr);
	/** The layout the "Reset" of the customizing goes back to. */
	void setDefaultLayout(const QStringList& tokens) { defaultTokens = tokens; }

	/** Shows the buttons of the layout (the ids of buttons; "" is a separator). Separators at the ends and next to each
	other are left out. */
	void setLayout(const QStringList& tokens);
	/** The layout as it was set (with the ids that no button has). */
	QStringList layout() const { return tokens; }
	/** What is shown now, in the order: the ids of the buttons and "" for the separators. */
	QStringList shown() const;
	/** The ids of all the buttons there are. */
	QStringList buttons() const;
	QAction* buttonAction(const QString& id) const;
	/** The help of a button (IDH_...). */
	void setButtonHelp(const QString& id, const char* help);
	void setButtonChecked(const QString& id, bool checked);
	bool isButtonChecked(const QString& id) const;

	/** Opens the dialog that changes the layout; `customized()` is emitted when it is accepted with a change. */
	void customize();
	/** What the layout becomes when a dialog leaves `chosen` of what it could show: the ids that no button has stay
	where they were (after the id that was in front of them). */
	static QStringList mergeUnknown(const QStringList& previous, const QStringList& chosen, const QStringList& known);

Q_SIGNALS:
	void customized();
	/** The right button was pressed on the toolbar. */
	void menuRequested(const QPoint& globalPosition);

protected:
	void contextMenuEvent(QContextMenuEvent* event) override;
	void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
	struct Button {
		QString id;
		QString text;
		QIcon icon;
		QAction* action = nullptr;
		bool dropDown = false;
		bool menuOnly = false;
	};
	const Button* find(const QString& id) const;

	QVector<Button> all;
	QStringList tokens;
	QStringList defaultTokens;
	QVector<QAction*> separators;
};

} // namespace nox
