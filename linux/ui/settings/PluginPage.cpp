/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "PluginPage.h"

#include "Icons.h"

#include <dcpp/core/version.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/util/Util.h>

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QUrl>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

namespace {

const int guidRole = Qt::UserRole;

QString qs(const std::string& text) {
	return QString::fromStdString(text);
}

QString plain(const QString& text) {
	return text.toHtmlEscaped();
}

// the rows of the information of a plugin (also of one that is about to be installed): a name and its value, the
// value being a link when it can be opened
void addInfoRow(QWidget* host, QGridLayout* grid, const QString& name, const std::string& value, bool link, bool stretch = false) {
	const int row = grid->rowCount();
	auto label = new QLabel(name, host);
	grid->addWidget(label, row, 0, Qt::AlignTop | Qt::AlignLeft);

	QLabel* text;
	if(link && !value.empty()) {
		text = new QLabel(host);
		text->setTextFormat(Qt::RichText);
		text->setText(QStringLiteral("<a href=\"%1\">%1</a>").arg(plain(qs(value))));
		text->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::TextBrowserInteraction);
		// the text comes from the plugin: only a web page or a folder is opened
		QObject::connect(text, &QLabel::linkActivated, text, [](const QString& target) {
			if(target.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) || target.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
				QDesktopServices::openUrl(QUrl(target));
			} else if(QFileInfo(target).isDir()) {
				QDesktopServices::openUrl(QUrl::fromLocalFile(target));
			}
		});
	} else {
		text = new QLabel(value.empty() ? QCoreApplication::translate("PluginPage", "<Information unavailable>") : qs(value), host);
		text->setTextFormat(Qt::PlainText);
	}
	text->setWordWrap(true);
	grid->addWidget(text, row, 1, Qt::AlignTop);
	if(stretch) {
		grid->setRowStretch(row, 1);
	}
}

// win32/plugins/PluginInfoDlg.cpp: what a plugin package contains, and the choice to install it
class PluginInfoDialog : public QDialog {
public:
	PluginInfoDialog(QWidget* parent, const QString& path) : QDialog(parent) {
		resize(400, 300);

		DcextInfo info;
		try {
			info = PluginManager::getInstance()->extract(path.toStdString());
		} catch(const Exception& e) {
			error(parent, qs(e.getError()), fileNameOf(path));
			failed = true;
			return;
		}

		auto column = new QVBoxLayout(this);
		auto grid = new QGridLayout();
		grid->setColumnStretch(1, 1);
		grid->setSpacing(6);
		column->addLayout(grid);

		addInfoRow(this, grid, tr("Name: "), info.name, false);
		addInfoRow(this, grid, tr("Version: "), Util::toString(info.version), false);
		addInfoRow(this, grid, tr("Description: "), info.description, false, true);
		addInfoRow(this, grid, tr("Author: "), info.author, false);
		addInfoRow(this, grid, tr("Website: "), info.website, true);

		column->addStretch(1);

		auto buttons = new QHBoxLayout();
		buttons->addStretch(1);
		auto install = new QPushButton(info.updating ? tr("Update the plugin") : tr("Install the plugin"), this);
		install->setDefault(true);
		connect(install, &QPushButton::clicked, this, [this, info] {
			try {
				PluginManager::getInstance()->install(info);
				accept();
			} catch(const Exception& e) {
				error(this, qs(e.getError()), qs(info.name));
				reject();
			}
		});
		buttons->addWidget(install);
		auto cancel = new QPushButton(tr("Cancel"), this);
		connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
		buttons->addWidget(cancel);
		column->addLayout(buttons);

		setWindowTitle(info.updating ? tr("Updating a plugin") : tr("Adding a plugin"));
	}

	int exec() override {
		return failed ? QDialog::Rejected : QDialog::exec();
	}

private:
	static QString fileNameOf(const QString& path) {
		return qs(Util::getFileName(path.toStdString()));
	}

	static void error(QWidget* parent, const QString& message, const QString& title) {
		QMessageBox::critical(parent, title, QCoreApplication::translate("PluginPage", "Cannot install the plugin:") + QStringLiteral("\n\n") + message);
	}

	bool failed = false;
};

}

PluginPage::PluginPage(QWidget* parent) :
SettingsPage(parent, "IDH_PLUGINPAGE"),
plugins(nullptr),
add(nullptr),
configure(nullptr),
enable(nullptr),
disable(nullptr),
moveUp(nullptr),
moveDown(nullptr),
remove(nullptr),
pluginInfo(nullptr),
infoLayout(nullptr)
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);
	grid->setRowStretch(1, 1);
	grid->setSpacing(6);

	{
		auto group = addGroup(tr("Installed Plugins"), nullptr);
		grid->addWidget(group, 0, 0);

		auto cur = vbox(group);
		cur->setSpacing(6);

		plugins = new Table({ QString() }, this);
		plugins->setHeaderHidden(true);
		plugins->setSelectionMode(QAbstractItemView::SingleSelection);
		plugins->setContextMenuPolicy(Qt::CustomContextMenu);
		setHelp(plugins, "IDH_SETTINGS_PLUGINS_LIST");
		cur->addWidget(plugins, 1);

		auto buttons = new QGridLayout();
		buttons->setSpacing(6);
		for(int i = 0; i < 4; ++i) {
			buttons->setColumnStretch(i, 1);
		}
		cur->addLayout(buttons);

		add = makeButton(tr("&Add"), "IDH_SETTINGS_PLUGINS_ADD", this);
		connect(add, &QPushButton::clicked, this, [this] { handleAddPlugin(); });
		buttons->addWidget(add, 0, 0);

		configure = makeButton(tr("&Configure"), "IDH_SETTINGS_PLUGINS_CONFIGURE", this);
		connect(configure, &QPushButton::clicked, this, [this] { handleConfigurePlugin(); });
		buttons->addWidget(configure, 0, 1);

		enable = makeButton(tr("Enable"), "IDH_SETTINGS_PLUGINS_ENABLE", this);
		connect(enable, &QPushButton::clicked, this, [this] { handleEnable(); });
		buttons->addWidget(enable, 0, 2);

		disable = makeButton(tr("Disable after restart"), "IDH_SETTINGS_PLUGINS_DISABLE", this);
		connect(disable, &QPushButton::clicked, this, [this] { handleDisable(); });
		buttons->addWidget(disable, 0, 3);

		moveUp = makeButton(tr("Move &Up"), "IDH_SETTINGS_PLUGINS_MOVE_UP", this);
		connect(moveUp, &QPushButton::clicked, this, [this] { handleMovePlugin(-1); });
		buttons->addWidget(moveUp, 1, 1);

		moveDown = makeButton(tr("Move &Down"), "IDH_SETTINGS_PLUGINS_MOVE_DOWN", this);
		connect(moveDown, &QPushButton::clicked, this, [this] { handleMovePlugin(1); });
		buttons->addWidget(moveDown, 1, 2);

		remove = makeButton(tr("&Remove"), "IDH_SETTINGS_PLUGINS_REMOVE", this);
		connect(remove, &QPushButton::clicked, this, [this] { handleRemovePlugin(); });
		buttons->addWidget(remove, 1, 3);
	}

	{
		auto group = addGroup(tr("Plugin information"), "IDH_SETTINGS_PLUGINS_INFO");
		grid->addWidget(group, 1, 0);
		pluginInfo = new QWidget(this);
		auto host = vbox(group);
		host->addWidget(pluginInfo);
		host->addStretch(0);
		auto layout = new QVBoxLayout(pluginInfo);
		layout->setContentsMargins(0, 0, 0, 0);
	}

	{
		auto cur = hbox();
		cur->addWidget(makeLabel(tr("Some plugins may require you to restart %1").arg(QStringLiteral(APPNAME))), 1);
		auto link = new QLabel(QStringLiteral("<a href=\"https://dcplusplus.sourceforge.io/plugins/\">%1</a>").arg(tr("Visit the DC plugin repository")), this);
		link->setTextFormat(Qt::RichText);
		link->setOpenExternalLinks(true);
		cur->addWidget(link, 0, Qt::AlignRight);
		grid->addLayout(cur, 2, 0);
	}

	refreshList();

	handleSelectionChanged();

	connect(plugins, &QTreeWidget::itemDoubleClicked, this, [this] { handleConfigurePlugin(); });
	connect(plugins, &QTreeWidget::currentItemChanged, this, [this] { handleSelectionChanged(); });
	connect(plugins, &QWidget::customContextMenuRequested, this, [this](const QPoint& position) { handleContextMenu(position); });

	// Insert adds a plugin and Delete removes the selected one
	auto insertKey = new QShortcut(QKeySequence(Qt::Key_Insert), plugins, nullptr, nullptr, Qt::WidgetShortcut);
	connect(insertKey, &QShortcut::activated, this, [this] { handleAddPlugin(); });
	auto deleteKey = new QShortcut(QKeySequence(Qt::Key_Delete), plugins, nullptr, nullptr, Qt::WidgetShortcut);
	connect(deleteKey, &QShortcut::activated, this, [this] { handleRemovePlugin(); });
}

bool PluginPage::hasSelection() const {
	return plugins->currentItem() != nullptr;
}

QString PluginPage::sel() const {
	auto item = plugins->currentItem();
	return item ? item->data(0, guidRole).toString() : QString();
}

void PluginPage::handleSelectionChanged() {
	const bool selected = hasSelection();
	const auto state = selected ? PluginManager::getInstance()->getPlugin(sel().toStdString()) : Plugin { };
	const bool enabled = selected && state.enabled;
	configure->setEnabled(selected);
	enable->setEnabled(selected && (!enabled || !state.handle));
	disable->setEnabled(selected && enabled);
	moveUp->setEnabled(selected);
	moveDown->setEnabled(selected);
	remove->setEnabled(selected);

	// the information is made anew
	auto host = pluginInfo->layout();
	while(auto child = host->takeAt(0)) {
		delete child->widget();
		delete child;
	}

	if(!selected) {
		host->addWidget(new QLabel(tr("No plugin has been selected"), pluginInfo));
		return;
	}

	auto infoHost = new QWidget(pluginInfo);
	auto info = new QGridLayout(infoHost);
	info->setContentsMargins(0, 0, 0, 0);
	info->setSpacing(6);
	info->setColumnStretch(1, 1);
	host->addWidget(infoHost);

	// similar to PluginInfoDialog
	const auto plugin = PluginManager::getInstance()->getPlugin(sel().toStdString());

	addInfoRow(infoHost, info, tr("Name: "), plugin.name, false);
	addInfoRow(infoHost, info, tr("Status: "), (plugin.handle ? (plugin.enabled ? tr("Running") : tr("Running; disabled after restart")) : tr("Stopped")).toStdString(), false);
	addInfoRow(infoHost, info, tr("Version: "), Util::toString(plugin.version), false);
	addInfoRow(infoHost, info, tr("Description: "), plugin.description, false, true);
	addInfoRow(infoHost, info, tr("Author: "), plugin.author, false);
	addInfoRow(infoHost, info, tr("Website: "), plugin.website, true);
	addInfoRow(infoHost, info, tr("File name: "), Util::getFileName(plugin.path), false);
	addInfoRow(infoHost, info, tr("Installation path: "), Util::getFilePath(plugin.path), true, true);
}

void PluginPage::handleContextMenu(const QPoint& position) {
	const bool selected = hasSelection();
	const auto state = selected ? PluginManager::getInstance()->getPlugin(sel().toStdString()) : Plugin { };
	const bool enabled = selected && state.enabled;

	QMenu menu(this);
	auto title = menu.addAction(resIcon("Plugins"), tr("Plugins"));
	title->setEnabled(false);
	menu.addSeparator();
	menu.addAction(tr("&Add"), this, [this] { handleAddPlugin(); });
	menu.addSeparator();
	menu.addAction(tr("&Configure"), this, [this] { handleConfigurePlugin(); })->setEnabled(selected);
	menu.addAction(tr("Enable"), this, [this] { handleEnable(); })->setEnabled(selected && (!enabled || !state.handle));
	menu.addAction(tr("Disable after restart"), this, [this] { handleDisable(); })->setEnabled(selected && enabled);
	menu.addSeparator();
	menu.addAction(tr("Move &Up"), this, [this] { handleMovePlugin(-1); })->setEnabled(selected);
	menu.addAction(tr("Move &Down"), this, [this] { handleMovePlugin(1); })->setEnabled(selected);
	menu.addSeparator();
	menu.addAction(tr("&Remove"), this, [this] { handleRemovePlugin(); })->setEnabled(selected);

	menu.exec(plugins->viewport()->mapToGlobal(position));
}

bool PluginPage::addPlugin(QWidget* parent) {
	const auto path = QFileDialog::getOpenFileName(parent, QString(), QString(),
		tr("%1 files").arg(QStringLiteral("dcext")) + QStringLiteral(" (*.dcext);;") + tr("%1 files").arg(QStringLiteral("so")) + QStringLiteral(" (*.so)"));
	if(path.isEmpty()) {
		return false;
	}
	if(path.endsWith(QStringLiteral(".dcext"), Qt::CaseInsensitive)) {
		PluginInfoDialog(parent, path).exec();
	} else {
		try {
			PluginManager::getInstance()->addPlugin(path.toStdString());
		} catch(const Exception& e) {
			QMessageBox::critical(parent, qs(Util::getFileName(path.toStdString())), tr("Cannot install the plugin:") + QStringLiteral("\n\n") + qs(e.getError()));
			return false;
		}
	}
	return true;
}

void PluginPage::enablePlugin(const QString& guid, QWidget* parent) {
	try {
		PluginManager::getInstance()->enablePlugin(guid.toStdString());
	} catch(const Exception& e) {
		QMessageBox::critical(parent, qs(PluginManager::getInstance()->getPlugin(guid.toStdString()).name), tr("Cannot enable the plugin:") + QStringLiteral("\n\n") + qs(e.getError()));
	}
}

void PluginPage::disablePlugin(const QString& guid) {
	PluginManager::getInstance()->disablePlugin(guid.toStdString());
}

void PluginPage::configurePlugin(const QString& guid, QWidget* parent) {
	// the plugins of the Windows program get a window handle to put their dialog on; there is none to give here
	if(!PluginManager::getInstance()->configPlugin(guid.toStdString(), nullptr)) {
		QMessageBox::information(parent, QStringLiteral(APPNAME),
			tr("%1 doesn't need any additional configuration").arg(qs(PluginManager::getInstance()->getPlugin(guid.toStdString()).name)));
	}
}

void PluginPage::handleAddPlugin() {
	addPlugin(this);
	refreshList();
}

void PluginPage::handleConfigurePlugin() {
	if(hasSelection()) {
		configurePlugin(sel(), this);
	}
}

void PluginPage::handleEnable() {
	if(hasSelection()) {
		enablePlugin(sel(), this);
		handleSelectionChanged();
	}
}

void PluginPage::handleDisable() {
	if(hasSelection()) {
		disablePlugin(sel());
		handleSelectionChanged();
	}
}

void PluginPage::handleMovePlugin(int delta) {
	if(!hasSelection()) {
		return;
	}

	int idx = plugins->indexOfTopLevelItem(plugins->currentItem());
	if(idx + delta < 0 || idx + delta >= plugins->topLevelItemCount()) {
		return;
	}

	const auto guid = sel();
	delete plugins->takeTopLevelItem(idx);
	PluginManager::getInstance()->movePlugin(guid.toStdString(), delta);
	idx += delta;
	addEntry(idx, guid);
	plugins->setCurrentItem(plugins->topLevelItem(idx));
	plugins->scrollToItem(plugins->topLevelItem(idx));
}

void PluginPage::handleRemovePlugin() {
	if(!hasSelection()) {
		return;
	}

	if(QMessageBox::question(this, tr("Plugins"), tr("Really remove?")) == QMessageBox::Yes) {
		auto item = plugins->currentItem();
		try {
			PluginManager::getInstance()->removePlugin(item->data(0, guidRole).toString().toStdString());
		} catch(const Exception& e) {
			QMessageBox::information(this, tr("Plugins"), qs(e.getError()));
			return;
		}
		delete plugins->takeTopLevelItem(plugins->indexOfTopLevelItem(item));
	}
}

void PluginPage::refreshList() {
	plugins->clear();
	for(const auto& guid : PluginManager::getInstance()->getPluginList()) {
		addEntry(plugins->topLevelItemCount(), qs(guid));
	}
}

void PluginPage::addEntry(int idx, const QString& guid) {
	auto item = new QTreeWidgetItem();
	item->setText(0, qs(PluginManager::getInstance()->getPlugin(guid.toStdString()).name));
	item->setData(0, guidRole, guid);
	plugins->insertTopLevelItem(idx, item);
}

}
