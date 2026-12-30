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

#include "ShareProfileBox.h"

#include "Convert.h"
#include "Core.h"

#include <QCheckBox>
#include <QHeaderView>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <map>

#include <dcpp/share/ShareManager.h>
#include <dcpp/util/Util.h>

namespace nox {

ShareProfileBox::ShareProfileBox(QWidget* parent) : QGroupBox(tr("Shared folders"), parent) {
	auto* layout = new QVBoxLayout(this);
	inherit = new QCheckBox(tr("Use the default share on this hub"), this);
	folders = new QTreeWidget(this);
	folders->setAccessibleName(tr("Shared folders"));
	folders->setColumnCount(3);
	folders->setHeaderLabels({ tr("Virtual folder"), tr("Shared directories"), tr("Hashed size") });
	folders->setRootIsDecorated(false);
	folders->header()->resizeSection(0, 120);
	folders->header()->resizeSection(1, 240);
	layout->addWidget(inherit);
	layout->addWidget(folders, 1);

	connect(inherit, &QCheckBox::clicked, this, [this](bool checked) {
		if(checked) {
			fill(std::nullopt);
		}
	});
	connect(folders, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int) { onItemChanged(item); });
}

void ShareProfileBox::setInherited(const QString& text, const std::optional<std::set<std::string>>& folders_) {
	inherit->setText(text);
	inherited = folders_;
	if(inherit->isChecked()) {
		fill(std::nullopt);
	}
}

void ShareProfileBox::setProfile(const std::optional<std::set<std::string>>& profile) {
	inherit->setChecked(!profile);
	fill(profile);
}

std::optional<std::set<std::string>> ShareProfileBox::profile() const {
	if(inherit->isChecked()) {
		return std::nullopt;
	}
	return selected;
}

void ShareProfileBox::fill(const std::optional<std::set<std::string>>& profile) {
	updating = true;
	folders->clear();
	folderPaths.clear();
	selected.clear();

	auto* shares = dcpp::ShareManager::getInstance();
	// Virtual names are case-insensitive: folders shared as "Movies" and "movies" are one folder.
	std::map<std::string, std::set<std::string>, dcpp::noCaseStringLess> grouped;
	for(const auto& item : shares->getDirectories()) {
		grouped[item.first].insert(item.second);
	}

	// Without a profile of their own, the hubs share what they have anyway: their group's profile, or the folders
	// in the default share.
	const auto& shown = profile ? profile : inherited;
	auto has = [&](const std::string& path) {
		if(!shown) {
			return shares->isDefaultShare(path);
		}
		return std::any_of(shown->begin(), shown->end(), [&path](const std::string& allowed) {
			return dcpp::Util::stricmp(path, allowed) == 0;
		});
	};

	for(const auto& group : grouped) {
		QStringList paths;
		qint64 size = 0;
		size_t included = 0;
		for(const auto& path : group.second) {
			if(has(path)) {
				++included;
			}
			paths << qs(path);
			const auto pathSize = shares->getShareSize(path);
			if(pathSize > 0) {
				size += pathSize;
			}
		}
		const bool checked = included == group.second.size();
		// A virtual folder is shared on the hub only with all of its folders; say why one that has some of them in
		// the profile isn't.
		QString name = qs(group.first);
		if(!checked && included > 0) {
			name += QLatin1Char(' ') + tr("(%1 of %2 folders)").arg(included).arg(group.second.size());
		}
		auto* item = new QTreeWidgetItem(folders);
		item->setText(0, name);
		item->setText(1, paths.join(QStringLiteral("; ")));
		item->setText(2, qs(dcpp::Util::formatBytes(size)));
		item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
		item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
		item->setCheckState(0, checked ? Qt::Checked : Qt::Unchecked);
		folderPaths.insert(item, group.second);
		if(checked) {
			selected.insert(group.second.begin(), group.second.end());
		}
	}
	updating = false;
}

void ShareProfileBox::onItemChanged(QTreeWidgetItem* item) {
	if(updating) {
		return;
	}
	const auto paths = folderPaths.find(item);
	if(paths == folderPaths.end()) {
		return;
	}
	if(item->checkState(0) == Qt::Checked) {
		selected.insert(paths->begin(), paths->end());
	} else {
		for(const auto& path : *paths) {
			selected.erase(path);
		}
	}
	inherit->setChecked(false);
}

} // namespace nox
