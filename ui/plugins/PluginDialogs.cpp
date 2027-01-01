/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "PluginDialogs.h"

#include "Convert.h"
#include "FileDialogs.h"
#include "FormArea.h"
#include "settings/SettingsPage.h"

#include <algorithm>
#include <climits>
#include <string>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

#include <dcpp/core/version.h>
#include <dcpp/plugins/dcapi2.h>
#include <dcpp/util/Util.h>

namespace nox {

using namespace dcpp;

namespace {

QString joined(const std::vector<std::string>& list) {
	QStringList parts;
	for(const auto& item: list) {
		parts << qs(item);
	}
	return parts.join(QStringLiteral(", "));
}

/** The label of a row of a form: plain text, as everything a plugin says about itself (a form makes its own labels from a
string, and a label takes a string that looks like markup for markup). */
QLabel* plainLabel(const QString& text, QWidget* parent) {
	auto* label = new QLabel(text, parent);
	label->setTextFormat(Qt::PlainText);
	return label;
}

/** The tooltip of a control: plain text (a tooltip, too, shows what looks like markup as markup). */
QString plainTip(const QString& text) {
	return QStringLiteral("<p style=\"white-space:pre-wrap\">%1</p>").arg(text.toHtmlEscaped());
}

/** Text of a plugin for a check box: an ampersand is not a shortcut. */
QString literal(QString text) {
	return text.replace(QLatin1Char('&'), QStringLiteral("&&"));
}

/** A value that is plain text (what a plugin says about itself is never taken as markup), which can be selected and copied. */
QLabel* valueLabel(const QString& text, QWidget* parent) {
	auto* label = new QLabel(text.isEmpty() ? QCoreApplication::translate("PluginDialogs", "<Information unavailable>") : text, parent);
	label->setTextFormat(Qt::PlainText);
	label->setWordWrap(true);
	label->setTextInteractionFlags(Qt::TextSelectableByMouse);
	return label;
}

/** The address of a plugin's web site, as a link that opens in the browser. The text comes from the plugin: only a web
page is opened. */
QLabel* websiteLabel(const std::string& website, QWidget* parent) {
	if(website.empty()) {
		return valueLabel(QString(), parent);
	}
	const auto address = qs(website);
	auto* label = new QLabel(parent);
	label->setTextFormat(Qt::RichText);
	label->setText(QStringLiteral("<a href=\"%1\">%1</a>").arg(address.toHtmlEscaped()));
	label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::TextBrowserInteraction);
	label->setWordWrap(true);
	QObject::connect(label, &QLabel::linkActivated, label, [](const QString& target) {
		if(target.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) || target.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
			QDesktopServices::openUrl(QUrl(target));
		}
	});
	return label;
}

/** A read-only box a number of lines high, which wraps and scrolls (a description can be long). */
QPlainTextEdit* longText(const QString& text, int lines, QWidget* parent) {
	auto* box = new QPlainTextEdit(parent);
	box->setReadOnly(true);
	box->setLineWrapMode(QPlainTextEdit::WidgetWidth);
	box->setPlainText(text);
	const QFontMetrics metrics(box->font());
	box->setFixedHeight(metrics.lineSpacing() * lines + static_cast<int>(box->document()->documentMargin()) * 2 + box->frameWidth() * 2 + 2);
	return box;
}

} // namespace

// ---- what a package is and asks for ------------------------------------------------------------------------

PluginInfoDialog::PluginInfoDialog(QWidget* parent, const PluginPackageInfo& info, const QString& origin) : QDialog(parent), info(info) {
	setWindowTitle(info.updating ? tr("Updating a plugin") : tr("Adding a plugin"));
	setObjectName(QStringLiteral("pluginInfoDialog"));
	setMinimumWidth(480);

	auto* column = new QVBoxLayout(this);
	// What is said of it, which a small screen may not have the room for; the warning and the buttons are always there.
	auto* page = new QWidget;
	auto* groups = new QVBoxLayout(page);
	groups->setContentsMargins(0, 0, 0, 0);

	// Which plugin it is, and what it would replace.
	{
		auto* facts = new QGroupBox(info.updating ? tr("Updating a plugin") : tr("Adding a plugin"), page);
		auto* form = new QFormLayout(facts);
		form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
		form->addRow(tr("Name: "), valueLabel(qs(info.name), facts));
		form->addRow(tr("Version: "), valueLabel(info.updating && !info.installedVersion.empty() ?
			tr("%1 (replaces %2)").arg(qs(info.version), qs(info.installedVersion)) : qs(info.version), facts));
		if(info.description.empty()) {
			form->addRow(tr("Description: "), valueLabel(QString(), facts));
		} else {
			auto* description = longText(qs(info.description), 3, facts);
			description->setObjectName(QStringLiteral("pluginDescription"));
			form->addRow(tr("Description: "), description);
		}
		form->addRow(tr("Author: "), valueLabel(qs(info.author), facts));
		form->addRow(tr("Website: "), websiteLabel(info.website, facts));
		if(!origin.isEmpty()) {
			auto* from = valueLabel(origin, facts);
			from->setObjectName(QStringLiteral("pluginOrigin"));
			form->addRow(tr("From: "), from);
		}
		groups->addWidget(facts);
	}

	// What it asks to be allowed to do; each can be refused.
	{
		auto* asks = new QGroupBox(tr("It asks to be allowed to"), page);
		auto* list = new QVBoxLayout(asks);
		const auto before = info.updating ? PluginManager::getInstance()->getPlugin(info.uuid).granted : 0;
		size_t count = 0;
		const auto* table = pluginCapabilities(count);
		for(size_t i = 0; i < count; ++i) {
			if(!(info.requested & table[i].bit)) {
				continue;
			}
			QString text = QString::fromUtf8(table[i].description);
			if(info.updating && !(before & table[i].bit)) {
				text += QLatin1Char(' ') + tr("(new in this version)");
			}
			auto* box = new QCheckBox(text, asks);
			box->setObjectName(QStringLiteral("ability:") + QString::fromUtf8(table[i].name));
			box->setChecked(true);
			list->addWidget(box);
			boxes.emplace_back(box, table[i].bit);
		}
		if(boxes.empty()) {
			list->addWidget(new QLabel(tr("Nothing beyond reading what it is told about."), asks));
		}
		groups->addWidget(asks);
	}

	// What can be checked about the package.
	{
		auto* details = new QGroupBox(tr("Details"), page);
		auto* form = new QFormLayout(details);
		form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
		// In two lines: a hash in one would not fit.
		auto* hash = new QLabel(qs(info.sha256.substr(0, info.sha256.size() / 2)) + QLatin1Char('\n') + qs(info.sha256.substr(info.sha256.size() / 2)), details);
		hash->setObjectName(QStringLiteral("pluginHash"));
		hash->setTextInteractionFlags(Qt::TextSelectableByMouse);
		hash->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
		form->addRow(tr("SHA-256: "), hash);
		form->addRow(tr("Size: "), valueLabel(qs(Util::formatBytes(static_cast<int64_t>(info.binarySize))), details));
		if(!info.httpHosts.empty()) {
			form->addRow(tr("Web sites: "), valueLabel(joined(info.httpHosts), details));
		}
		if(!info.dependencies.empty()) {
			form->addRow(tr("Needs: "), valueLabel(joined(info.dependencies), details));
		}
		if(!info.settings.empty()) {
			form->addRow(tr("Settings: "), valueLabel(tr("%1 of its own").arg(info.settings.size()), details));
		}
		groups->addWidget(details);
	}
	groups->addStretch(1);
	auto* scroller = new FormArea(page, this);
	scroller->setObjectName(QStringLiteral("pluginInfoScroll"));
	column->addWidget(scroller, 1);

	{
		auto* warning = new QLabel(tr("A plugin is a program: install only plugins you trust.") + QLatin1Char('\n') +
			tr("The abilities above limit what it may ask %1 to do,").arg(QStringLiteral(APPNAME)) + QLatin1Char('\n') +
			tr("not what its own code can do on this computer."), this);
		warning->setObjectName(QStringLiteral("pluginWarning"));
		column->addWidget(warning);
	}

	{
		auto* buttons = new QHBoxLayout();
		buttons->addStretch(1);
		install = new QPushButton(info.updating ? tr("Update the plugin") : tr("Install the plugin"), this);
		install->setObjectName(QStringLiteral("pluginInstall"));
		connect(install, &QPushButton::clicked, this, &PluginInfoDialog::handleInstall);
		buttons->addWidget(install);
		cancel = new QPushButton(tr("Cancel"), this);
		cancel->setObjectName(QStringLiteral("pluginCancel"));
		connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
		buttons->addWidget(cancel);
		column->addLayout(buttons);
	}

	// Installing is not the answer an Enter key gives by accident: the focus starts on the way out.
	install->setAutoDefault(false);
	cancel->setAutoDefault(true);
	cancel->setDefault(true);
	cancel->setFocus();
	fitToScreen(this, 480);
}

uint64_t PluginInfoDialog::approved() const {
	uint64_t mask = 0;
	for(const auto& box: boxes) {
		if(box.first->isChecked()) {
			mask |= box.second;
		}
	}
	return mask;
}

void PluginInfoDialog::handleInstall() {
	try {
		PluginManager::getInstance()->install(info, approved());
		accept();
	} catch(const Exception& e) {
		QMessageBox::critical(this, qs(info.name), tr("Cannot install the plugin:") + QStringLiteral("\n\n") + qs(e.getError()));
		reject();
	}
}

// ---- the settings of a plugin ------------------------------------------------------------------------------

PluginSettingsDialog::PluginSettingsDialog(QWidget* parent, const PluginInfo& plugin) : QDialog(parent), plugin(plugin) {
	setWindowTitle(tr("%1 settings").arg(qs(plugin.name)));
	setObjectName(QStringLiteral("pluginSettingsDialog"));
	setMinimumWidth(440);

	auto* column = new QVBoxLayout(this);
	// The settings scroll when the screen is too short for all of them; the buttons stay in sight below them.
	auto* page = new QWidget(this);
	auto* form = new QFormLayout(page);
	form->setContentsMargins(0, 0, 0, 0);
	form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

	fields.reserve(this->plugin.settings.size());
	for(const auto& decl: this->plugin.settings) {
		addField(form, decl);
	}
	scroller = new FormArea(page, this);
	scroller->setObjectName(QStringLiteral("pluginSettingsScroll"));
	column->addWidget(scroller, 1);

	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted, this, &PluginSettingsDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	column->addWidget(buttons);

	fitToScreen(this, 440);
}

void PluginSettingsDialog::addField(QFormLayout* form, const PluginSettingDecl& decl) {
	auto* manager = PluginManager::getInstance();
	const auto current = manager->getSettingText(plugin.uuid, decl.key);
	const auto label = qs(decl.label.empty() ? decl.key : decl.label);
	const auto help = qs(decl.help);
	const auto name = QStringLiteral("setting:") + qs(decl.key);

	auto describe = [&](QWidget* widget) {
		widget->setObjectName(name);
		widget->setAccessibleName(label);
		if(!help.isEmpty()) {
			widget->setToolTip(plainTip(help));
		}
	};

	if(decl.type == "bool") {
		auto* box = new QCheckBox(literal(label), this);
		box->setChecked(current == "1");
		describe(box);
		form->addRow(box);
		fields.push_back({ &decl, current == "1" ? "1" : "0", [box] { return std::string(box->isChecked() ? "1" : "0"); } });

	} else if(decl.type == "int") {
		// A spin box when the range fits in an int; the host checks the range when the value is stored either way.
		if(decl.hasRange && decl.min >= INT_MIN && decl.max <= INT_MAX && decl.min <= decl.max) {
			auto* box = new QSpinBox(this);
			box->setRange(static_cast<int>(decl.min), static_cast<int>(decl.max));
			bool ok = false;
			const auto value = qs(current).toLongLong(&ok);
			box->setValue(ok ? static_cast<int>(std::max<qint64>(decl.min, std::min<qint64>(decl.max, value))) : static_cast<int>(decl.min));
			describe(box);
			form->addRow(plainLabel(label + QLatin1Char(':'), this), box);
			fields.push_back({ &decl, current, [box] { return std::to_string(box->value()); } });
		} else {
			auto* box = new QLineEdit(qs(current), this);
			box->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("-?[0-9]{0,18}")), box));
			describe(box);
			form->addRow(plainLabel(label + QLatin1Char(':'), this), box);
			fields.push_back({ &decl, current, [box] { return ss(box->text()); } });
		}

	} else if(decl.type == "choice") {
		auto* box = new QComboBox(this);
		limitWidth(box, 16);
		int selected = 0, index = 0;
		for(const auto& choice: decl.choices) {
			box->addItem(qs(choice.second.empty() ? choice.first : choice.second), qs(choice.first));
			if(choice.first == current) {
				selected = index;
			}
			++index;
		}
		box->setCurrentIndex(selected);
		describe(box);
		form->addRow(plainLabel(label + QLatin1Char(':'), this), box);
		fields.push_back({ &decl, current, [box] { return ss(box->currentData().toString()); } });

	} else if(decl.type == "path") {
		auto* row = new QWidget(this);
		auto* line = new QHBoxLayout(row);
		line->setContentsMargins(0, 0, 0, 0);
		auto* box = new QLineEdit(qs(current), row);
		describe(box);
		line->addWidget(box, 1);
		auto* file = new QPushButton(tr("&File..."), row);
		connect(file, &QPushButton::clicked, this, [this, box] {
			const auto path = filedialogs::openFile(this, QString(), box->text());
			if(!path.isEmpty()) {
				box->setText(path);
			}
		});
		line->addWidget(file);
		auto* folder = new QPushButton(tr("F&older..."), row);
		connect(folder, &QPushButton::clicked, this, [this, box] {
			const auto path = filedialogs::folder(this, QString(), box->text());
			if(!path.isEmpty()) {
				box->setText(path);
			}
		});
		line->addWidget(folder);
		form->addRow(plainLabel(label + QLatin1Char(':'), this), row);
		fields.push_back({ &decl, current, [box] { return ss(box->text()); } });

	} else {
		// string and password
		auto* box = new QLineEdit(qs(current), this);
		if(decl.type == "password") {
			box->setEchoMode(QLineEdit::Password);
		}
		describe(box);
		form->addRow(plainLabel(label + QLatin1Char(':'), this), box);
		fields.push_back({ &decl, current, [box] { return ss(box->text()); } });
	}
}

void PluginSettingsDialog::accept() {
	auto* manager = PluginManager::getInstance();

	// Everything that is valid is stored; what is not is named, and the dialog stays for the user to fix it.
	QStringList wrong;
	for(auto& field: fields) {
		const auto value = field.read();
		if(value == field.before) {
			continue;
		}
		if(manager->setSettingText(plugin.uuid, field.decl->key, value) == DCAPI2_OK) {
			field.before = value;
		} else {
			wrong << QStringLiteral("- ") + qs(field.decl->label.empty() ? field.decl->key : field.decl->label);
		}
	}

	if(wrong.isEmpty()) {
		QDialog::accept();
		return;
	}
	QMessageBox::warning(this, qs(plugin.name), tr("These settings were not saved because their values are not valid:") +
		QStringLiteral("\n\n") + wrong.join(QLatin1Char('\n')));
}

} // namespace nox
