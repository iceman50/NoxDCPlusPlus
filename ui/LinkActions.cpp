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

#include <QDesktopServices>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <QUrl>

#include <dcpp/core/classes/Magnet.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>

namespace nox {

namespace {

std::function<void (const QUrl&)>& opener() {
	static std::function<void (const QUrl&)> hook;
	return hook;
}

std::function<bool (QWidget*, const QString&)>& prompt() {
	static std::function<bool (QWidget*, const QString&)> hook;
	return hook;
}

} // namespace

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

bool openWithoutAsking(const QString& address, const QString& whitelist) {
	const auto text = address.trimmed();
	for(const auto& entry: whitelist.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
		const auto prefix = entry.trimmed();
		if(!prefix.isEmpty() && text.startsWith(prefix, Qt::CaseInsensitive)) {
			return true;
		}
	}
	return false;
}

void setExternalOpener(std::function<void (const QUrl&)> hook) {
	opener() = std::move(hook);
}

void setExternalPrompt(std::function<bool (QWidget*, const QString&)> hook) {
	prompt() = std::move(hook);
}

bool openExternal(QWidget* parent, const QUrl& url) {
	const auto address = url.toString(QUrl::FullyEncoded).trimmed();
	if(address.isEmpty()) {
		return false;
	}
	const auto open = [](const QUrl& what) {
		if(opener()) {
			opener()(what);
		} else {
			QDesktopServices::openUrl(what);
		}
	};
	if(openWithoutAsking(address, QString::fromStdString(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::WHITELIST_OPEN_URIS)))) {
		// An address that begins like a web address (www.example.org) has no scheme: the browser gets one.
		open(url.scheme().isEmpty() ? QUrl::fromUserInput(address) : url);
		return true;
	}
	if(url.scheme().isEmpty()) {
		return false;
	}
	const auto question = QObject::tr("Warning: Allowing content to open a program can be useful, but it can potentially harm your computer. "
		"Do not allow it unless you trust the source of the content.") + QStringLiteral("\n\n")
		+ QObject::tr("Any program that is launched will have the same access rights as NoxDC++.") + QStringLiteral("\n\n")
		+ QObject::tr("The requested link is %1").arg(address) + QStringLiteral("\n\n")
		+ QObject::tr("Do you still want to allow to open a program on your computer?");
	bool allowed;
	if(prompt()) {
		allowed = prompt()(parent, question);
	} else {
		// The question is No unless the user says Yes: a click that lands on the box by chance does nothing.
		QMessageBox box(QMessageBox::Warning, QObject::tr("External protocol request"), question, QMessageBox::Yes | QMessageBox::No, parent);
		box.setDefaultButton(QMessageBox::No);
		box.setEscapeButton(QMessageBox::No);
		allowed = box.exec() == QMessageBox::Yes;
	}
	if(allowed) {
		open(url);
	}
	return true;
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
