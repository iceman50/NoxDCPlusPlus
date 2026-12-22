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

#ifndef DCPLUSPLUS_WIN32_PLUGIN_SETTINGS_DLG_H
#define DCPLUSPLUS_WIN32_PLUGIN_SETTINGS_DLG_H

#include <functional>
#include <string>
#include <vector>

#include <dcpp/plugins/PluginManager.h>

#include <win32/dialog/GridDialog.h>

/** The settings a plugin declared in its manifest, as controls made from the declarations: the host stores
the values, so no plugin code runs in this dialog. */
class PluginSettingsDlg : public GridDialog
{
public:
	PluginSettingsDlg(dwt::Widget* parent, const dcpp::PluginInfo& plugin);

private:
	enum { width = 460 };

	struct Field {
		const dcpp::PluginSettingDecl* decl;
		std::string before;                        // the value the dialog started with, as text
		std::function<std::string ()> read;        // the value now, as text
	};

	bool handleInitDialog();
	void handleOK();
	void addField(const dcpp::PluginSettingDecl& decl, const dwt::ToolTipPtr& tip);

	const dcpp::PluginInfo plugin;
	std::vector<Field> fields;
};

#endif
