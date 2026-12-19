/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "LinkActions.h"

#include "Convert.h"

#include <QMenu>
#include <QRegularExpression>

#include <dcpp/core/classes/Magnet.h>
#include <dcpp/search/SearchManager.h>

namespace nox {

bool looksLikeTth(const QString& text) {
	static const QRegularExpression tth(QStringLiteral("^[A-Za-z2-7]{39}$"));
	return tth.match(text).hasMatch();
}

QString linkAt(const QString& line, int position) {
	static const QRegularExpression address(
		QStringLiteral("((?:https?|adcs?|nmdcs?|dchub|magnet|dchubs):(?://)?[^\\s<>\"]+)"));
	auto matches = address.globalMatch(line);
	while(matches.hasNext()) {
		const auto match = matches.next();
		QString link = match.captured(1);
		while(!link.isEmpty() && QStringLiteral(".,;:!?)]}'").contains(link.back())) {
			link.chop(1);
		}
		if(position >= match.capturedStart(1) && position <= match.capturedStart(1) + link.size()) {
			return link;
		}
	}
	return QString();
}

void addSearchMenu(QMenu* menu, const QString& selected, const QString& hub, const SearchFunction& search) {
	QString text = selected.trimmed();
	QString hash;
	if(text.size() > 8) {
		std::string magnetHash, name, key;
		if(dcpp::Magnet::parseUri(ss(text), magnetHash, name, key) && (!name.empty() || !key.empty())) {
			text = qs(name.empty() ? key : name);
			hash = qs(magnetHash);
		}
	}
	if(text.isEmpty() && hash.isEmpty()) {
		return;
	}
	menu->addSeparator();
	if(!text.isEmpty()) {
		QString shown = text;
		if(shown.size() > 50) {
			shown = shown.left(47) + QStringLiteral("...");
		}
		shown.replace(QLatin1Char('&'), QStringLiteral("&&"));
		const auto label = hub.isEmpty() ? QObject::tr("Search Hubs for \"%1\"").arg(shown) : QObject::tr("Search this hub for \"%1\"").arg(shown);
		const auto what = text.left(260);
		menu->addAction(label, menu, [search, what, hub] { search(what, dcpp::SearchManager::TYPE_ANY, hub); });
	}
	if(hash.isEmpty() && looksLikeTth(text)) {
		hash = text;
	}
	if(!hash.isEmpty()) {
		menu->addAction(QObject::tr("Search by TTH"), menu, [search, hash, hub] { search(hash, dcpp::SearchManager::TYPE_TTH, hub); });
	}
}

} // namespace nox
