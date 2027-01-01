/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The plugins that can be downloaded: those of a list on the web (dcpp/plugins/PluginCatalog.h), that of NoxDC++ or one that the
// user has added. Nothing is downloaded until the user asks for it, and nothing is installed before the window that shows what the
// package itself says and asks for.

#pragma once

#include "BackgroundWork.h"
#include "frames/Frame.h"

#include <dcpp/plugins/PluginCatalog.h>

#include <optional>
#include <string>

class QComboBox;
class QFrame;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QStandardItemModel;
class QTreeView;
class QUrl;

namespace nox {

class ListFilter;
class StatusCell;
class StatusMessage;

class PluginBrowserFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	explicit PluginBrowserFrame(QWidget* parent = nullptr);
	~PluginBrowserFrame() override;

	/** What a plugin of the list is to this copy of the program. */
	enum class State {
		/** It can be installed. */
		Available,
		/** An earlier version is installed. */
		Update,
		Installed,
		/** A later version is installed. */
		Newer,
		OtherSystem,
		OtherProgram
	};
	static State stateOf(const dcpp::PluginCatalog::Plugin& plugin);

	/** Downloads the list that is chosen, and shows it. */
	void load();
	/** Asks for the address of a list, and whether the user wants one that NoxDC++ has not checked; shows it then. */
	void addList();
	/** Takes the list that is chosen out of the choices. */
	void removeList();
	/** Downloads the package of the plugin that is selected, and offers it to the user. */
	void install();
	/** Stops a download. */
	void cancel();
	/** What is installed, or runs, is something else now. */
	void pluginsChanged();

	/** The address of a list, from what the user typed or pasted: https:// may be missing, and the page of a project on GitHub stands for the list that
	 * its latest release has. Empty when it can't be one, and `problem` says why. */
	static QString listAddress(QString typed, QString& problem);

	QTreeView* view() const { return table; }
	ListFilter* listFilter() const { return filter; }
	QComboBox* listBox() const { return lists; }
	bool busy() const { return work.running(); }

	/** For the self-test: another address and another key for the list of NoxDC++. */
	static void pretend(const QString& address, const std::string& key);

Q_SIGNALS:
	void linkRequested(const QUrl& url);

private:
	QString address() const;
	bool officialChosen() const;
	void fillLists(const QString& chosen);
	void fill();
	void updateDetails();
	/** Null when there is none. */
	const dcpp::PluginCatalog::Plugin* find(const std::string& uuid) const;
	const dcpp::PluginCatalog::Plugin* selected() const;
	void loaded(const QString& error, std::optional<dcpp::PluginCatalog> list);
	void downloaded(const QString& error, const QString& file, const dcpp::PluginCatalog::Plugin& plugin);
	void contextMenu(const QPoint& position);

	QComboBox* lists;
	QPushButton *removeButton, *refreshButton;
	QFrame* warning;
	QStandardItemModel* model;
	QTreeView* table;
	QLabel *nameLabel, *stateLabel, *websiteLabel;
	QPlainTextEdit* details;
	QProgressBar* progress;
	QPushButton* go;
	ListFilter* filter;
	StatusMessage* statusLabel;
	StatusCell* countCell;

	std::optional<dcpp::PluginCatalog> catalog;
	/** The plugin that is being downloaded (its UUID). */
	std::string downloading;
	BackgroundWork work;
};

} // namespace nox
