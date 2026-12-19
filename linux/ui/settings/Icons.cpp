/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Icons.h"

#include <QHash>
#include <QImageReader>
#include <QPainter>

namespace nox {

namespace {

QIcon iconOf(const QString& path) {
	// An .ico file holds the icon in several sizes; the icon takes each of them as a size of its own.
	QIcon icon;
	QImageReader reader(path);
	for(int i = 0, count = reader.imageCount(); i < count; ++i) {
		reader.jumpToImage(i);
		const auto image = reader.read();
		if(!image.isNull()) {
			icon.addPixmap(QPixmap::fromImage(image));
		}
	}
	return icon;
}

} // namespace

QIcon resIcon(const char* name) {
	return iconOf(QStringLiteral(":/ico/") + QString::fromLatin1(name) + QStringLiteral(".ico"));
}

QIcon userIcon(bool bot, bool away, bool noConnect, bool noSlot, bool op) {
	static QHash<int, QIcon> made;
	const int key = (bot ? 1 : 0) | (away ? 2 : 0) | (noConnect ? 4 : 0) | (noSlot ? 8 : 0) | (op ? 16 : 0);
	const auto found = made.constFind(key);
	if(found != made.constEnd()) {
		return found.value();
	}
	static const QIcon user = resIcon("User"), userAway = resIcon("UserAway"), userBot = resIcon("UserBot"),
		noConnectMark = resIcon("UserNoCon"), noSlotMark = resIcon("UserNoSlot"), opMark = resIcon("UserOp");
	QIcon icon;
	for(const int size: { 16, 24, 32 }) {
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
	static QHash<QString, QIcon> made;
	const auto found = made.constFind(code);
	if(found != made.constEnd()) {
		return found.value();
	}
	QIcon icon;
	if(code.size() == 2) {
		icon = iconOf(QStringLiteral(":/flags/") + code + QStringLiteral(".ico"));
	}
	made.insert(code, icon);
	return icon;
}

}
