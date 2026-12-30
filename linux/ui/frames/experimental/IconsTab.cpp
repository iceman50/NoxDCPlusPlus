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

#include "Core.h"
#include "IconsTab.h"

#include "Convert.h"
#include "LiveSettings.h"
#include "settings/SettingsPage.h"
#include "theme/IconPacks.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>

#include <algorithm>
#include <functional>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

using dcpp::SettingsManager;

namespace {

const char* const iconsHelp = "IDH_SETTINGS_EXPERIMENTAL_ICON_PACK";

enum { ColumnName, ColumnVersion, ColumnIcons, ColumnScheme, ColumnCount };

}

/** Paints a package's icons on a light and on a dark background, and names the one under the mouse. */
class IconsTab::Gallery : public QWidget {
public:
	Gallery(QWidget* parent, std::function<void (const QString&)> onHover) : QWidget(parent), onHover(std::move(onHover)) {
		setMouseTracking(true);
		setAccessibleName(IconsTab::tr("Icon package preview"));
		setMinimumWidth(cell() * 4 + 2 * padding());
	}

	void setIcons(std::vector<std::pair<QString, QIcon>>&& newIcons, int newSize) {
		icons = std::move(newIcons);
		size = newSize;
		setMinimumWidth(cell() * 4 + 2 * padding());
		fit();
		update();
	}

	int count() const { return static_cast<int>(icons.size()); }

	/** The file name of the icon at a point, in either panel. */
	QString nameAt(const QPoint& point) const {
		for(int panel = 0; panel < 2; ++panel) {
			for(size_t i = 0; i < icons.size(); ++i) {
				if(iconRect(i, panel, width()).contains(point)) {
					return icons[i].first;
				}
			}
		}
		return QString();
	}

	QSize sizeHint() const override {
		return QSize(cell() * 8 + 2 * padding(), 2 * panelHeight(std::max(width(), cell() * 8 + 2 * padding())));
	}

protected:
	void resizeEvent(QResizeEvent* event) override {
		QWidget::resizeEvent(event);
		fit();
	}

	void paintEvent(QPaintEvent*) override {
		QPainter painter(this);
		struct Panel { QColor background, text; QString title; };
		const Panel panels[] = {
			{ QColor(250, 250, 250), QColor(32, 32, 32), IconsTab::tr("On a light background") },
			{ QColor(32, 32, 32), QColor(230, 230, 230), IconsTab::tr("On a dark background") }
		};
		const int height = panelHeight(width());
		for(int panel = 0; panel < 2; ++panel) {
			const QRect area(0, panel * height, width(), panel == 1 ? std::max(this->height() - height, height) : height);
			painter.fillRect(area, panels[panel].background);
			painter.setPen(panels[panel].text);
			painter.drawText(QRect(padding(), area.top(), width() - 2 * padding(), headerHeight()), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
				painter.fontMetrics().elidedText(panels[panel].title, Qt::ElideRight, width() - 2 * padding()));
			for(size_t i = 0; i < icons.size(); ++i) {
				if(!icons[i].second.isNull()) {
					icons[i].second.paint(&painter, iconRect(i, panel, width()));
				}
			}
		}
	}

	void mouseMoveEvent(QMouseEvent* event) override {
		report(nameAt(event->position().toPoint()));
	}

	void leaveEvent(QEvent*) override {
		report(QString());
	}

private:
	int padding() const { return 8; }
	int cell() const { return size + 12; }
	int headerHeight() const { return 22; }

	int perRow(int width) const {
		return std::max(1, (width - 2 * padding()) / cell());
	}

	int panelHeight(int width) const {
		const int rows = (static_cast<int>(icons.size()) + perRow(width) - 1) / perRow(width);
		return headerHeight() + rows * cell() + padding();
	}

	/** Where icon `index` is drawn in panel `panel` (0 light, 1 dark). */
	QRect iconRect(size_t index, int panel, int width) const {
		const int row = static_cast<int>(index) / perRow(width);
		const int column = static_cast<int>(index) % perRow(width);
		return QRect(padding() + column * cell() + (cell() - size) / 2,
			panel * panelHeight(width) + headerHeight() + row * cell() + (cell() - size) / 2, size, size);
	}

	/** The height the icons need at this width, as the tab scrolls when they don't fit. */
	void fit() {
		const int needed = 2 * panelHeight(width());
		if(minimumHeight() != needed) {
			setMinimumHeight(needed);
			updateGeometry();
		}
	}

	void report(const QString& name) {
		if(name != hoveredName) {
			hoveredName = name;
			if(onHover) {
				onHover(name);
			}
		}
	}

	std::vector<std::pair<QString, QIcon>> icons;
	int size = 32;
	std::function<void (const QString&)> onHover;
	QString hoveredName;
};

const QList<int>& IconsTab::previewSizes() {
	static const QList<int> sizes { 16, 24, 32, 48 };
	return sizes;
}

IconsTab::IconsTab(LiveSettings& live, QWidget* parent) : ExperimentalTab(tr("Icons"), live, parent) {
}

IconsTab::~IconsTab() = default;

void IconsTab::build() {
	{
		auto* group = addGroup(Left, tr("Icon packages"), iconsHelp, true);
		auto* grid = groupGrid(group);
		list = new QTreeWidget(group);
		list->setColumnCount(ColumnCount);
		list->setHeaderLabels({ tr("Package"), tr("Version"), tr("Icons"), tr("Scheme") });
		list->setRootIsDecorated(false);
		list->setSelectionMode(QAbstractItemView::SingleSelection);
		list->setUniformRowHeights(true);
		list->setMinimumHeight(160);
		list->setAccessibleName(tr("Icon packages"));
		list->header()->setStretchLastSection(false);
		list->header()->setSectionResizeMode(ColumnName, QHeaderView::Stretch);
		list->header()->resizeSection(ColumnVersion, 70);
		list->header()->resizeSection(ColumnIcons, 56);
		list->header()->resizeSection(ColumnScheme, 70);
		setHelp(list, iconsHelp);
		grid->addWidget(list, nextRow(group), 0, 1, 4);
		grid->setRowStretch(grid->rowCount() - 1, 1);

		auto* buttons = new QHBoxLayout;
		use = new QPushButton(tr("&Use this package"), group);
		auto* browseButton = new QPushButton(tr("&Browse..."), group);
		auto* openFolder = new QPushButton(tr("Open &folder"), group);
		auto* reload = new QPushButton(tr("&Reload"), group);
		for(auto* button: { use, browseButton, openFolder, reload }) {
			setHelp(button, iconsHelp);
			buttons->addWidget(button);
		}
		buttons->addStretch(1);
		grid->addLayout(buttons, nextRow(group), 0, 1, 4);
		connect(use, &QPushButton::clicked, this, [this] { useSelected(); });
		connect(browseButton, &QPushButton::clicked, this, [this] { browse(); });
		connect(openFolder, &QPushButton::clicked, this, [] {
			QDesktopServices::openUrl(QUrl::fromLocalFile(IconPacks::directory()));
		});
		connect(reload, &QPushButton::clicked, this, [this] { fill(qs(SETTING(ICON_PACK))); });

		// Filled in once the packages are read; a line high already, so nothing moves then.
		status = new QLabel(QStringLiteral(" "), group);
		status->setTextFormat(Qt::PlainText);
		status->setWordWrap(true);
		setHelp(status, iconsHelp);
		grid->addWidget(status, nextRow(group), 0, 1, 4);
		addNote(group, tr("Packages are .dcico ZIP files containing info.xml and multi-resolution ICO files.\n"
			"Automatic uses Dark.dcico for the dark appearance and the built-in icons otherwise."), iconsHelp);

		connect(list, &QTreeWidget::itemSelectionChanged, this, [this] { showSelected(); });
		connect(list, &QTreeWidget::itemDoubleClicked, this, [this] { useSelected(); });
	}

	{
		auto* group = addGroup(Right, tr("Preview"), iconsHelp, true);
		auto* grid = groupGrid(group);
		auto* row = new QHBoxLayout;
		row->addWidget(new QLabel(tr("Icon size"), group));
		sizes = new QComboBox(group);
		sizes->setAccessibleName(tr("Preview icon size"));
		for(const int size: previewSizes()) {
			sizes->addItem(tr("%1 px").arg(size), size);
		}
		sizes->setCurrentIndex(2);
		setHelp(sizes, iconsHelp);
		row->addWidget(sizes);
		row->addStretch(1);
		grid->addLayout(row, nextRow(group), 0, 1, 4);

		hovered = new QLabel(QStringLiteral(" "), group);
		hovered->setTextFormat(Qt::PlainText);
		gallery = new Gallery(group, [this](const QString& name) { hovered->setText(name.isEmpty() ? QStringLiteral(" ") : name); });
		setHelp(gallery, iconsHelp);
		grid->addWidget(gallery, nextRow(group), 0, 1, 4);
		grid->setRowStretch(grid->rowCount() - 1, 1);
		setHelp(hovered, iconsHelp);
		grid->addWidget(hovered, nextRow(group), 0, 1, 4);
		connect(sizes, QOverload<int>::of(&QComboBox::activated), this, [this](int) { showSelected(); });
	}

	// Reading the packages and their icons waits until the tab is on screen.
	QTimer::singleShot(0, this, [this] { fill(qs(SETTING(ICON_PACK))); });
}

void IconsTab::refresh() {
	markInUse();
}

QWidget* IconsTab::galleryWidget() const {
	return gallery;
}

int IconsTab::galleryIconCount() const {
	return gallery ? gallery->count() : 0;
}

QStringList IconsTab::choiceSettings() const {
	QStringList result;
	for(const auto& choice: choices) {
		result << choice.setting;
	}
	return result;
}

QString IconsTab::iconNameAt(const QPoint& point) const {
	return gallery ? gallery->nameAt(point) : QString();
}

void IconsTab::fill(const QString& select) {
	QSignalBlocker blocker(list);
	choices.clear();
	list->clear();
	addChoice({ QString(), tr("Automatic (appearance-aware)"), QString(), QString(), QString() });
	addChoice({ QString::fromLatin1(IconPacks::embedded()), tr("Embedded icons (program)"), QString(), QString(), QString() });
	for(const auto& package: IconPacks::packages()) {
		addChoice({ package.path, package.name, package.version, QString::number(package.iconCount), package.scheme });
	}

	// A package chosen from elsewhere on disk.
	const auto inUse = qs(SETTING(ICON_PACK));
	for(const auto& path: { select, inUse }) {
		if(path.isEmpty() || path == QLatin1String(IconPacks::embedded())) {
			continue;
		}
		const bool known = std::any_of(choices.begin(), choices.end(), [&path](const Choice& choice) {
			return choice.setting.compare(path, Qt::CaseInsensitive) == 0;
		});
		if(known || !QFileInfo::exists(path)) {
			continue;
		}
		IconPacks::Package package;
		if(IconPacks::inspect(path, package)) {
			addChoice({ package.path, tr("%1 (external)").arg(package.name), package.version, QString::number(package.iconCount), package.scheme });
		}
	}

	int row = 0;
	for(size_t i = 0; i < choices.size(); ++i) {
		if(choices[i].setting.compare(select, Qt::CaseInsensitive) == 0) {
			row = static_cast<int>(i);
			break;
		}
	}
	filled = true;
	markInUse();
	blocker.unblock();
	// Nothing is selected after clear(), so this shows the row's preview.
	list->setCurrentItem(list->topLevelItem(row));
	showSelected();
}

void IconsTab::addChoice(const Choice& choice) {
	auto* item = new QTreeWidgetItem(list, { choice.name, choice.version, choice.icons, choice.scheme });
	item->setTextAlignment(ColumnIcons, Qt::AlignRight | Qt::AlignVCenter);
	setRowHelp(item, iconsHelp);
	choices.push_back(choice);
}

int IconsTab::selectedChoice() const {
	const auto items = list->selectedItems();
	if(items.isEmpty()) {
		return -1;
	}
	const int row = list->indexOfTopLevelItem(items.front());
	return row >= 0 && static_cast<size_t>(row) < choices.size() ? row : -1;
}

void IconsTab::markInUse() {
	if(choices.empty() || !status) {
		// Not listed yet.
		return;
	}
	const auto inUse = qs(SETTING(ICON_PACK));
	QString name;
	for(size_t i = 0; i < choices.size(); ++i) {
		const bool used = choices[i].setting.compare(inUse, Qt::CaseInsensitive) == 0;
		const auto text = used ? tr("%1 (in use)").arg(choices[i].name) : choices[i].name;
		auto* item = list->topLevelItem(static_cast<int>(i));
		if(item->text(ColumnName) != text) {
			item->setText(ColumnName, text);
		}
		if(used) {
			name = choices[i].name;
		}
	}
	const auto statusText = name.isEmpty() ? tr("The package in use can't be found; the built-in icons are shown.") :
		tr("In use: %1. Windows that are already open keep their icons until NoxDC++ restarts.").arg(name);
	if(status->text() != statusText) {
		status->setText(statusText);
	}
	const int selected = selectedChoice();
	use->setEnabled(selected >= 0 && choices[static_cast<size_t>(selected)].setting.compare(inUse, Qt::CaseInsensitive) != 0);
}

void IconsTab::showSelected() {
	const int selected = selectedChoice();
	if(selected < 0 || !gallery) {
		return;
	}
	const auto& choice = choices[static_cast<size_t>(selected)];
	const int size = sizes->currentData().toInt() > 0 ? sizes->currentData().toInt() : 32;

	// Automatic previews the package it picks for the current appearance.
	const IconPacks::Preview preview(choice.setting.isEmpty() ? IconPacks::resolvePackage(QString()) : choice.setting);
	std::vector<std::pair<QString, QIcon>> icons;
	for(const auto& file: IconPacks::iconFiles()) {
		icons.emplace_back(file, preview.load(file));
	}
	gallery->setIcons(std::move(icons), size);
	use->setEnabled(choice.setting.compare(qs(SETTING(ICON_PACK)), Qt::CaseInsensitive) != 0);
}

void IconsTab::selectRow(int row) {
	if(row >= 0 && row < list->topLevelItemCount()) {
		list->setCurrentItem(list->topLevelItem(row));
	}
}

void IconsTab::useSelected() {
	const int selected = selectedChoice();
	if(selected < 0) {
		return;
	}
	const auto setting = choices[static_cast<size_t>(selected)].setting;
	if(ss(setting) != SETTING(ICON_PACK)) {
		SettingsManager::getInstance()->set(SettingsManager::ICON_PACK, ss(setting));
		live.notify(SettingsManager::ICON_PACK);
	}
	markInUse();
}

void IconsTab::browse() {
	const auto path = QFileDialog::getOpenFileName(this, tr("Browse"), IconPacks::directory(),
		tr("NoxDC++ icon packages (*.dcico);;All files (*)"));
	if(path.isEmpty()) {
		return;
	}
	IconPacks::Package package;
	QString error;
	if(IconPacks::inspect(path, package, &error)) {
		fill(path);
	} else {
		QMessageBox::critical(this, tr("Icon package"), tr("Unable to load the icon package:\n%1").arg(error));
	}
}

}
