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

#include "stdafx.h"
#include <dcpp/core/header/format.h>
#include <dcpp/util/Util.h>
#include <win32/components/DialogControls.h>
#include <win32/util/ControlSeeds.h>
#include <win32/util/LinkActions.h>
#include <win32/plugins/PluginInfoDlg.h>

#include <dcpp/plugins/PluginManager.h>

#include <dwt/widgets/CheckBox.h>
#include <dwt/widgets/Grid.h>
#include <dwt/widgets/GroupBox.h>
#include <dwt/widgets/Label.h>
#include <dwt/widgets/Link.h>
#include <dwt/widgets/MessageBox.h>
#include <dwt/widgets/TextBox.h>

using dwt::Grid;
using dwt::GridInfo;
using dwt::Label;
using dwt::Link;

PluginInfoDlg::PluginInfoDlg(dwt::Widget* parent, const PluginPackageInfo& info) :
GridDialog(parent, width),
info(info)
{
	onInitDialog([this] { return handleInitDialog(); });
}

namespace {

string joined(const vector<string>& list) {
	string text;
	for(const auto& item: list) {
		if(!text.empty())
			text += ", ";
		text += item;
	}
	return text;
}

}

bool PluginInfoDlg::handleInitDialog() {
	grid = addChild(Grid::Seed(0, 1));
	grid->column(0).mode = GridInfo::FILL;
	grid->setSpacing(6);

	// Which plugin it is, and what it would replace.
	{
		grid->addRow();
		auto facts = grid->addChild(dwt::GroupBox::Seed(info.updating ? T_("Updating a plugin") : T_("Adding a plugin")))
			->addChild(Grid::Seed(0, 2));
		facts->column(1).mode = GridInfo::FILL;
		facts->setSpacing(grid->getSpacing());

		auto addFact = [facts](const tstring& name, const string& value, bool link = false) {
			facts->addRow();
			facts->addChild(Label::Seed(name));
			// The text of a link is made into markup as it is: only an address that cannot carry any becomes one.
			if(link && validPluginWebsite(value))
				facts->addChild(Link::Seed(Text::toT(value), true, LinkActions::parseLink));
			else
				facts->addChild(Label::Seed(value.empty() ? T_("<Information unavailable>") : Text::toT(value)));
		};

		// A description can be long: a box that scrolls and wraps, rather than a label that cuts it off.
		auto addLongFact = [facts](const tstring& name, const string& value, unsigned lines) {
			facts->addRow();
			facts->addChild(Label::Seed(name));
			if(value.empty()) {
				facts->addChild(Label::Seed(T_("<Information unavailable>")));
				return;
			}
			auto seed = ControlSeeds::Dialog::textBox;
			seed.style |= ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL;
			seed.style &= ~static_cast<DWORD>(ES_AUTOHSCROLL);   // lines wrap
			seed.lines = lines;
			facts->addChild(seed)->setText(Text::toT(Text::toDOS(value)));
		};

		addFact(T_("Name: "), info.name);
		addFact(T_("Version: "), info.updating && !info.installedVersion.empty() ?
			str(F_("%1% (replaces %2%)") % info.version % info.installedVersion) : info.version);
		addLongFact(T_("Description: "), info.description, 3);
		addFact(T_("Author: "), info.author);
		addFact(T_("Website: "), info.website, true);
	}

	// What it asks to be allowed to do; each can be refused.
	{
		grid->addRow();
		auto asks = grid->addChild(dwt::GroupBox::Seed(T_("It asks to be allowed to")))->addChild(Grid::Seed(0, 1));
		asks->column(0).mode = GridInfo::FILL;
		asks->setSpacing(grid->getSpacing());

		const auto before = info.updating ? PluginManager::getInstance()->getPlugin(info.uuid).granted : 0;
		size_t count = 0;
		const auto* table = pluginCapabilities(count);
		for(size_t i = 0; i < count; ++i) {
			if(!(info.requested & table[i].bit))
				continue;
			asks->addRow();
			string text = table[i].description;
			if(info.updating && !(before & table[i].bit))
				text += string(" ") + _("(new in this version)");
			auto box = asks->addChild(CheckBox::Seed(Text::toT(text)));
			box->setChecked(true);
			abilities.emplace_back(box, table[i].bit);
		}
		if(abilities.empty()) {
			asks->addRow();
			asks->addChild(Label::Seed(T_("Nothing beyond reading what it is told about.")));
		}
	}

	// What can be checked about the package.
	{
		grid->addRow();
		auto details = grid->addChild(dwt::GroupBox::Seed(T_("Details")))->addChild(Grid::Seed(0, 2));
		details->column(1).mode = GridInfo::FILL;
		details->setSpacing(grid->getSpacing());

		auto addDetail = [details](const tstring& name, const string& value) {
			details->addRow();
			details->addChild(Label::Seed(name));
			details->addChild(Label::Seed(Text::toT(value)));
		};
		// In two lines: a hash in one would not fit.
		addDetail(T_("SHA-256: "), info.sha256.substr(0, info.sha256.size() / 2));
		addDetail(_T(""), info.sha256.substr(info.sha256.size() / 2));
		addDetail(T_("Size: "), Util::formatBytes(static_cast<int64_t>(info.binarySize)));
		if(!info.httpHosts.empty())
			addDetail(T_("Web sites: "), joined(info.httpHosts));
		if(!info.dependencies.empty())
			addDetail(T_("Needs: "), joined(info.dependencies));
		if(!info.settings.empty())
			addDetail(T_("Settings: "), str(F_("%1% of its own") % info.settings.size()));
	}

	{
		// A label does not wrap: one per line.
		for(const auto& line: { T_("A plugin is a program: install only plugins you trust."),
			T_("The abilities above limit what it may ask NoxDC++ to do,"),
			T_("not what its own code can do on this computer.") })
		{
			grid->addRow();
			grid->addChild(Label::Seed(line));
		}
	}

	{
		grid->addRow();
		auto cur = grid->addChild(Grid::Seed(1, 2));
		cur->column(0).mode = GridInfo::FILL;
		cur->column(0).align = GridInfo::BOTTOM_RIGHT;
		cur->setSpacing(grid->getSpacing());
		auto buttons = DialogControls::addDlgButtons(cur,
			[this] { handleOK(); },
			[this] { endDialog(IDCANCEL); });
		buttons.first->setText(info.updating ? T_("Update the plugin") : T_("Install the plugin"));
		cancel = buttons.second;
	}

	setText(info.updating ? T_("Updating a plugin") : T_("Adding a plugin"));

	layout();
	centerWindow();

	// Installing is not the answer an Enter key gives by accident: the focus starts on the way out.
	if(cancel)
		cancel->setFocus();

	return false;
}

void PluginInfoDlg::handleOK() {
	uint64_t approved = 0;
	for(const auto& ability: abilities) {
		if(ability.first->getChecked())
			approved |= ability.second;
	}

	try {
		PluginManager::getInstance()->install(info, approved);
		endDialog(IDOK);

	} catch(const Exception& e) {
		dwt::MessageBox(this).show(tstring(T_("Cannot install the plugin:")) + _T("\r\n\r\n") + Text::toT(e.getError()),
			Text::toT(info.name), dwt::MessageBox::BOX_OK, dwt::MessageBox::BOX_ICONSTOP);
		endDialog(IDCANCEL);
	}
}
