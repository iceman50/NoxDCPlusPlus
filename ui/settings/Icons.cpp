/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "Icons.h"

#include "theme/IconPacks.h"

#include <QFileInfo>
#include <QHash>
#include <QMimeDatabase>
#include <QMimeType>
#include <QPainter>
#include <QPixmap>

#include <dcpp/settings/HubSettings.h>
#include <dcpp/settings/SettingsManager.h>

namespace nox {

namespace {

/** The icons that were made, until the package they come from changes. */
template<class Key> class Made {
public:
	bool find(const Key& key, QIcon& icon) {
		refresh();
		const auto found = icons.constFind(key);
		if(found == icons.constEnd()) {
			return false;
		}
		icon = found.value();
		return true;
	}

	void insert(const Key& key, const QIcon& icon) {
		refresh();
		icons.insert(key, icon);
	}

private:
	void refresh() {
		if(generation != IconPacks::generation()) {
			generation = IconPacks::generation();
			icons.clear();
		}
	}

	QHash<Key, QIcon> icons;
	int generation = -1;
};

} // namespace

QIcon resIcon(const char* name) {
	static Made<QString> made;
	const auto base = QString::fromLatin1(name);
	QIcon icon;
	if(made.find(base, icon)) {
		return icon;
	}
	// The package in use may have its own, else the program's.
	icon = IconPacks::icon(base + QStringLiteral(".ico"));
	if(icon.isNull()) {
		icon = IconPacks::fromFile(QStringLiteral(":/ico/") + base + QStringLiteral(".ico"));
	}
	made.insert(base, icon);
	return icon;
}

QIcon programIcon(const char* name) {
	static QHash<QString, QIcon> made;
	const auto base = QString::fromLatin1(name);
	const auto found = made.constFind(base);
	if(found != made.constEnd()) {
		return found.value();
	}
	const auto icon = IconPacks::fromFile(QStringLiteral(":/ico/") + base + QStringLiteral(".ico"));
	made.insert(base, icon);
	return icon;
}

namespace {

/** Icons on top of each other as one, with a picture for every size a hub can show its users in (and the ones the toolbars
use). A part that has not that size is scaled to it, as in the older Windows program: the marks are drawn for 16 pixels only. */
QIcon stacked(const QList<QIcon>& parts) {
	QIcon icon;
	for(const int size : dcpp::HubSettings::userIconSizes) {
		QPixmap picture(size, size);
		picture.fill(Qt::transparent);
		QPainter painter(&picture);
		painter.setRenderHint(QPainter::SmoothPixmapTransform);
		for(const auto& part : parts) {
			// (1.0: a dense screen takes the picture of a larger size.)
			painter.drawPixmap(picture.rect(), part.pixmap(QSize(size, size), 1.0));
		}
		painter.end();
		icon.addPixmap(picture);
	}
	return icon;
}

} // namespace

QIcon userIcon(bool bot, bool away, bool noConnect, bool noSlot, bool op) {
	static Made<int> made;
	const int key = (bot ? 1 : 0) | (away ? 2 : 0) | (noConnect ? 4 : 0) | (noSlot ? 8 : 0) | (op ? 16 : 0);
	QIcon found;
	if(made.find(key, found)) {
		return found;
	}
	QList<QIcon> parts { resIcon(!bot && away ? "UserAway" : "User") };
	if(bot) {
		parts << resIcon("UserBot");
	}
	if(noConnect) {
		parts << resIcon("UserNoCon");
	}
	if(noSlot) {
		parts << resIcon("UserNoSlot");
	}
	if(op) {
		parts << resIcon("UserOp");
	}
	const auto icon = stacked(parts);
	made.insert(key, icon);
	return icon;
}

QIcon hubIcon(bool connected, int rank) {
	if(!connected) {
		return resIcon("HubOff");
	}
	if(rank <= 0) {
		return resIcon("HubOn");
	}
	static Made<int> made;
	QIcon icon;
	if(made.find(rank, icon)) {
		return icon;
	}
	icon = stacked({ resIcon("HubOn"), resIcon(rank > 1 ? "UserOp" : "UserReg") });
	made.insert(rank, icon);
	return icon;
}

QIcon flagIcon(const QString& code) {
	static Made<QString> made;
	QIcon icon;
	if(made.find(code, icon)) {
		return icon;
	}
	if(code.size() == 2) {
		// A package may bring its own flags (Flags/XX.ico).
		icon = IconPacks::icon(QStringLiteral("Flags/") + code.toUpper() + QStringLiteral(".ico"));
		if(icon.isNull()) {
			icon = IconPacks::fromFile(QStringLiteral(":/flags/") + code + QStringLiteral(".ico"));
		}
	}
	made.insert(code, icon);
	return icon;
}

namespace {

/** The icons of files and folders, until what they come from changes: the package in use, the setting or the icon theme
of the desktop. */
QHash<QString, QIcon>& typeIcons(bool& fromDesktop) {
	static QHash<QString, QIcon> icons;
	static int generation = -1;
	static bool desktop = false;
	static QString theme;
	fromDesktop = dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::USE_SYSTEM_ICONS);
	const auto current = QIcon::themeName();
	// (File names come from other people: a list with a new ending for every file does not fill the memory.)
	if(generation != IconPacks::generation() || desktop != fromDesktop || theme != current || icons.size() > 2000) {
		generation = IconPacks::generation();
		desktop = fromDesktop;
		theme = current;
		icons.clear();
	}
	return icons;
}

} // namespace

QIcon fileIcon(const QString& name) {
	bool fromDesktop = false;
	auto& icons = typeIcons(fromDesktop);
	if(!fromDesktop) {
		return resIcon("File");
	}
	const auto key = QLatin1Char('.') + QFileInfo(name).suffix().toLower();
	const auto found = icons.constFind(key);
	if(found != icons.constEnd()) {
		return found.value();
	}
	static const QMimeDatabase types;
	const auto type = types.mimeTypeForFile(QStringLiteral("file") + (key.size() > 1 ? key : QString()), QMimeDatabase::MatchExtension);
	auto icon = QIcon::fromTheme(type.iconName());
	if(icon.isNull()) {
		icon = QIcon::fromTheme(type.genericIconName());
	}
	if(icon.isNull()) {
		icon = resIcon("File");
	}
	icons.insert(key, icon);
	return icon;
}

QIcon directoryIcon(bool complete) {
	bool fromDesktop = false;
	auto& icons = typeIcons(fromDesktop);
	const auto key = complete ? QStringLiteral("/") : QStringLiteral("/?");
	const auto found = icons.constFind(key);
	if(found != icons.constEnd()) {
		return found.value();
	}
	QIcon icon;
	if(complete) {
		icon = fromDesktop ? QIcon::fromTheme(QStringLiteral("folder")) : QIcon();
		if(icon.isNull()) {
			icon = resIcon("Directory");
		}
	} else {
		const auto whole = directoryIcon(true);
		const auto mark = resIcon("Exec");
		for(const int size : { 16, 24, 32, 48 }) {
			QPixmap picture(size, size);
			picture.fill(Qt::transparent);
			QPainter painter(&picture);
			whole.paint(&painter, picture.rect());
			mark.paint(&painter, picture.rect());
			painter.end();
			icon.addPixmap(picture);
		}
	}
	icons.insert(key, icon);
	return icon;
}

}
