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
#include <climits>
#include <dcpp/core/header/format.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>
#include <win32/components/DialogControls.h>
#include <win32/util/ControlSeeds.h>
#include <win32/plugins/PluginSettingsDlg.h>

#include <dwt/widgets/Button.h>
#include <dwt/widgets/CheckBox.h>
#include <dwt/widgets/ComboBox.h>
#include <dwt/widgets/FolderDialog.h>
#include <dwt/widgets/Grid.h>
#include <dwt/widgets/GroupBox.h>
#include <dwt/widgets/LoadDialog.h>
#include <dwt/widgets/MessageBox.h>
#include <dwt/widgets/Spinner.h>
#include <dwt/widgets/TextBox.h>
#include <dwt/widgets/ToolTip.h>
#include <dwt/util/StringUtils.h>

using dwt::Grid;
using dwt::GridInfo;
using dwt::Spinner;

PluginSettingsDlg::PluginSettingsDlg(dwt::Widget* parent, const PluginInfo& plugin) :
GridDialog(parent, width),
plugin(plugin)
{
	onInitDialog([this] { return handleInitDialog(); });
}

bool PluginSettingsDlg::handleInitDialog() {
	grid = addChild(Grid::Seed(0, 1));
	grid->column(0).mode = GridInfo::FILL;
	grid->setSpacing(6);

	auto tip = addChild(dwt::ToolTip::Seed());
	onDestroy([tip] { tip->close(); });

	fields.reserve(plugin.settings.size());
	for(const auto& decl: plugin.settings)
		addField(decl, tip);

	{
		grid->addRow();
		auto cur = grid->addChild(Grid::Seed(1, 2));
		cur->column(0).mode = GridInfo::FILL;
		cur->column(0).align = GridInfo::BOTTOM_RIGHT;
		cur->setSpacing(grid->getSpacing());
		DialogControls::addDlgButtons(cur, [this] { handleOK(); }, [this] { endDialog(IDCANCEL); });
	}

	setText(str(TF_("%1% settings") % Text::toT(plugin.name)));

	layout();
	centerWindow();

	return false;
}

void PluginSettingsDlg::addField(const PluginSettingDecl& decl, const dwt::ToolTipPtr& tip) {
	auto* manager = PluginManager::getInstance();
	const auto current = manager->getSettingText(plugin.uuid, decl.key);
	// Text of the manifest, shown as it is: an ampersand is not a shortcut.
	const auto label = dwt::util::escapeMenu(Text::toT(decl.label.empty() ? decl.key : decl.label));
	const auto help = Text::toT(decl.help);

	grid->addRow();

	auto describe = [&](dwt::Widget* widget) {
		if(!help.empty())
			tip->setText(widget, help);
	};

	if(decl.type == "bool") {
		auto box = grid->addChild(CheckBox::Seed(label));
		box->setChecked(current == "1");
		describe(box);
		fields.push_back({ &decl, current == "1" ? "1" : "0", [box] { return string(box->getChecked() ? "1" : "0"); } });

	} else if(decl.type == "int") {
		auto cur = grid->addChild(dwt::GroupBox::Seed(label))->addChild(Grid::Seed(1, 1));
		cur->column(0).mode = GridInfo::FILL;
		auto box = cur->addChild(ControlSeeds::Dialog::intTextBox);
		box->setText(Text::toT(current));
		// The spinner works in int; a range beyond that is checked by the host when the value is stored.
		if(decl.hasRange && decl.min >= INT_MIN && decl.max <= INT_MAX && decl.min <= decl.max)
			cur->setWidget(cur->addChild(Spinner::Seed(static_cast<int>(decl.min), static_cast<int>(decl.max), box)));
		describe(box);
		fields.push_back({ &decl, current, [box] { return Text::fromT(box->getText()); } });

	} else if(decl.type == "choice") {
		auto box = grid->addChild(dwt::GroupBox::Seed(label))->addChild(ControlSeeds::Dialog::comboBox);
		int selected = 0, index = 0;
		for(const auto& choice: decl.choices) {
			box->addValue(Text::toT(choice.second.empty() ? choice.first : choice.second));
			if(choice.first == current)
				selected = index;
			++index;
		}
		box->setSelected(selected);
		describe(box);
		const auto* choices = &decl.choices;
		fields.push_back({ &decl, current, [box, choices] {
			const auto at = box->getSelected();
			return at >= 0 && static_cast<size_t>(at) < choices->size() ? (*choices)[static_cast<size_t>(at)].first : string();
		} });

	} else if(decl.type == "path") {
		auto cur = grid->addChild(dwt::GroupBox::Seed(label))->addChild(Grid::Seed(1, 3));
		cur->column(0).mode = GridInfo::FILL;
		cur->setSpacing(grid->getSpacing());
		auto box = cur->addChild(ControlSeeds::Dialog::textBox);
		box->setText(Text::toT(current));
		describe(box);
		cur->addChild(Button::Seed(T_("&File...")))->onClicked([this, box] {
			tstring path = box->getText();
			if(dwt::LoadDialog(this).addFilter(T_("All files"), _T("*.*")).open(path))
				box->setText(path);
		});
		cur->addChild(Button::Seed(T_("F&older...")))->onClicked([this, box] {
			tstring path = box->getText();
			if(dwt::FolderDialog(this).open(path))
				box->setText(path);
		});
		fields.push_back({ &decl, current, [box] { return Text::fromT(box->getText()); } });

	} else {
		// string and password
		auto box = grid->addChild(dwt::GroupBox::Seed(label))->addChild(ControlSeeds::Dialog::textBox);
		if(decl.type == "password")
			box->setPassword();
		box->setText(Text::toT(current));
		describe(box);
		fields.push_back({ &decl, current, [box] { return Text::fromT(box->getText()); } });
	}
}

void PluginSettingsDlg::handleOK() {
	auto* manager = PluginManager::getInstance();

	// Everything that is valid is stored; what is not is named, and the dialog stays for the user to fix it.
	tstring wrong;
	for(const auto& field: fields) {
		const auto value = field.read();
		if(value == field.before)
			continue;
		if(manager->setSettingText(plugin.uuid, field.decl->key, value) != DCAPI2_OK) {
			if(!wrong.empty())
				wrong += _T("\r\n");
			wrong += _T("- ") + Text::toT(field.decl->label.empty() ? field.decl->key : field.decl->label);
		}
	}

	if(wrong.empty()) {
		endDialog(IDOK);
		return;
	}

	dwt::MessageBox(this).show(tstring(T_("These settings were not saved because their values are not valid:")) + _T("\r\n\r\n") + wrong,
		Text::toT(plugin.name), dwt::MessageBox::BOX_OK, dwt::MessageBox::BOX_ICONEXCLAMATION);
}
