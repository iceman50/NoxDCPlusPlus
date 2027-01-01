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

#include "Convert.h"
#include "Icons.h"
#include "MenuTitle.h"
#include "SettingsDialog.h"
#include "plugins/PluginUiQt.h"

#include <dcpp/plugins/PluginManager.h>
#include <dcpp/util/Util.h>

#include <QDesktopServices>
#include <QFontMetrics>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QUrl>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

namespace {

const int uuidRole = Qt::UserRole;

bool startable(const PluginInfo& plugin) {
	return plugin.state == PluginState::Stopped || plugin.state == PluginState::Failed || plugin.state == PluginState::Quarantined;
}

bool stoppable(const PluginInfo& plugin) {
	return plugin.state == PluginState::Running || plugin.state == PluginState::Starting;
}

QString unavailable() {
	return QCoreApplication::translate("PluginPage", "<Information unavailable>");
}

} // namespace

PluginPage::PluginPage(QWidget* parent) :
SettingsPage(parent, "IDH_PLUGINPAGE"),
plugins(nullptr),
add(nullptr),
settings(nullptr),
enable(nullptr),
disable(nullptr),
moveUp(nullptr),
moveDown(nullptr),
remove(nullptr),
website(nullptr),
details(nullptr)
{
	// The list takes what the information below it does not need.
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(0, 1);
	grid->setSpacing(6);

	{
		auto group = addGroup(tr("Installed Plugins"), nullptr);
		grid->addWidget(group, 0, 0);

		auto cur = vbox(group);
		cur->setSpacing(6);

		plugins = new Table({ tr("Plugin"), tr("Status") }, this);
		plugins->setAccessibleName(tr("Installed Plugins"));
		plugins->setObjectName(QStringLiteral("plugins"));
		plugins->setSelectionMode(QAbstractItemView::SingleSelection);
		plugins->setContextMenuPolicy(Qt::CustomContextMenu);
		plugins->setMinimumHeight(100);
		plugins->header()->setStretchLastSection(true);
		plugins->setColumnWidth(0, 200);
		setHelp(plugins, "IDH_SETTINGS_PLUGINS_LIST");
		cur->addWidget(plugins, 1);

		auto buttons = new QGridLayout();
		buttons->setSpacing(6);
		for(int i = 0; i < 4; ++i) {
			buttons->setColumnStretch(i, 1);
		}
		cur->addLayout(buttons);

		add = makeButton(tr("&Add"), "IDH_SETTINGS_PLUGINS_ADD", this);
		add->setObjectName(QStringLiteral("pluginAdd"));
		connect(add, &QPushButton::clicked, this, [this] { handleAddPlugin(); });
		buttons->addWidget(add, 0, 0);

		settings = makeButton(tr("&Settings..."), "IDH_SETTINGS_PLUGINS_CONFIGURE", this);
		settings->setObjectName(QStringLiteral("pluginSettings"));
		connect(settings, &QPushButton::clicked, this, [this] { handlePluginSettings(); });
		buttons->addWidget(settings, 0, 1);

		enable = makeButton(tr("Enable"), "IDH_SETTINGS_PLUGINS_ENABLE", this);
		enable->setObjectName(QStringLiteral("pluginEnable"));
		connect(enable, &QPushButton::clicked, this, [this] { handleEnable(); });
		buttons->addWidget(enable, 0, 2);

		disable = makeButton(tr("Disable"), "IDH_SETTINGS_PLUGINS_DISABLE", this);
		disable->setObjectName(QStringLiteral("pluginDisable"));
		connect(disable, &QPushButton::clicked, this, [this] { handleDisable(); });
		buttons->addWidget(disable, 0, 3);

		auto* browse = makeButton(tr("&Browse..."), "IDH_SETTINGS_PLUGINS_BROWSE", this);
		browse->setObjectName(QStringLiteral("pluginBrowse"));
		connect(browse, &QPushButton::clicked, this, [this] {
			if(auto* dialog = qobject_cast<SettingsDialog*>(window())) {
				dialog->closeAndOpenPluginBrowser();
			}
		});
		buttons->addWidget(browse, 1, 0);

		moveUp = makeButton(tr("Move &Up"), "IDH_SETTINGS_PLUGINS_MOVE_UP", this);
		moveUp->setObjectName(QStringLiteral("pluginMoveUp"));
		connect(moveUp, &QPushButton::clicked, this, [this] { handleMovePlugin(-1); });
		buttons->addWidget(moveUp, 1, 1);

		moveDown = makeButton(tr("Move &Down"), "IDH_SETTINGS_PLUGINS_MOVE_DOWN", this);
		moveDown->setObjectName(QStringLiteral("pluginMoveDown"));
		connect(moveDown, &QPushButton::clicked, this, [this] { handleMovePlugin(1); });
		buttons->addWidget(moveDown, 1, 2);

		remove = makeButton(tr("&Remove"), "IDH_SETTINGS_PLUGINS_REMOVE", this);
		remove->setObjectName(QStringLiteral("pluginRemove"));
		connect(remove, &QPushButton::clicked, this, [this] { handleRemovePlugin(); });
		buttons->addWidget(remove, 1, 3);
	}

	{
		// Always the same two rows, whether a plugin is selected or not: the website, which can be followed, and a box for
		// the rest, which wraps and scrolls and in which the text can be selected and copied.
		auto group = addGroup(tr("Plugin information"), "IDH_SETTINGS_PLUGINS_INFO");
		grid->addWidget(group, 1, 0);

		auto cur = vbox(group);
		cur->setSpacing(6);

		auto row = new QHBoxLayout();
		row->addWidget(new QLabel(tr("Website: "), group));
		website = new QLabel(group);
		website->setObjectName(QStringLiteral("pluginWebsite"));
		website->setTextFormat(Qt::RichText);
		website->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::TextBrowserInteraction);
		// The text comes from the plugin: only a web page is opened.
		connect(website, &QLabel::linkActivated, website, [](const QString& target) {
			if(target.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) || target.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
				QDesktopServices::openUrl(QUrl(target));
			}
		});
		row->addWidget(website, 1);
		cur->addLayout(row);

		details = new QPlainTextEdit(group);
		details->setObjectName(QStringLiteral("pluginDetails"));
		details->setReadOnly(true);
		details->setLineWrapMode(QPlainTextEdit::WidgetWidth);
		details->setMinimumHeight(QFontMetrics(details->font()).lineSpacing() * 7 + 12);
		cur->addWidget(details, 1);
	}

	{
		auto label = makeLabel(tr("Plugins are installed from .dcext2 packages. Install only plugins you trust."));
		grid->addWidget(label, 2, 0);
	}

	refreshList();

	handleSelectionChanged();

	connect(plugins, &QTreeWidget::itemDoubleClicked, this, [this] { handlePluginSettings(); });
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
	return item ? item->data(0, uuidRole).toString() : QString();
}

void PluginPage::handleSelectionChanged() {
	const bool selected = hasSelection();
	const auto state = selected ? PluginManager::getInstance()->getPlugin(ss(sel())) : PluginInfo { };
	settings->setEnabled(selected && !state.settings.empty());
	enable->setEnabled(selected && startable(state));
	disable->setEnabled(selected && (stoppable(state) || state.enabled));
	moveUp->setEnabled(selected);
	moveDown->setEnabled(selected);
	remove->setEnabled(selected);

	if(!selected) {
		website->setText(QString());
		details->setPlainText(tr("No plugin has been selected"));
		return;
	}

	if(state.website.empty()) {
		// The label shows rich text, in which the angle brackets would be a tag.
		website->setText(unavailable().toHtmlEscaped());
	} else {
		const auto address = qs(state.website);
		website->setText(QStringLiteral("<a href=\"%1\">%1</a>").arg(address.toHtmlEscaped()));
	}

	QString allowed;
	for(const auto& name: pluginCapabilityNames(state.granted)) {
		if(!allowed.isEmpty()) {
			allowed += QStringLiteral(", ");
		}
		allowed += qs(name);
	}

	QStringList lines;
	const auto add = [&lines](const QString& name, const QString& value) {
		lines << name + (value.isEmpty() ? unavailable() : value);
	};
	add(tr("Status: "), PluginActions::stateText(state));
	add(tr("Version: "), qs(state.version));
	add(tr("Author: "), qs(state.author));
	add(tr("Description: "), qs(state.description));
	add(tr("Allowed: "), allowed.isEmpty() ? tr("nothing beyond reading what it is told about") : allowed);
	add(tr("Installation path: "), qs(state.installDir));
	details->setPlainText(lines.join(QLatin1Char('\n')));
}

void PluginPage::handleContextMenu(const QPoint& position) {
	const bool selected = hasSelection();
	const auto state = selected ? PluginManager::getInstance()->getPlugin(ss(sel())) : PluginInfo { };

	QMenu menu(this);
	setMenuTitle(&menu, resIcon("Plugins"), tr("Plugins"));
	menu.addAction(tr("&Add"), this, [this] { handleAddPlugin(); });
	menu.addSeparator();
	menu.addAction(tr("&Settings..."), this, [this] { handlePluginSettings(); })->setEnabled(selected && !state.settings.empty());
	menu.addAction(tr("Enable"), this, [this] { handleEnable(); })->setEnabled(selected && startable(state));
	menu.addAction(tr("Disable"), this, [this] { handleDisable(); })->setEnabled(selected && (stoppable(state) || state.enabled));
	menu.addSeparator();
	menu.addAction(tr("Move &Up"), this, [this] { handleMovePlugin(-1); })->setEnabled(selected);
	menu.addAction(tr("Move &Down"), this, [this] { handleMovePlugin(1); })->setEnabled(selected);
	menu.addSeparator();
	menu.addAction(tr("&Remove"), this, [this] { handleRemovePlugin(); })->setEnabled(selected);

	menu.exec(plugins->viewport()->mapToGlobal(position));
}

void PluginPage::handleAddPlugin() {
	PluginActions::addPlugin(this);
	refreshList();
}

void PluginPage::handlePluginSettings() {
	if(hasSelection()) {
		PluginActions::configure(sel(), this);
	}
}

void PluginPage::handleEnable() {
	if(hasSelection()) {
		PluginActions::enable(sel(), this);
		refreshRow(plugins->currentItem());
		handleSelectionChanged();
	}
}

void PluginPage::handleDisable() {
	if(hasSelection()) {
		PluginActions::disable(sel());
		refreshRow(plugins->currentItem());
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

	const auto uuid = sel();
	delete plugins->takeTopLevelItem(idx);
	PluginManager::getInstance()->movePlugin(ss(uuid), delta);
	idx += delta;
	addEntry(idx, uuid);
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
			PluginManager::getInstance()->removePlugin(ss(item->data(0, uuidRole).toString()));
		} catch(const Exception& e) {
			QMessageBox::information(this, tr("Plugins"), qs(e.getError()));
			return;
		}
		delete plugins->takeTopLevelItem(plugins->indexOfTopLevelItem(item));
	}
}

void PluginPage::refreshList() {
	plugins->clear();
	for(const auto& uuid: PluginManager::getInstance()->getPluginList()) {
		addEntry(plugins->topLevelItemCount(), qs(uuid));
	}
}

void PluginPage::refreshRow(QTreeWidgetItem* item) {
	if(!item) {
		return;
	}
	const auto plugin = PluginManager::getInstance()->getPlugin(ss(item->data(0, uuidRole).toString()));
	item->setText(1, PluginActions::stateText(plugin));
}

void PluginPage::addEntry(int idx, const QString& uuid) {
	const auto plugin = PluginManager::getInstance()->getPlugin(ss(uuid));
	auto item = new QTreeWidgetItem();
	item->setText(0, qs(plugin.name));
	item->setText(1, PluginActions::stateText(plugin));
	item->setData(0, uuidRole, uuid);
	plugins->insertTopLevelItem(idx, item);
}

}
