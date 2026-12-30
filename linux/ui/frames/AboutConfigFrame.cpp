/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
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

#include "Core.h"
#include "AboutConfigFrame.h"

#include "Convert.h"
#include "ListFilter.h"
#include "MenuTitle.h"
#include "StatusRow.h"
#include "TableState.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QAbstractTableModel>
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QTreeView>
#include <QVBoxLayout>

#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/private/DirectTransferManager.h>
#include <dcpp/util/Util.h>

namespace nox {

const char* const AboutConfigFrame::id = "AboutConfig";

namespace {

using dcpp::SettingsManager;

enum Column { Name, Status, Type, Value, ColumnCount };

/** One setting as the window shows it. */
struct Entry {
	int index = 0;
	SettingsManager::Types type = SettingsManager::TYPE_STRING;
	bool isDefault = true;
	QString name, status, typeName, value;

	QString text(int column) const {
		switch(column) {
		case Name: return name;
		case Status: return status;
		case Type: return typeName;
		case Value: return value;
		}
		return QString();
	}
};

/** Reads the value and whether it is the default (a setting that is not changed is "Default"). */
void read(Entry& entry) {
	auto* manager = SettingsManager::getInstance();
	std::string text;
	switch(entry.type) {
	case SettingsManager::TYPE_STRING:
		entry.isDefault = manager->isDefault(static_cast<SettingsManager::StrSetting>(entry.index));
		text = manager->get(static_cast<SettingsManager::StrSetting>(entry.index));
		break;
	case SettingsManager::TYPE_INT:
		entry.isDefault = manager->isDefault(static_cast<SettingsManager::IntSetting>(entry.index));
		text = std::to_string(manager->get(static_cast<SettingsManager::IntSetting>(entry.index)));
		break;
	case SettingsManager::TYPE_BOOL:
		entry.isDefault = manager->isDefault(static_cast<SettingsManager::BoolSetting>(entry.index));
		text = std::to_string(manager->get(static_cast<SettingsManager::BoolSetting>(entry.index)));
		break;
	case SettingsManager::TYPE_INT64:
		entry.isDefault = manager->isDefault(static_cast<SettingsManager::Int64Setting>(entry.index));
		text = std::to_string(manager->get(static_cast<SettingsManager::Int64Setting>(entry.index)));
		break;
	case SettingsManager::TYPE_FLOAT:
		entry.isDefault = manager->isDefault(static_cast<SettingsManager::FloatSetting>(entry.index));
		text = dcpp::Util::toString(manager->get(static_cast<SettingsManager::FloatSetting>(entry.index)));
		break;
	}
	entry.value = qs(text);
	entry.status = entry.isDefault ? AboutConfigFrame::tr("Default") : AboutConfigFrame::tr("User set");
}

bool makeEntry(int index, Entry& entry) {
	auto* manager = SettingsManager::getInstance();
	if(manager->getSettingTags()[index] == "SENTRY" || !manager->getType(index, entry.type)) {
		return false;
	}
	static const char* const typeNames[] = { "String", "Integer", "Boolean", "Int64", "Float" };
	entry.index = index;
	entry.name = qs(manager->getSettingTags()[index]);
	entry.typeName = QString::fromLatin1(typeNames[static_cast<int>(entry.type)]);
	read(entry);
	return true;
}

/** Stores a value that was typed. */
void write(const Entry& entry, const QString& value) {
	auto* manager = SettingsManager::getInstance();
	const auto text = ss(value);
	switch(entry.type) {
	case SettingsManager::TYPE_STRING:
		manager->set(static_cast<SettingsManager::StrSetting>(entry.index), text);
		break;
	case SettingsManager::TYPE_INT:
		manager->set(static_cast<SettingsManager::IntSetting>(entry.index), text);
		break;
	case SettingsManager::TYPE_BOOL:
		manager->set(static_cast<SettingsManager::BoolSetting>(entry.index), dcpp::Util::toInt(text) != 0);
		break;
	case SettingsManager::TYPE_INT64:
		manager->set(static_cast<SettingsManager::Int64Setting>(entry.index), dcpp::Util::toInt64(text));
		break;
	case SettingsManager::TYPE_FLOAT:
		manager->set(static_cast<SettingsManager::FloatSetting>(entry.index), dcpp::Util::toFloat(text));
		break;
	}
	if(dcpp::DirectTransferManager::available()) {
		dcpp::DirectTransferManager::getInstance()->configure();
	}
}

std::function<bool (QWidget*, const QString&, QString&)>& valuePrompt() {
	static std::function<bool (QWidget*, const QString&, QString&)> prompt;
	return prompt;
}

std::function<QString (QWidget*)>& exportPrompt() {
	static std::function<QString (QWidget*)> prompt;
	return prompt;
}

} // namespace

class AboutConfigModel : public QAbstractTableModel {
public:
	enum { SortRole = Qt::UserRole + 1 };

	using QAbstractTableModel::QAbstractTableModel;

	void setRows(QVector<Entry> entries) {
		beginResetModel();
		rows = std::move(entries);
		endResetModel();
	}

	const Entry& at(int row) const { return rows[row]; }

	int rowOfSetting(int index) const {
		for(int i = 0; i < rows.size(); ++i) {
			if(rows[i].index == index) {
				return i;
			}
		}
		return -1;
	}

	/** Reads a row's setting again (it was changed). */
	void refreshRow(int row) {
		read(rows[row]);
		Q_EMIT dataChanged(index(row, 0), index(row, ColumnCount - 1));
	}

	int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : static_cast<int>(rows.size()); }
	int columnCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : ColumnCount; }

	QVariant headerData(int section, Qt::Orientation orientation, int role) const override {
		if(orientation != Qt::Horizontal || role != Qt::DisplayRole) {
			return QVariant();
		}
		switch(section) {
		case Name: return AboutConfigFrame::tr("Setting name");
		case Status: return AboutConfigFrame::tr("Status");
		case Type: return AboutConfigFrame::tr("Type");
		case Value: return AboutConfigFrame::tr("Value");
		}
		return QVariant();
	}

	QVariant data(const QModelIndex& position, int role) const override {
		if(!position.isValid() || position.row() >= rows.size()) {
			return QVariant();
		}
		const auto& entry = rows[position.row()];
		switch(role) {
		case Qt::DisplayRole:
		case Qt::ToolTipRole:
		case SortRole:
			return entry.text(position.column());
		case Qt::FontRole:
			// A setting the user changed is in bold.
			if(!entry.isDefault) {
				QFont font = QApplication::font();
				font.setBold(true);
				return font;
			}
			break;
		}
		return QVariant();
	}

private:
	QVector<Entry> rows;
};

AboutConfigFrame::AboutConfigFrame(QWidget* parent) : Frame(QString::fromLatin1(id), parent) {
	setTitle(tr("About:config"));
	setIcon(resIcon("DCPlusPlus"));
	setHelpId("IDH_ABOUTCONFIG");

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 2);
	layout->setSpacing(4);

	disclaimer = new QLabel(this);
	disclaimer->setAlignment(Qt::AlignCenter);
	disclaimer->setWordWrap(true);
	disclaimer->setCursor(Qt::PointingHandCursor);
	disclaimer->setText(tr("Warning!\n"
		"Changing these settings can be harmful to the stability, security and performance of this application.\n"
		"You should only continue if you know what you're doing!\n"
		"Click here to proceed."));
	disclaimer->hide();
	disclaimer->installEventFilter(this);
	layout->addWidget(disclaimer);

	model = new AboutConfigModel(this);
	auto* proxy = new QSortFilterProxyModel(this);
	proxy->setSourceModel(model);
	proxy->setSortRole(AboutConfigModel::SortRole);
	proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
	table = new QTreeView(this);
	table->setAccessibleName(tr("Settings"));
	table->setModel(proxy);
	table->setRootIsDecorated(false);
	table->setUniformRowHeights(true);
	table->setSortingEnabled(true);
	table->setSelectionMode(QAbstractItemView::SingleSelection);
	table->setSelectionBehavior(QAbstractItemView::SelectRows);
	table->setContextMenuPolicy(Qt::CustomContextMenu);
	table->setItemsExpandable(false);
	const int widths[ColumnCount] = { 150, 70, 60, 400 };
	for(int i = 0; i < ColumnCount; ++i) {
		table->header()->resizeSection(i, widths[i]);
	}
	auto* settings = SettingsManager::getInstance();
	restoreColumns(table->header(), qs(settings->get(SettingsManager::ACFRAME_ORDER)), qs(settings->get(SettingsManager::ACFRAME_WIDTHS)));
	table->sortByColumn(Name, Qt::AscendingOrder);
	layout->addWidget(table, 1);

	auto* lower = new QHBoxLayout();
	{
		auto* box = new GroupBox(tr("F&ilter"), this);
		filterBox = box;
		setHelp(box, "IDH_ABOUT_CONFIG_FILTER");
		auto* inner = new QHBoxLayout(box);
		QStringList columns;
		QVector<bool> numerical;
		for(int i = 0; i < ColumnCount; ++i) {
			columns << model->headerData(i, Qt::Horizontal, Qt::DisplayRole).toString();
			numerical << false;
		}
		filter = new ListFilter(columns, numerical, box);
		filter->setPlaceholder(tr("Filter settings"));
		inner->addWidget(filter);
		lower->addWidget(box, 1);
	}
	{
		auto* box = new GroupBox(tr("Options"), this);
		optionsBox = box;
		auto* inner = new QHBoxLayout(box);
		const auto add = [box, inner](const QString& text, const char* help) {
			auto* button = new QPushButton(text, box);
			setHelp(button, help);
			inner->addWidget(button);
			return button;
		};
		modifyBox = add(tr("Modify value"), "IDH_ABOUT_CONFIG_MODIFY");
		defaultBox = add(tr("Set default value"), "IDH_ABOUT_CONFIG_SET_DEFAULT");
		saveBox = add(tr("Save settings now"), "IDH_ABOUT_CONFIG_SAVE");
		exportBox = add(tr("Export settings"), "IDH_ABOUT_CONFIG_EXPORT");
		refreshBox = add(tr("Refresh settings"), "IDH_ABOUT_CONFIG_REFRESH");
		lower->addWidget(box, 1);
	}
	layout->addLayout(lower);

	{
		auto* row = new StatusRow(this);
		statusLabel = row->message();
		matchLabel = row->addCell("matches");
		layout->addWidget(row);
	}

	connect(filter, &ListFilter::changed, this, &AboutConfigFrame::fillList);
	connect(modifyBox, &QPushButton::clicked, this, &AboutConfigFrame::modify);
	connect(defaultBox, &QPushButton::clicked, this, &AboutConfigFrame::setDefaultValue);
	connect(saveBox, &QPushButton::clicked, this, [this] {
		SettingsManager::getInstance()->save();
		updateStatus(tr("Settings saved"));
	});
	connect(exportBox, &QPushButton::clicked, this, &AboutConfigFrame::exportSettings);
	connect(refreshBox, &QPushButton::clicked, this, &AboutConfigFrame::fillList);
	connect(table, &QTreeView::doubleClicked, this, [this] { modify(); });
	connect(table, &QTreeView::customContextMenuRequested, this, &AboutConfigFrame::contextMenu);
	for(const auto key: { Qt::Key_Return, Qt::Key_Enter }) {
		connect(new QShortcut(QKeySequence(key), table, nullptr, nullptr, Qt::WidgetShortcut), &QShortcut::activated, this, [this] { modify(); });
	}
	connect(new QShortcut(QKeySequence(Qt::ALT | Qt::Key_I), this), &QShortcut::activated, this, [this] { filter->textBox()->setFocus(); });

	showDisclaimer();
	fillList();
	statusLabel->setText(tr("%1 settings loaded").arg(loaded));
	table->setFocus();
}

AboutConfigFrame::~AboutConfigFrame() {
	auto* settings = SettingsManager::getInstance();
	settings->set(SettingsManager::ACFRAME_ORDER, ss(columnOrder(table->header())));
	settings->set(SettingsManager::ACFRAME_WIDTHS, ss(columnWidths(table->header())));
}

bool AboutConfigFrame::eventFilter(QObject* watched, QEvent* event) {
	if(watched == disclaimer && event->type() == QEvent::MouseButtonRelease) {
		dismissDisclaimer();
		return true;
	}
	return Frame::eventFilter(watched, event);
}

QString AboutConfigFrame::statusText() const {
	return statusLabel->text();
}

QString AboutConfigFrame::matchText() const {
	return matchLabel->text();
}

int AboutConfigFrame::shown() const {
	return table->model()->rowCount();
}

void AboutConfigFrame::showDisclaimer() {
	// The warning shows until the user has clicked it once, and the list can't be used before.
	const bool warn = SettingsManager::getInstance()->get(SettingsManager::AC_DISCLAIM);
	disclaimer->setVisible(warn);
	table->setEnabled(!warn);
	filterBox->setEnabled(!warn);
	optionsBox->setEnabled(!warn);
}

void AboutConfigFrame::dismissDisclaimer() {
	SettingsManager::getInstance()->set(SettingsManager::AC_DISCLAIM, false);
	showDisclaimer();
	fillList();
	table->setFocus();
}

void AboutConfigFrame::fillList() {
	const auto preparation = filter->prepare();
	QVector<Entry> entries;
	loaded = 0;
	for(int i = 0; i < SettingsManager::SETTINGS_LAST; ++i) {
		Entry entry;
		if(!makeEntry(i, entry)) {
			continue;
		}
		++loaded;
		if(filter->isEmpty() || filter->match(preparation, [&entry](int column) { return entry.text(column); })) {
			entries.push_back(entry);
		}
	}
	visible = static_cast<int>(entries.size());
	model->setRows(std::move(entries));
	if(visible == 1) {
		table->setCurrentIndex(table->model()->index(0, 0));
	}
	updateStatus();
}

void AboutConfigFrame::updateStatus(const QString& text) {
	matchLabel->setText(loaded > visible ? tr("%1 Matched setting(s) found").arg(visible) : tr("No filtering terms specified"), true);
	if(!text.isEmpty()) {
		statusLabel->setText(text);
	}
}

bool AboutConfigFrame::select(const QString& name) {
	auto* proxy = table->model();
	for(int row = 0; row < proxy->rowCount(); ++row) {
		if(proxy->index(row, Name).data().toString() == name) {
			table->setCurrentIndex(proxy->index(row, 0));
			return true;
		}
	}
	return false;
}

QStringList AboutConfigFrame::rowOf(const QString& name) const {
	auto* proxy = table->model();
	for(int row = 0; row < proxy->rowCount(); ++row) {
		if(proxy->index(row, Name).data().toString() == name) {
			QStringList texts;
			for(int column = 0; column < ColumnCount; ++column) {
				texts << proxy->index(row, column).data().toString();
			}
			return texts;
		}
	}
	return QStringList();
}

void AboutConfigFrame::modify() {
	const auto current = table->currentIndex();
	if(!current.isValid()) {
		return;
	}
	auto* proxy = static_cast<QSortFilterProxyModel*>(table->model());
	const int row = proxy->mapToSource(current).row();
	const auto entry = model->at(row);

	if(entry.type == SettingsManager::TYPE_BOOL) {
		// A boolean has two values: it is switched, without a question.
		write(entry, entry.value.toInt() ? QStringLiteral("0") : QStringLiteral("1"));
		model->refreshRow(row);
		return;
	}

	QString value = entry.value;
	bool ok = false;
	if(valuePrompt()) {
		ok = valuePrompt()(this, entry.name, value);
	} else {
		ParamDialog dialog(this, tr("Enter a new value"), entry.name, value);
		if(dialog.exec() == QDialog::Accepted) {
			value = dialog.value();
			ok = true;
		}
	}
	if(ok) {
		write(entry, value);
		model->refreshRow(row);
	}
	table->setFocus();
}

void AboutConfigFrame::setDefaultValue() {
	const auto current = table->currentIndex();
	if(!current.isValid()) {
		return;
	}
	auto* proxy = static_cast<QSortFilterProxyModel*>(table->model());
	const int row = proxy->mapToSource(current).row();
	SettingsManager::getInstance()->unset(model->at(row).index);
	if(dcpp::DirectTransferManager::available()) {
		dcpp::DirectTransferManager::getInstance()->configure();
	}
	model->refreshRow(row);
	table->setFocus();
}

void AboutConfigFrame::exportSettings() {
	QString target;
	if(exportPrompt()) {
		target = exportPrompt()(this);
	} else {
		target = QFileDialog::getSaveFileName(this, tr("Export settings"), QStringLiteral("NoxDCPlusPlus.xml"), tr("XML files (*.xml);;All files (*)"));
	}
	if(!target.isEmpty()) {
		SettingsManager::getInstance()->save(ss(target));
		updateStatus(tr("Settings were exported to: %1").arg(target));
	}
}

QMenu* AboutConfigFrame::makeMenu() {
	const auto current = table->currentIndex();
	if(!current.isValid()) {
		return nullptr;
	}
	auto* proxy = static_cast<QSortFilterProxyModel*>(table->model());
	const auto entry = model->at(proxy->mapToSource(current).row());
	auto* menu = new QMenu(this);
	setMenuTitle(menu, icon(), entry.name);
	menu->addAction(entry.type == SettingsManager::TYPE_BOOL ? tr("&Toggle") : tr("&Modify"), this, &AboutConfigFrame::modify);
	menu->addSeparator();
	menu->addAction(tr("Copy &Name"), this, [name = entry.name] { QApplication::clipboard()->setText(name); });
	menu->addAction(tr("Copy &Value"), this, [value = entry.value] { QApplication::clipboard()->setText(value); });
	menu->addAction(tr("&Set Default Value"), this, &AboutConfigFrame::setDefaultValue);
	return menu;
}

void AboutConfigFrame::contextMenu(const QPoint& position) {
	// The row under the pointer is the one the menu is about.
	const auto under = table->indexAt(position);
	if(under.isValid()) {
		table->setCurrentIndex(under);
	}
	if(auto* menu = makeMenu()) {
		menu->setAttribute(Qt::WA_DeleteOnClose);
		menu->popup(table->viewport()->mapToGlobal(position));
	}
}

void AboutConfigFrame::setValuePrompt(std::function<bool (QWidget*, const QString&, QString&)> prompt) {
	valuePrompt() = std::move(prompt);
}

void AboutConfigFrame::setExportPrompt(std::function<QString (QWidget*)> prompt) {
	exportPrompt() = std::move(prompt);
}

} // namespace nox

