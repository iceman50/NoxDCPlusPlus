/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "PluginBrowserFrame.h"

#include "Convert.h"
#include "Core.h"
#include "frames/ListFilter.h"
#include "MenuTitle.h"
#include "PluginDialogs.h"
#include "StatusRow.h"
#include "frames/TableState.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <algorithm>
#include <memory>
#include <utility>

#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStyle>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>

#include <dcpp/core/io/File.h>
#include <dcpp/core/version.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/PluginPackage.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::Exception;
using dcpp::HttpConnection;
using dcpp::PluginCatalog;
using dcpp::PluginManager;
using dcpp::SettingsManager;

const char* const PluginBrowserFrame::id = "PluginBrowser";

namespace {

enum Column { Name, Version, Status, Author, Size, Description, ColumnCount };
enum Role { SortRole = Qt::UserRole + 1, UuidRole };

QString officialAddress = QString::fromLatin1(PluginCatalog::ADDRESS);
std::string officialKey = PluginCatalog::PUBLIC_KEY;

/** Where a package is until the user has decided. */
std::string downloadFolder() {
	return dcpp::Util::getPath(dcpp::Util::PATH_USER_LOCAL) + "PluginDownloads" PATH_SEPARATOR_STR;
}

/** The lists that the user has added. */
QStringList ownLists() {
	return qs(SettingsManager::getInstance()->get(SettingsManager::PLUGIN_LISTS)).split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

void setOwnLists(const QStringList& addresses) {
	SettingsManager::getInstance()->set(SettingsManager::PLUGIN_LISTS, ss(addresses.join(QLatin1Char(' '))));
	SettingsManager::getInstance()->save();
}

QString stateText(PluginBrowserFrame::State state, const PluginCatalog::Plugin& plugin) {
	const auto installed = [&plugin] { return qs(PluginManager::getInstance()->getPlugin(plugin.uuid).version); };
	switch(state) {
	case PluginBrowserFrame::State::Available: return QCoreApplication::translate("PluginBrowserFrame", "Not installed");
	case PluginBrowserFrame::State::Update: return QCoreApplication::translate("PluginBrowserFrame", "Update (%1 is installed)").arg(installed());
	case PluginBrowserFrame::State::Installed: return QCoreApplication::translate("PluginBrowserFrame", "Installed");
	case PluginBrowserFrame::State::Newer: return QCoreApplication::translate("PluginBrowserFrame", "%1 is installed").arg(installed());
	case PluginBrowserFrame::State::OtherSystem: return QCoreApplication::translate("PluginBrowserFrame", "Not for this system");
	case PluginBrowserFrame::State::OtherProgram: return QCoreApplication::translate("PluginBrowserFrame", "For another version of NoxDC++");
	}
	return QString();
}

QString systems(const PluginCatalog::Plugin& plugin) {
	QStringList names;
	for(const auto& platform: plugin.platforms) {
		const auto name = platform == "pe-x64" ? QStringLiteral("Windows") : platform == "pe-arm64" ? QStringLiteral("Windows (ARM)") :
			platform == "elf-x64" ? QStringLiteral("Linux") : platform == "elf-arm64" ? QStringLiteral("Linux (ARM)") : QString();
		if(!name.isEmpty() && !names.contains(name)) {
			names << name;
		}
	}
	return names.join(QStringLiteral(", "));
}

/** The server of an address, in the letters that the address has (QUrl would show those of another alphabet, which can look the same). */
QString hostOf(const QString& address) {
	try {
		return qs(HttpConnection::parseUrl(ss(address)).host);
	} catch(const Exception&) {
		return address;
	}
}

QLabel* plainLabel(QWidget* parent) {
	auto* label = new QLabel(parent);
	label->setTextFormat(Qt::PlainText);
	label->setWordWrap(true);
	return label;
}

} // namespace

PluginBrowserFrame::PluginBrowserFrame(QWidget* parent) : Frame(QString::fromLatin1(id), parent) {
	setTitle(tr("Plugin Browser"));
	setIcon(resIcon("Plugins"));
	setHelpId("IDH_PLUGIN_BROWSER");

	auto* settings = SettingsManager::getInstance();
	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 2);
	layout->setSpacing(4);

	{
		auto* row = new QHBoxLayout();
		auto* label = new QLabel(tr("&List:"), this);
		row->addWidget(label);
		lists = new QComboBox(this);
		lists->setObjectName(QStringLiteral("pluginLists"));
		limitWidth(lists, 20);
		label->setBuddy(lists);
		setHelp(lists, "IDH_PLUGIN_BROWSER_LISTS");
		row->addWidget(lists, 1);
		auto* addButton = new QPushButton(tr("&Add a list..."), this);
		addButton->setObjectName(QStringLiteral("pluginListAdd"));
		setHelp(addButton, "IDH_PLUGIN_BROWSER_ADD");
		row->addWidget(addButton);
		removeButton = new QPushButton(tr("Re&move"), this);
		removeButton->setObjectName(QStringLiteral("pluginListRemove"));
		setHelp(removeButton, "IDH_PLUGIN_BROWSER_REMOVE");
		row->addWidget(removeButton);
		refreshButton = new QPushButton(tr("&Refresh"), this);
		refreshButton->setObjectName(QStringLiteral("pluginListRefresh"));
		setHelp(refreshButton, "IDH_PLUGIN_BROWSER_REFRESH");
		row->addWidget(refreshButton);
		layout->addLayout(row);

		connect(lists, &QComboBox::activated, this, &PluginBrowserFrame::load);
		connect(addButton, &QPushButton::clicked, this, &PluginBrowserFrame::addList);
		connect(removeButton, &QPushButton::clicked, this, &PluginBrowserFrame::removeList);
		connect(refreshButton, &QPushButton::clicked, this, &PluginBrowserFrame::load);
	}

	// Said for as long as such a list is shown.
	warning = new QFrame(this);
	warning->setObjectName(QStringLiteral("pluginListWarning"));
	warning->setFrameShape(QFrame::StyledPanel);
	{
		auto* row = new QHBoxLayout(warning);
		row->setContentsMargins(6, 4, 6, 4);
		auto* icon = new QLabel(warning);
		const int size = style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, this);
		icon->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxWarning, nullptr, this).pixmap(QSize(size, size), devicePixelRatioF()));
		row->addWidget(icon, 0, Qt::AlignTop);
		auto* text = plainLabel(warning);
		text->setText(tr("NoxDC++ has not checked this list, or the plugins in it. A plugin is a program: install only those of people you trust."));
		row->addWidget(text, 1);
	}
	warning->hide();
	layout->addWidget(warning);

	auto* splitter = new QSplitter(Qt::Horizontal, this);
	layout->addWidget(splitter, 1);

	const QStringList columns { tr("Plugin"), tr("Version"), tr("Status"), tr("Author"), tr("Size"), tr("Description") };
	model = new QStandardItemModel(0, ColumnCount, this);
	model->setHorizontalHeaderLabels(columns);
	model->horizontalHeaderItem(Size)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
	model->setSortRole(SortRole);
	table = new QTreeView(splitter);
	table->setObjectName(QStringLiteral("pluginCatalog"));
	table->setAccessibleName(tr("Plugins of the list"));
	table->setModel(model);
	table->setRootIsDecorated(false);
	table->setUniformRowHeights(true);
	table->setSortingEnabled(true);
	table->setAllColumnsShowFocus(true);
	table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	table->setSelectionMode(QAbstractItemView::SingleSelection);
	table->setSelectionBehavior(QAbstractItemView::SelectRows);
	table->setContextMenuPolicy(Qt::CustomContextMenu);
	table->setItemsExpandable(false);
	setHelp(table, "IDH_PLUGIN_BROWSER_PLUGINS");
	const int widths[ColumnCount] = { 150, 60, 160, 90, 70, 400 };
	for(int i = 0; i < ColumnCount; ++i) {
		table->header()->resizeSection(i, widths[i]);
	}
	restoreColumns(table->header(), qs(settings->get(SettingsManager::PLUGINSFRAME_ORDER)), qs(settings->get(SettingsManager::PLUGINSFRAME_WIDTHS)));
	settings->setDefault(SettingsManager::PLUGINSFRAME_SORT, tableSortSetting(Name, true));
	restoreSort(table, settings->get(SettingsManager::PLUGINSFRAME_SORT));
	splitter->addWidget(table);

	{
		auto* side = new QWidget(splitter);
		setHelp(side, "IDH_PLUGIN_BROWSER_DETAILS");
		auto* column = new QVBoxLayout(side);
		column->setContentsMargins(4, 0, 0, 0);
		nameLabel = plainLabel(side);
		nameLabel->setObjectName(QStringLiteral("pluginName"));
		auto font = nameLabel->font();
		font.setBold(true);
		font.setPointSizeF(font.pointSizeF() * 1.2);
		nameLabel->setFont(font);
		column->addWidget(nameLabel);
		stateLabel = plainLabel(side);
		stateLabel->setObjectName(QStringLiteral("pluginState"));
		column->addWidget(stateLabel);
		details = new QPlainTextEdit(side);
		details->setObjectName(QStringLiteral("pluginText"));
		details->setAccessibleName(tr("About the plugin"));
		details->setReadOnly(true);
		details->setTabChangesFocus(true);
		details->setLineWrapMode(QPlainTextEdit::WidgetWidth);
		column->addWidget(details, 1);
		// (Its text is made here of an address that has nothing in it that HTML would take for something else: validPluginWebsite.)
		websiteLabel = new QLabel(side);
		websiteLabel->setObjectName(QStringLiteral("pluginWebsite"));
		websiteLabel->setTextFormat(Qt::RichText);
		websiteLabel->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
		websiteLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		column->addWidget(websiteLabel);
		progress = new QProgressBar(side);
		progress->setRange(0, 1000);
		progress->setAccessibleName(tr("Download"));
		progress->hide();
		column->addWidget(progress);
		go = new QPushButton(tr("Install"), side);
		go->setObjectName(QStringLiteral("pluginGo"));
		setHelp(go, "IDH_PLUGIN_BROWSER_INSTALL");
		column->addWidget(go, 0, Qt::AlignLeft);
		splitter->addWidget(side);

		connect(websiteLabel, &QLabel::linkActivated, this, [this](const QString& link) { Q_EMIT linkRequested(QUrl(link)); });
		connect(go, &QPushButton::clicked, this, [this] { downloading.empty() ? install() : cancel(); });
	}
	keepSplitter(splitter, SettingsManager::PLUGINS_PANED_POS, 0.2, 0.8);

	{
		auto* row = new QHBoxLayout();
		auto* label = new QLabel(tr("Filter:"), this);
		row->addWidget(label);
		filter = new ListFilter(columns, QVector<bool>({ false, false, false, false, true, false }), this);
		filter->setPlaceholder(tr("Filter plugins"));
		setHelp(filter, "IDH_PLUGIN_BROWSER_FILTER");
		row->addWidget(filter, 1);
		layout->addLayout(row);
		new QShortcut(QKeySequence(Qt::ALT | Qt::Key_I), this, [this] { filter->textBox()->setFocus(); });
	}
	{
		auto* row = new StatusRow(this);
		statusLabel = row->message();
		setHelp(statusLabel, "IDH_PLUGIN_BROWSER_STATUS");
		countCell = row->addCell("plugins");
		layout->addWidget(row);
	}

	connect(filter, &ListFilter::changed, this, &PluginBrowserFrame::fill);
	connect(table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &PluginBrowserFrame::updateDetails);
	connect(table, &QTreeView::doubleClicked, this, &PluginBrowserFrame::install);
	connect(table, &QTreeView::customContextMenuRequested, this, &PluginBrowserFrame::contextMenu);

	// What a download has left that was stopped when the program closed.
	QDir(qs(downloadFolder())).removeRecursively();
	fillLists(officialAddress);
	load();
}

PluginBrowserFrame::~PluginBrowserFrame() {
	auto* settings = SettingsManager::getInstance();
	settings->set(SettingsManager::PLUGINSFRAME_ORDER, ss(columnOrder(table->header())));
	settings->set(SettingsManager::PLUGINSFRAME_WIDTHS, ss(columnWidths(table->header())));
	settings->set(SettingsManager::PLUGINSFRAME_SORT, sortSetting(table));
}

void PluginBrowserFrame::pretend(const QString& address, const std::string& key) {
	officialAddress = address;
	officialKey = key;
}

PluginBrowserFrame::State PluginBrowserFrame::stateOf(const PluginCatalog::Plugin& plugin) {
	if(!plugin.apiOffered) {
		return State::OtherProgram;
	}
	if(!plugin.forThisSystem()) {
		return State::OtherSystem;
	}
	const auto installed = PluginManager::getInstance()->getPlugin(plugin.uuid);
	if(installed.uuid.empty()) {
		return State::Available;
	}
	const int order = dcpp::comparePluginVersions(installed.version, plugin.version);
	return order < 0 ? State::Update : order > 0 ? State::Newer : State::Installed;
}

// ---- the lists ---------------------------------------------------------------------------------------------

QString PluginBrowserFrame::address() const {
	return lists->currentData().toString();
}

bool PluginBrowserFrame::officialChosen() const {
	return address() == officialAddress;
}

void PluginBrowserFrame::fillLists(const QString& chosen) {
	lists->clear();
	lists->addItem(tr("The plugins of NoxDC++"), officialAddress);
	for(const auto& each: ownLists()) {
		lists->addItem(each, each);
	}
	lists->setCurrentIndex(std::max(0, lists->findData(chosen)));
}

QString PluginBrowserFrame::listAddress(QString typed, QString& problem) {
	typed = typed.trimmed();
	if(!typed.isEmpty() && !typed.contains(QStringLiteral("://"))) {
		typed.prepend(QStringLiteral("https://"));
	}
	if(!typed.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
		problem = tr("The address of a list begins with https://");
		return QString();
	}
	static const QRegularExpression project(QStringLiteral("^https://(?:www\\.)?github\\.com/([\\w.-]+)/([\\w.-]+?)(?:\\.git)?/?$"), QRegularExpression::CaseInsensitiveOption);
	if(const auto match = project.match(typed); match.hasMatch()) {
		typed = QStringLiteral("https://github.com/%1/%2/releases/latest/download/plugins.xml").arg(match.captured(1), match.captured(2));
	}
	if(!dcpp::RemoteFile::secure(ss(typed))) {
		problem = tr("This is not the address of a list: %1").arg(typed);
		return QString();
	}
	if(QUrl(typed).path().endsWith(QStringLiteral(".dcext2"), Qt::CaseInsensitive)) {
		problem = tr("This is the address of a plugin, not of a list of plugins. Download it with your browser, and choose the file with File > Plugins > Add.");
		return QString();
	}
	return typed;
}

void PluginBrowserFrame::addList() {
	const QPointer<PluginBrowserFrame> self(this);
	QString typed, chosen;
	{
		ParamDialog dialog(window(), tr("Add a list of plugins"), tr("Address (https://...)"), QString());
		if(dialog.exec() != QDialog::Accepted || !self) {
			return;
		}
		typed = dialog.value();
	}
	if(typed.trimmed().isEmpty()) {
		return;
	}
	QString problem;
	chosen = listAddress(typed, problem);
	if(chosen.isEmpty()) {
		QMessageBox::warning(window(), tr("Add a list of plugins"), problem);
		return;
	}
	auto own = ownLists();
	if(chosen != officialAddress && !own.contains(chosen)) {
		const auto text = tr("NoxDC++ has not checked the list at %1, or the plugins in it.").arg(hostOf(chosen)) + QStringLiteral("\n\n") +
			tr("A plugin is a program, which can do on this computer what you can do. Add the list only when you trust the people who made it.") + QStringLiteral("\n\n") +
			tr("Add it?");
		if(QMessageBox::warning(window(), tr("Add a list of plugins"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes || !self) {
			return;
		}
		own << chosen;
		setOwnLists(own);
	}
	fillLists(chosen);
	load();
}

void PluginBrowserFrame::removeList() {
	if(officialChosen()) {
		return;
	}
	auto own = ownLists();
	own.removeAll(address());
	setOwnLists(own);
	fillLists(officialAddress);
	load();
}

void PluginBrowserFrame::load() {
	work.leave();
	downloading.clear();
	catalog.reset();
	const bool official = officialChosen();
	warning->setVisible(!official);
	removeButton->setEnabled(!official);
	fill();
	statusLabel->say(official ? tr("Downloading the list of plugins...") : tr("Downloading the list of plugins from %1...").arg(hostOf(address())));

	work.start([this, official, from = ss(address()), key = officialKey, proxy = SettingsManager::getInstance()->get(SettingsManager::HTTP_PROXY)](BackgroundWork::Task& task) {
		auto result = std::make_shared<std::optional<PluginCatalog>>();
		const auto error = BackgroundWork::attempt([&] {
			HttpConnection connection;
			auto options = task.transport(proxy);
			options.maxBody = PluginCatalog::MAX_SIZE;
			options.timeoutMs = 60000;
			std::string text;
			try {
				text = connection.downloadText(from, options);
			} catch(const Exception&) {
				if(connection.getStatusCode() == 404) {
					throw Exception(ss(tr("There is no plugin list at this address")));
				}
				throw;
			}
			*result = PluginCatalog::read(text, official, key);
		});
		task.end([this, error, result] { loaded(error, std::move(*result)); });
	});
	updateDetails();
}

void PluginBrowserFrame::loaded(const QString& error, std::optional<PluginCatalog> list) {
	catalog = std::move(list);
	fill();
	if(!catalog) {
		statusLabel->say(tr("The list of plugins could not be loaded: %1").arg(error));
		return;
	}
	auto text = tr("The list of plugins was loaded");
	if(const auto date = QDate::fromString(qs(catalog->date), Qt::ISODate); date.isValid()) {
		text = tr("The list of plugins was loaded (it is of %1)").arg(QLocale().toString(date, QLocale::ShortFormat));
	}
	if(catalog->refused > 0) {
		text += QStringLiteral("; ") + tr("plugins left out because what it says of them is not valid: %1").arg(catalog->refused);
	}
	statusLabel->say(text);
}

// ---- the plugins of a list ---------------------------------------------------------------------------------

const PluginCatalog::Plugin* PluginBrowserFrame::selected() const {
	const auto index = table->currentIndex();
	return index.isValid() ? find(ss(index.siblingAtColumn(Name).data(UuidRole).toString())) : nullptr;
}

const PluginCatalog::Plugin* PluginBrowserFrame::find(const std::string& uuid) const {
	if(!catalog) {
		return nullptr;
	}
	const auto found = std::find_if(catalog->plugins.begin(), catalog->plugins.end(), [&uuid](const PluginCatalog::Plugin& plugin) { return plugin.uuid == uuid; });
	return found != catalog->plugins.end() ? &*found : nullptr;
}

void PluginBrowserFrame::fill() {
	const auto* before = selected();
	const auto chosen = before ? before->uuid : downloading;
	model->removeRows(0, model->rowCount());
	int choose = -1;
	const auto preparation = filter->prepare();
	const auto count = catalog ? catalog->plugins.size() : 0;
	for(size_t i = 0; i < count; ++i) {
		const auto& plugin = catalog->plugins[i];
		// (A list has one line for it.)
		const QString texts[ColumnCount] = { qs(plugin.name), qs(plugin.version), stateText(stateOf(plugin), plugin), qs(plugin.author),
			qs(dcpp::Util::formatBytes(plugin.size)), qs(plugin.description).simplified() };
		if(!filter->isEmpty() && !filter->match(preparation, [&](int column) { return column == Size ? QString::number(plugin.size) : texts[column]; })) {
			continue;
		}
		QList<QStandardItem*> row;
		for(int column = 0; column < ColumnCount; ++column) {
			auto* item = new QStandardItem(texts[column]);
			item->setData(column == Size ? QVariant(static_cast<qlonglong>(plugin.size)) : QVariant(texts[column].toLower()), SortRole);
			if(column == Size) {
				item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
			}
			row << item;
		}
		row[Name]->setData(qs(plugin.uuid), UuidRole);
		model->appendRow(row);
	}
	table->sortByColumn(table->header()->sortIndicatorSection(), table->header()->sortIndicatorOrder());
	for(int row = 0; row < model->rowCount(); ++row) {
		if(!chosen.empty() && model->item(row, Name)->data(UuidRole).toString() == qs(chosen)) {
			choose = row;
		}
	}
	if(choose >= 0) {
		table->setCurrentIndex(model->index(choose, Name));
	}
	const auto shown = static_cast<size_t>(model->rowCount());
	countCell->setText(shown < count ? tr("Plugins: %1 / %2").arg(shown).arg(count) : tr("Plugins: %1").arg(count));
	updateDetails();
}

void PluginBrowserFrame::updateDetails() {
	const auto* plugin = selected();
	const bool under = !downloading.empty();
	progress->setVisible(under);
	websiteLabel->clear();
	if(under) {
		go->setText(tr("Cancel"));
		go->setEnabled(true);
	} else {
		const auto state = plugin ? stateOf(*plugin) : State::Installed;
		go->setText(state == State::Update ? tr("Update...") : tr("Install..."));
		go->setEnabled(plugin && (state == State::Available || state == State::Update));
	}

	const auto& website = plugin ? plugin->website : catalog ? catalog->website : dcpp::Util::emptyString;
	if(!website.empty()) {
		websiteLabel->setText(tr("Website: %1").arg(QStringLiteral("<a href=\"%1\">%1</a>").arg(qs(website).toHtmlEscaped())));
	}
	if(!plugin) {
		nameLabel->setText(catalog ? qs(catalog->name) : QString());
		stateLabel->clear();
		details->setPlainText(!catalog ? QString() : catalog->plugins.empty() ? tr("There are no plugins in this list.") : tr("Select a plugin to read about it."));
		return;
	}

	nameLabel->setText(qs(plugin->name));
	stateLabel->setText(stateText(stateOf(*plugin), *plugin));
	QStringList lines;
	if(!plugin->description.empty()) {
		lines << qs(plugin->description) << QString();
	}
	QStringList abilities;
	size_t count = 0;
	const auto* table = dcpp::pluginCapabilities(count);
	for(size_t i = 0; i < count; ++i) {
		if(plugin->capabilities & table[i].bit) {
			abilities << QStringLiteral("- ") + QString::fromUtf8(table[i].description);
		}
	}
	if(abilities.isEmpty()) {
		lines << tr("It asks for nothing beyond reading what it is told about.");
	} else {
		lines << tr("It asks to be allowed to:") << abilities;
	}
	lines << QString() << tr("Version: %1").arg(qs(plugin->version));
	if(!plugin->author.empty()) {
		lines << tr("Author: %1").arg(qs(plugin->author));
	}
	lines << tr("Size: %1").arg(qs(dcpp::Util::formatBytes(plugin->size)));
	if(const auto names = systems(*plugin); !names.isEmpty()) {
		lines << tr("For: %1").arg(names);
	}
	lines << tr("From: %1").arg(hostOf(qs(plugin->url)));
	details->setPlainText(lines.join(QLatin1Char('\n')));
}

void PluginBrowserFrame::pluginsChanged() {
	bool any = false;
	for(int row = 0; catalog && row < model->rowCount(); ++row) {
		const auto* plugin = find(ss(model->item(row, Name)->data(UuidRole).toString()));
		const auto text = plugin ? stateText(stateOf(*plugin), *plugin) : QString();
		if(auto* item = model->item(row, Status); item->text() != text) {
			item->setText(text);
			item->setData(text.toLower(), SortRole);
			any = true;
		}
	}
	if(any) {
		updateDetails();
	}
}

void PluginBrowserFrame::install() {
	const auto* plugin = selected();
	if(!plugin || !downloading.empty()) {
		return;
	}
	if(const auto state = stateOf(*plugin); state != State::Available && state != State::Update) {
		return;
	}
	downloading = plugin->uuid;
	progress->setValue(0);
	statusLabel->say(tr("Downloading %1...").arg(qs(plugin->name)));

	// (Each download has a file of its own: one that was stopped may not have noticed yet.)
	static unsigned count = 0;
	const auto file = downloadFolder() + std::to_string(++count) + '-' + plugin->fileName();
	work.leave();
	work.start([this, file, plugin = *plugin, proxy = SettingsManager::getInstance()->get(SettingsManager::HTTP_PROXY)](BackgroundWork::Task& task) {
		const auto error = BackgroundWork::attempt([&] {
			plugin.download(file, std::string(), task.transport(proxy), [&](int64_t done) {
				task.say([this, done, all = plugin.size] { progress->setValue(static_cast<int>(done * 1000 / all)); });
			});
			if(task.cancelled()) {
				dcpp::File::deleteFile(file);
			}
		});
		task.end([this, error, file, plugin] { downloaded(error, qs(file), plugin); });
	});
	updateDetails();
}

void PluginBrowserFrame::cancel() {
	work.leave();
	downloading.clear();
	statusLabel->say(tr("The download was canceled"));
	updateDetails();
}

void PluginBrowserFrame::downloaded(const QString& error, const QString& file, const PluginCatalog::Plugin& plugin) {
	downloading.clear();
	dcpp::PluginPackageInfo package;
	auto problem = error;
	if(problem.isEmpty()) {
		problem = BackgroundWork::attempt([&] {
			package = PluginManager::getInstance()->inspect(ss(file));
			plugin.check(package);
		});
		// (What is installed is what was read.)
		dcpp::File::deleteFile(ss(file));
	}
	QDir().rmdir(qs(downloadFolder()));
	updateDetails();
	const auto name = qs(plugin.name);
	if(!problem.isEmpty()) {
		statusLabel->say(tr("%1 was not installed: %2").arg(name, problem));
		QMessageBox::critical(window(), name, tr("Cannot install the plugin:") + QStringLiteral("\n\n") + problem);
		return;
	}
	const QPointer<PluginBrowserFrame> self(this);
	const bool official = catalog && catalog->official;
	const auto origin = official ? tr("the list of NoxDC++") : tr("%1, a list that NoxDC++ has not checked").arg(hostOf(address()));
	const bool installed = PluginInfoDialog(window(), package, origin).exec() == QDialog::Accepted;
	if(self) {
		statusLabel->say(installed ? tr("%1 %2 was installed").arg(name, qs(plugin.version)) : tr("%1 was not installed").arg(name));
	}
}

void PluginBrowserFrame::contextMenu(const QPoint& position) {
	const auto index = table->indexAt(position);
	if(!index.isValid()) {
		return;
	}
	table->setCurrentIndex(index);
	const auto* plugin = selected();
	if(!plugin) {
		return;
	}
	QMenu menu(this);
	setMenuTitle(&menu, icon(), qs(plugin->name));
	auto* installAction = menu.addAction(go->text(), go, &QPushButton::click);
	installAction->setEnabled(go->isEnabled());
	auto font = installAction->font();
	font.setBold(true);
	installAction->setFont(font);
	menu.addAction(tr("Open the &website"), this, [this, website = qs(plugin->website)] { Q_EMIT linkRequested(QUrl(website)); })->setEnabled(!plugin->website.empty());
	addCopyMenu(&menu, table);
	menu.exec(table->viewport()->mapToGlobal(position));
}

} // namespace nox
