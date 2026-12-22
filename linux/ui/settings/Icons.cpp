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

#include <QHash>
#include <QPainter>
#include <QPixmap>

#include <dcpp/settings/HubSettings.h>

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

QIcon userIcon(bool bot, bool away, bool noConnect, bool noSlot, bool op) {
	static Made<int> made;
	const int key = (bot ? 1 : 0) | (away ? 2 : 0) | (noConnect ? 4 : 0) | (noSlot ? 8 : 0) | (op ? 16 : 0);
	QIcon found;
	if(made.find(key, found)) {
		return found;
	}
	const QIcon user = resIcon("User"), userAway = resIcon("UserAway"), userBot = resIcon("UserBot"),
		noConnectMark = resIcon("UserNoCon"), noSlotMark = resIcon("UserNoSlot"), opMark = resIcon("UserOp");
	QIcon icon;
	// One picture for every size a hub can show its users in (and the ones the toolbars use), so none is stretched.
	for(const int size : dcpp::HubSettings::userIconSizes) {
		const QSize pixels(size, size);
		QPixmap picture(pixels);
		picture.fill(Qt::transparent);
		QPainter painter(&picture);
		const auto put = [&](const QIcon& part) { painter.drawPixmap(0, 0, part.pixmap(pixels)); };
		put(bot ? user : away ? userAway : user);
		if(bot) {
			put(userBot);
		}
		if(noConnect) {
			put(noConnectMark);
		}
		if(noSlot) {
			put(noSlotMark);
		}
		if(op) {
			put(opMark);
		}
		painter.end();
		icon.addPixmap(picture);
	}
	made.insert(key, icon);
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

}
