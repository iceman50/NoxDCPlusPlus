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
#include <algorithm>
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
#include <dwt/widgets/ScrolledContainer.h>
#include <dwt/widgets/Spinner.h>
#include <dwt/widgets/TextBox.h>
#include <dwt/widgets/ToolTip.h>
#include <dwt/util/GDI.h>
#include <dwt/util/StringUtils.h>

using dwt::Grid;
using dwt::GridInfo;
using dwt::Spinner;

namespace {

/** The rows of settings, the scroller's child: as wide as the scroller leaves room for, so that they never scroll
sideways, and as tall as they are. */
class SettingRows : public Grid {
public:
	explicit SettingRows(dwt::Widget* parent) : Grid(parent) {
		create(Seed(0, 1));
		// As addChild would: otherwise the rows paint in the system colors until a posted message gives them the
		// application's.
		finalizeAppearance();
	}

	dwt::Point getPreferredSize() override {
		auto size = Grid::getPreferredSize();
		RECT room = { };
		::GetClientRect(::GetParent(handle()), &room);
		// A vertical scrollbar will take part of the width.
		size.x = std::max<long>(0, room.right - (size.y > room.bottom ? getSystemMetric(SM_CXVSCROLL) : 0));
		return size;
	}
};

}

PluginSettingsDlg::PluginSettingsDlg(dwt::Widget* parent, const PluginInfo& plugin) :
GridDialog(parent, width),
plugin(plugin)
{
	onInitDialog([this] { return handleInitDialog(); });
}

bool PluginSettingsDlg::handleInitDialog() {
	grid = addChild(Grid::Seed(2, 1));
	grid->column(0).mode = GridInfo::FILL;
	// The settings get the height the buttons leave them: all they need, or less on a short screen, and then they scroll.
	grid->row(0).mode = GridInfo::FILL;
	grid->row(0).align = GridInfo::STRETCH;
	grid->setSpacing(6);

	scroller = grid->addChild(dwt::ScrolledContainer::Seed());
	rows = new SettingRows(scroller);
	rows->column(0).mode = GridInfo::FILL;
	rows->setSpacing(grid->getSpacing());

	auto tip = addChild(dwt::ToolTip::Seed());
	// A long help takes several lines instead of running off the screen.
	tip->setMaxTipWidth(static_cast<int>(width * dwt::util::dpiFactor()) * 9 / 10);
	onDestroy([tip] { tip->close(); });

	fields.reserve(plugin.settings.size());
	for(const auto& decl: plugin.settings)
		addField(decl, tip);

	{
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

	rows->addRow();

	auto describe = [&](dwt::Widget* widget) {
		if(!help.empty())
			tip->setText(widget, help);
	};

	if(decl.type == "bool") {
		auto box = rows->addChild(CheckBox::Seed(label));
		box->setChecked(current == "1");
		describe(box);
		follow(box, box);
		fields.push_back({ &decl, current == "1" ? "1" : "0", [box] { return string(box->getChecked() ? "1" : "0"); } });

	} else if(decl.type == "int") {
		auto group = rows->addChild(dwt::GroupBox::Seed(label));
		auto cur = group->addChild(Grid::Seed(1, 1));
		cur->column(0).mode = GridInfo::FILL;
		auto box = cur->addChild(ControlSeeds::Dialog::intTextBox);
		box->setText(Text::toT(current));
		// The spinner works in int; a range beyond that is checked by the host when the value is stored.
		if(decl.hasRange && decl.min >= INT_MIN && decl.max <= INT_MAX && decl.min <= decl.max)
			cur->setWidget(cur->addChild(Spinner::Seed(static_cast<int>(decl.min), static_cast<int>(decl.max), box)));
		describe(box);
		follow(box, group);
		fields.push_back({ &decl, current, [box] { return Text::fromT(box->getText()); } });

	} else if(decl.type == "choice") {
		auto group = rows->addChild(dwt::GroupBox::Seed(label));
		auto box = group->addChild(ControlSeeds::Dialog::comboBox);
		int selected = 0, index = 0;
		for(const auto& choice: decl.choices) {
			box->addValue(Text::toT(choice.second.empty() ? choice.first : choice.second));
			if(choice.first == current)
				selected = index;
			++index;
		}
		box->setSelected(selected);
		describe(box);
		follow(box, group);
		const auto* choices = &decl.choices;
		fields.push_back({ &decl, current, [box, choices] {
			const auto at = box->getSelected();
			return at >= 0 && static_cast<size_t>(at) < choices->size() ? (*choices)[static_cast<size_t>(at)].first : string();
		} });

	} else if(decl.type == "path") {
		auto group = rows->addChild(dwt::GroupBox::Seed(label));
		auto cur = group->addChild(Grid::Seed(1, 3));
		cur->column(0).mode = GridInfo::FILL;
		cur->setSpacing(rows->getSpacing());
		auto box = cur->addChild(ControlSeeds::Dialog::textBox);
		box->setText(Text::toT(current));
		describe(box);
		follow(box, group);
		auto file = cur->addChild(Button::Seed(T_("&File...")));
		file->onClicked([this, box] {
			tstring path = box->getText();
			if(dwt::LoadDialog(this).addFilter(T_("All files"), _T("*.*")).open(path))
				box->setText(path);
		});
		follow(file, group);
		auto folder = cur->addChild(Button::Seed(T_("F&older...")));
		folder->onClicked([this, box] {
			tstring path = box->getText();
			if(dwt::FolderDialog(this).open(path))
				box->setText(path);
		});
		follow(folder, group);
		fields.push_back({ &decl, current, [box] { return Text::fromT(box->getText()); } });

	} else {
		// string and password
		auto group = rows->addChild(dwt::GroupBox::Seed(label));
		auto box = group->addChild(ControlSeeds::Dialog::textBox);
		if(decl.type == "password")
			box->setPassword();
		box->setText(Text::toT(current));
		describe(box);
		follow(box, group);
		fields.push_back({ &decl, current, [box] { return Text::fromT(box->getText()); } });
	}
}

void PluginSettingsDlg::follow(dwt::Widget* control, dwt::Widget* field) {
	// Tab can move to a setting out of sight: it is scrolled into sight, with its name.
	control->addCallback(dwt::Message(WM_SETFOCUS), [this, field](const MSG&, LRESULT&) -> bool {
		scroller->ensureVisible(field);
		return false;
	});
}

void PluginSettingsDlg::layout() {
	const auto spacing = static_cast<long>(grid->getSpacing());
	const auto content = getContentRect();

	// As tall as the settings, but no taller than nine tenths of the screen the dialog opens on (without the
	// taskbar): then the settings scroll, and the buttons stay in sight. Their row fills what the buttons leave, so
	// the grid counts none of their height: it is added here.
	auto height = grid->getPreferredSize().y + scroller->getPreferredSize().y + spacing * 2;
	RECT frame = { 0, 0, 0, 0 };
	adjustContentRect(frame);                  // the title bar and the borders
	const dwt::Widget* root = getParent() ? getParent()->getRoot() : this;
	const auto room = root->getDesktopSize().height() * 9 / 10 - (frame.bottom - frame.top);
	if(room > 0 && height > room)
		height = room;

	grid->resize(dwt::Rectangle(content.left() + spacing, content.top() + spacing, content.width() - spacing * 2, height - spacing * 2));

	// The width stays as it is.
	RECT rect = { 0, 0, 0, height };
	adjustContentRect(rect);
	resize(dwt::Rectangle(getWindowRect().pos, dwt::Point(static_cast<long>(width * dwt::util::dpiFactor()), rect.bottom - rect.top)));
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
