/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The two dialogs of plugins (win32/plugins/PluginInfoDlg and PluginSettingsDlg): what a package is and asks for, shown
// before anything is installed; and the settings a plugin declares.

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <QDialog>
#include <QList>

#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/PluginPackage.h>

class QCheckBox;
class QFormLayout;
class QPushButton;
class QScrollArea;

namespace nox {

/** What a plugin package contains and asks for. The abilities (capabilities) it asks for are check boxes: what is left
unchecked is not given to the plugin. Nothing is installed until the install button is pressed; the focus starts on
Cancel, so that no key press installs by accident. */
class PluginInfoDialog : public QDialog {
	Q_OBJECT

public:
	PluginInfoDialog(QWidget* parent, const dcpp::PluginPackageInfo& info);

	/** The abilities that are checked now. */
	uint64_t approved() const;
	/** The check boxes of the abilities the package asks for, with the ability each one stands for. */
	const std::vector<std::pair<QCheckBox*, uint64_t>>& abilities() const { return boxes; }
	QPushButton* installButton() const { return install; }
	QPushButton* cancelButton() const { return cancel; }

private:
	void handleInstall();

	const dcpp::PluginPackageInfo info;
	std::vector<std::pair<QCheckBox*, uint64_t>> boxes;
	QPushButton* install = nullptr;
	QPushButton* cancel = nullptr;
};

/** The settings a plugin declares in its manifest, as fields; what is valid is stored when the dialog is accepted, and what is
not is named, and the dialog stays for the user to fix it. When the screen is too short for all of them, they scroll, and the
buttons stay in sight below them. */
class PluginSettingsDialog : public QDialog {
	Q_OBJECT

public:
	PluginSettingsDialog(QWidget* parent, const dcpp::PluginInfo& plugin);
	~PluginSettingsDialog() override;

	void accept() override;
	/** The area the fields scroll in. */
	QScrollArea* scrollArea() const { return scroller; }

private:
	struct Field {
		const dcpp::PluginSettingDecl* decl;
		std::string before;
		std::function<std::string ()> read;
	};

	void addField(QFormLayout* form, const dcpp::PluginSettingDecl& decl);

	dcpp::PluginInfo plugin;       // the fields point into its settings
	std::vector<Field> fields;
	QScrollArea* scroller = nullptr;
	QMetaObject::Connection followFocus;   // brings the field the focus comes to into sight
};

} // namespace nox
