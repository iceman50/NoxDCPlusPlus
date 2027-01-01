/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The settings dialog, made like the one of the older Windows program: a tree of
// pages on the left; on the right the page, the help of the field that has the focus, and the buttons.

#pragma once

#include <QDialog>

#include <functional>
#include <vector>

class QScrollArea;
class QStackedWidget;
class QTextBrowser;
class QTreeWidget;
class QTreeWidgetItem;

namespace nox {

class SettingsPage;

class SettingsDialog : public QDialog {
	Q_OBJECT

public:
	explicit SettingsDialog(QWidget* parent = nullptr);
	~SettingsDialog() override;

	/** Add a page to the tree (under `parent`, or at the top): see Pages.cpp for the pages of the dialog. */
	QTreeWidgetItem* addPage(const QString& name, const QString& title, const char* icon,
		std::function<SettingsPage* (QWidget*)> create, QTreeWidgetItem* parent);

	/** Go to the page of that name now (a page can send the user to another one). */
	void activatePage(const QString& name);

	/** Open on the page of that name (the class names, "GeneralPage") instead of the last one used. */
	void setInitialPage(const QString& name);

	/** The tree is as wide as its longest title needs (never narrower than the 170 pixels of the older Windows dialog), so it has no bar
	to scroll to the side. */
	int treeWidth() const;
	bool treeScrollsSideways() const;
	/** The page in front has a bar to scroll to the side: it needs more room than the screen has. */
	bool pageScrollsSideways() const;
	/** How wide the frame drawn round the dialog is. */
	static constexpr int borderWidth = 2;

	// What the self-test looks at.
	int pageCount() const { return static_cast<int>(pages.size()); }
	QString pageName(int index) const;
	QString pageTitle(int index) const;
	void selectPage(int index);
	int currentIndex() const;
	SettingsPage* page(int index); // creates it if it isn't yet
	QString helpBoxText() const;
	QString helpBoxHtml() const;
	QStringList treeTitles() const;

	void done(int result) override;

	/** Ends the dialog as OK and asks for the Experimental window (at one of its tabs, the ExperimentalFrame::Page numbers). */
	void closeAndOpenExperimental(int page = 0);
	bool experimentalWindowRequested() const { return openExperimental; }
	int experimentalPage() const { return experimentalTab; }
	/** The same for the window of the plugins that can be downloaded. */
	void closeAndOpenPluginBrowser();
	bool pluginBrowserRequested() const { return openPluginBrowser; }

protected:
	void showEvent(QShowEvent* event) override;
	void paintEvent(QPaintEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;
	void changeEvent(QEvent* event) override;
	bool eventFilter(QObject* watched, QEvent* event) override;

private Q_SLOTS:
	void handleSelectionChanged();
	void handleHelp();

private:
	struct PageInfo {
		QString name;
		QString title;
		QString icon;
		QTreeWidgetItem* item;
		std::function<SettingsPage* (QWidget*)> create;
		SettingsPage* page;
		QScrollArea* scroll;
	};

	SettingsPage* ensurePage(PageInfo& info);
	void watch(QWidget* root);
	void showHelp(const QString& id);
	void updateTitle();
	void cycle(bool backwards);
	void fitTree();
	/** Makes the dialog wider when the page needs it, as far as the screen allows. */
	void makeRoom(const PageInfo& info);
	void write();

	QTreeWidget* tree;
	QStackedWidget* stack;
	QTextBrowser* help;
	std::vector<PageInfo> pages;
	int current;
	QString initialPage;
	bool shown = false;
	/** The width makeRoom() has given the dialog. */
	int widened = 0;
	bool openExperimental = false;
	bool openPluginBrowser = false;
	int experimentalTab = 0;
};

}
