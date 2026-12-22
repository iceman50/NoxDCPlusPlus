/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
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

#include "stdafx.h"
#include <dcpp/util/Util.h>
#include <win32/util/ControlSeeds.h>
#include <win32/util/IconManager.h>
#include <win32/components/TableLayout.h>
#include <win32/util/LinkActions.h>
#include <win32/settings/PluginPage.h>

#include <win32/components/HoldRedraw.h>
#include <win32/plugins/PluginUiWin.h>
#include <win32/resource.h>

#include <dwt/widgets/Grid.h>
#include <dwt/widgets/Label.h>
#include <dwt/widgets/Link.h>
#include <dwt/widgets/MessageBox.h>
#include <dwt/widgets/TextBox.h>

#include <dcpp/core/header/format.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/core/classes/ScopedFunctor.h>
#include <dcpp/core/version.h>

using dwt::Grid;
using dwt::GridInfo;
using dwt::Label;
using dwt::Link;

enum { COLUMN_PLUGIN, COLUMN_STATUS, COLUMN_UUID, COLUMN_COUNT };
static const TableLayout::ColumnInfo columns[COLUMN_COUNT] = {
	{ N_("Plugin"), 100, false },
	{ N_("Status"), 100, false },
	{ "", 0, false } // hidden column to store the UUID
};

PluginPage::PluginPage(dwt::Widget* parent) :
PropPage(parent, 3, 1),
plugins(0),
add(0),
settings(0),
enable(0),
disable(0),
moveUp(0),
moveDown(0),
remove(0),
pluginInfo(0)
{
	setHelpId(IDH_PLUGINPAGE);

	// The list takes what the information below it does not need; that always shows the same rows, so the
	// page does not move when another plugin is selected.
	grid->column(0).mode = GridInfo::FILL;
	grid->row(0).mode = GridInfo::FILL;
	grid->row(0).align = GridInfo::STRETCH;
	grid->row(0).size = 130;
	grid->row(1).align = GridInfo::STRETCH;
	grid->setSpacing(6);

	{
		auto group = grid->addChild(GroupBox::Seed(T_("Installed Plugins")));

		auto cur = group->addChild(Grid::Seed(3, 1));
		cur->column(0).mode = GridInfo::FILL;
		cur->row(0).mode = GridInfo::FILL;
		cur->row(0).align = GridInfo::STRETCH;
		cur->setHelpId(IDH_SETTINGS_PLUGINS_LIST);
		cur->setSpacing(6);

		auto seed = ControlSeeds::Dialog::table;
		seed.style |= LVS_SINGLESEL;
		plugins = cur->addChild(seed);

		plugins->onContextMenu([this](const dwt::ScreenCoordinate &sc) { return handleContextMenu(sc); });

		{
			auto buttons = cur->addChild(Grid::Seed(2, 4));
			for(size_t i = 0; i < buttons->columnCount(); ++i) {
				buttons->column(i).mode = GridInfo::FILL;
			}
			buttons->setSpacing(cur->getSpacing());

			add = buttons->addChild(Button::Seed(T_("&Add")));
			add->onClicked([this] { handleAddPlugin(); });
			add->setHelpId(IDH_SETTINGS_PLUGINS_ADD);

			settings = buttons->addChild(Button::Seed(T_("&Settings...")));
			settings->onClicked([this] { handlePluginSettings(); });
			settings->setHelpId(IDH_SETTINGS_PLUGINS_CONFIGURE);

			enable = buttons->addChild(Button::Seed(T_("Enable")));
			enable->onClicked([this] { handleEnable(); });
			enable->setHelpId(IDH_SETTINGS_PLUGINS_ENABLE);

			disable = buttons->addChild(Button::Seed(T_("Disable")));
			disable->onClicked([this] { handleDisable(); });
			disable->setHelpId(IDH_SETTINGS_PLUGINS_DISABLE);

			moveUp = buttons->addChild(Button::Seed(T_("Move &Up")));
			moveUp->onClicked([this] { handleMovePluginUp(); });
			moveUp->setHelpId(IDH_SETTINGS_PLUGINS_MOVE_UP);
			buttons->setWidget(moveUp, 1, 1);

			moveDown = buttons->addChild(Button::Seed(T_("Move &Down")));
			moveDown->onClicked([this] { handleMovePluginDown(); });
			moveDown->setHelpId(IDH_SETTINGS_PLUGINS_MOVE_DOWN);
			buttons->setWidget(moveDown, 1, 2);

			remove = buttons->addChild(Button::Seed(T_("&Remove")));
			remove->onClicked([this] { handleRemovePlugin(); });
			remove->setHelpId(IDH_SETTINGS_PLUGINS_REMOVE);
			buttons->setWidget(remove, 1, 3);
		}
	}

	{
		auto group = grid->addChild(GroupBox::Seed(T_("Plugin information")));
		group->setHelpId(IDH_SETTINGS_PLUGINS_INFO);
		pluginInfo = group->addChild(Grid::Seed(1, 1));
		pluginInfo->column(0).mode = GridInfo::FILL;
		pluginInfo->setSpacing(grid->getSpacing());
	}

	{
		auto cur = grid->addChild(Grid::Seed(1, 1));
		cur->column(0).mode = GridInfo::FILL;
		cur->addChild(Label::Seed(T_("Plugins are installed from .dcext2 packages. Install only plugins you trust.")));
	}

	TableLayout::makeColumns(plugins, columns, COLUMN_COUNT);

	refreshList();

	handleSelectionChanged();

	plugins->onDblClicked([this] { handleDoubleClick(); });
	plugins->onKeyDown([this] (int c) { return handleKeyDown(c); });
	plugins->onSelectionChanged([this] { handleSelectionChanged(); });
}

PluginPage::~PluginPage() {
}

void PluginPage::layout() {
	PropPage::layout();

	const auto total = static_cast<int>(plugins->getWindowSize().x);
	const auto status = std::min(std::max(200, total / 2), std::max(0, total - 120));
	plugins->setColumnWidth(COLUMN_STATUS, status);
	plugins->setColumnWidth(COLUMN_PLUGIN, std::max(0, total - status - 20));
}

void PluginPage::handleDoubleClick() {
	if(plugins->hasSelected()) {
		handlePluginSettings();
	}
}

bool PluginPage::handleKeyDown(int c) {
	switch(c) {
	case VK_INSERT:
		handleAddPlugin();
		return true;
	case VK_DELETE:
		handleRemovePlugin();
		return true;
	}
	return false;
}

namespace {

/** Can the plugin be started from here? Not while it runs or is on its way. */
bool startable(const PluginInfo& plugin) {
	return plugin.state == PluginState::Stopped || plugin.state == PluginState::Failed || plugin.state == PluginState::Quarantined;
}

bool stoppable(const PluginInfo& plugin) {
	return plugin.state == PluginState::Running || plugin.state == PluginState::Starting;
}

}

void PluginPage::handleSelectionChanged() {
	auto selected = plugins->hasSelected();
	const auto state = selected ? PluginManager::getInstance()->getPlugin(sel()) : PluginInfo {};
	settings->setEnabled(selected && !state.settings.empty());
	enable->setEnabled(selected && startable(state));
	disable->setEnabled(selected && (stoppable(state) || state.enabled));
	moveUp->setEnabled(selected);
	moveDown->setEnabled(selected);
	remove->setEnabled(selected);

	ScopedFunctor([&] { pluginInfo->layout(); pluginInfo->redraw(); });

	HoldRedraw hold { pluginInfo };

	pluginInfo->clearRows();

	/* destroy previous children. store them in a vector beforehand or the enumeration will fail
	(since they're getting destroyed)... */
	auto children = pluginInfo->getChildren<Control>();
	for(auto* w: std::vector<Control*>(children.first, children.second)) {
		w->close();
	}

	pluginInfo->addRow(GridInfo(0, GridInfo::AUTO, GridInfo::STRETCH));

	// Always the same two rows, whether a plugin is selected or not: the website, which can be followed, and a
	// box for the rest, which wraps and scrolls and in which the text can be selected and copied.
	const bool one = plugins->countSelected() == 1;

	auto infoGrid = pluginInfo->addChild(Grid::Seed(0, 1));
	infoGrid->column(0).mode = GridInfo::FILL;
	infoGrid->setSpacing(pluginInfo->getSpacing());

	infoGrid->addRow();
	auto site = infoGrid->addChild(Grid::Seed(1, 2));
	site->column(1).mode = GridInfo::FILL;
	site->setSpacing(pluginInfo->getSpacing());
	site->addChild(Label::Seed(T_("Website: ")));
	// The text of a link is made into markup as it is: only an address that cannot carry any becomes one.
	if(one && validPluginWebsite(state.website)) {
		site->addChild(Link::Seed(Text::toT(state.website), true, LinkActions::parseLink));
	} else {
		site->addChild(Label::Seed(one ? T_("<Information unavailable>") : tstring()));
	}

	tstring text;
	if(!one) {
		text = T_("No plugin has been selected");
	} else {
		auto add = [&text](const tstring& name, const string& value) {
			if(!text.empty())
				text += _T("\r\n");
			text += name;
			text += value.empty() ? T_("<Information unavailable>") : Text::toT(Text::toDOS(value));
		};

		string allowed;
		for(const auto& name: pluginCapabilityNames(state.granted)) {
			if(!allowed.empty())
				allowed += ", ";
			allowed += name;
		}

		add(T_("Status: "), PluginActions::stateText(state));
		add(T_("Version: "), state.version);
		add(T_("Author: "), state.author);
		add(T_("Description: "), state.description);
		add(T_("Allowed: "), allowed.empty() ? string(_("nothing beyond reading what it is told about")) : allowed);
		add(T_("Installation path: "), state.installDir);
	}

	infoGrid->addRow(GridInfo(0, GridInfo::AUTO, GridInfo::STRETCH));
	auto seed = ControlSeeds::Dialog::textBox;
	seed.style |= ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL;
	seed.style &= ~static_cast<DWORD>(ES_AUTOHSCROLL);   // lines wrap
	seed.lines = 7;
	infoGrid->addChild(seed)->setText(text);
}

bool PluginPage::handleContextMenu(dwt::ScreenCoordinate pt) {
	if(pt.x() == -1 && pt.y() == -1) {
		pt = plugins->getContextMenuPos();
	}

	auto selected = plugins->hasSelected();
	const auto state = selected ? PluginManager::getInstance()->getPlugin(sel()) : PluginInfo {};

	auto menu = addChild(ControlSeeds::menu);

	menu->setTitle(T_("Plugins"), IconManager::menuIcon(IDI_PLUGINS));
	menu->appendItem(T_("&Add"), [this] { handleAddPlugin(); });
	menu->appendSeparator();
	menu->appendItem(T_("&Settings..."), [this] { handlePluginSettings(); }, nullptr, selected && !state.settings.empty());
	menu->appendItem(T_("Enable"), [this] { handleEnable(); }, nullptr, selected && startable(state));
	menu->appendItem(T_("Disable"), [this] { handleDisable(); }, nullptr, selected && (stoppable(state) || state.enabled));
	menu->appendSeparator();
	menu->appendItem(T_("Move &Up"), [this] { handleMovePluginUp(); }, nullptr, selected);
	menu->appendItem(T_("Move &Down"), [this] { handleMovePluginDown(); }, nullptr, selected);
	menu->appendSeparator();
	menu->appendItem(T_("&Remove"), [this] { handleRemovePlugin(); }, nullptr, selected);

	menu->open(pt);
	return true;
}

void PluginPage::handleAddPlugin() {
	PluginActions::addPlugin(this);

	refreshList();
}

void PluginPage::handlePluginSettings() {
	if(!plugins->hasSelected())
		return;

	PluginActions::configure(sel(), this);
}

void PluginPage::handleEnable() {
	if(!plugins->hasSelected())
		return;

	PluginActions::enable(sel(), this);

	refreshRow(plugins->getSelected());
	handleSelectionChanged();
}

void PluginPage::handleDisable() {
	if(!plugins->hasSelected())
		return;

	PluginActions::disable(sel(), this);

	refreshRow(plugins->getSelected());
	handleSelectionChanged();
}

void PluginPage::handleMovePluginUp() {
	if(!plugins->hasSelected())
		return;

	auto idx = plugins->getSelected();
	if(idx == 0)
		return;
	HoldRedraw hold { plugins };
	const auto uuid = sel();
	plugins->erase(idx);
	PluginManager::getInstance()->movePlugin(uuid, -1);
	--idx;
	addEntry(idx, uuid);
	plugins->setSelected(idx);
	plugins->ensureVisible(idx);
}

void PluginPage::handleMovePluginDown() {
	if(!plugins->hasSelected())
		return;

	auto idx = plugins->getSelected();
	if(idx == static_cast<int>(plugins->size()) - 1)
		return;
	HoldRedraw hold { plugins };
	const auto uuid = sel();
	plugins->erase(idx);
	PluginManager::getInstance()->movePlugin(uuid, 1);
	++idx;
	addEntry(idx, uuid);
	plugins->setSelected(idx);
	plugins->ensureVisible(idx);
}

void PluginPage::handleRemovePlugin() {
	if(!plugins->hasSelected())
		return;

	if(dwt::MessageBox(this).show(T_("Really remove?"), T_("Plugins"), dwt::MessageBox::BOX_YESNO, dwt::MessageBox::BOX_ICONQUESTION) == IDYES) {
		int i;
		while((i = plugins->getNext(-1, LVNI_SELECTED)) != -1) {
			try { PluginManager::getInstance()->removePlugin(Text::fromT(plugins->getText(i, COLUMN_UUID))); }
			catch(const Exception& e) {
				dwt::MessageBox(this).show(Text::toT(e.getError()), T_("Plugins"), dwt::MessageBox::BOX_OK, dwt::MessageBox::BOX_ICONINFORMATION);
				break;
			}
			plugins->erase(i);
		}
	}
}

void PluginPage::refreshList() {
	plugins->clear();
	for(auto& uuid: PluginManager::getInstance()->getPluginList()) {
		addEntry(static_cast<size_t>(plugins->size()), uuid);
	}
}

void PluginPage::refreshRow(int row) {
	if(row < 0)
		return;
	const auto plugin = PluginManager::getInstance()->getPlugin(Text::fromT(plugins->getText(row, COLUMN_UUID)));
	plugins->setText(row, COLUMN_STATUS, Text::toT(PluginActions::stateText(plugin)));
}

void PluginPage::addEntry(size_t idx, const string& uuid) {
	const auto plugin = PluginManager::getInstance()->getPlugin(uuid);
	TStringList row(COLUMN_COUNT);
	row[COLUMN_PLUGIN] = Text::toT(plugin.name);
	row[COLUMN_STATUS] = Text::toT(PluginActions::stateText(plugin));
	row[COLUMN_UUID] = Text::toT(uuid);
	plugins->insert(row, 0, static_cast<int>(idx));
}

string PluginPage::sel() const {
	return Text::fromT(plugins->getText(plugins->getSelected(), COLUMN_UUID));
}
