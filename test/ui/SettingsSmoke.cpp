/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "SettingsSmoke.h"

#include "CommandDialog.h"
#include "Dialogs.h"
#include "HashProgressDialog.h"
#include "HelpViewer.h"
#include "Names.h"
#include "Picture.h"
#include "SearchTypesPage.h"
#include "SettingsDialog.h"
#include "SettingsPage.h"
#include "UserMatchPage.h"

#include <dcpp/events/LogManager.h>
#include <dcpp/hub/user_command/UserCommand.h>
#include <dcpp/settings/SettingsManager.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QNetworkInterface>
#include <QPixmap>
#include <QScreen>
#include <QTextBrowser>
#include <QTimer>
#include <QTreeWidget>

#include <map>

using namespace dcpp;

namespace nox {

namespace {

// the value of every setting, by its name
std::map<std::string, std::string> snapshot() {
	auto settings = SettingsManager::getInstance();
	const auto& tags = settings->getSettingTags();
	std::map<std::string, std::string> result;
	for(int i = SettingsManager::STR_FIRST; i < SettingsManager::STR_LAST; ++i) {
		result[tags[i]] = settings->get(static_cast<SettingsManager::StrSetting>(i));
	}
	for(int i = SettingsManager::INT_FIRST; i < SettingsManager::INT_LAST; ++i) {
		result[tags[i]] = std::to_string(settings->get(static_cast<SettingsManager::IntSetting>(i)));
	}
	for(int i = SettingsManager::BOOL_FIRST; i < SettingsManager::BOOL_LAST; ++i) {
		result[tags[i]] = settings->get(static_cast<SettingsManager::BoolSetting>(i)) ? "1" : "0";
	}
	for(int i = SettingsManager::INT64_FIRST; i < SettingsManager::INT64_LAST; ++i) {
		result[tags[i]] = std::to_string(settings->get(static_cast<SettingsManager::Int64Setting>(i)));
	}
	return result;
}

// shows a dialog, takes its picture a moment later and closes it
template<typename Dialog>
void shoot(Dialog& dialog, const QString& path) {
	QTimer::singleShot(150, &dialog, [&dialog, path] {
		dialog.grab().save(path);
		dialog.reject();
	});
	dialog.exec();
}

}

// the dialogs the pages open: each is made, looked at and its picture saved
static QJsonArray runDialogsSmoke(QWidget* parent, const QString& folder, int& failed) {
	QJsonArray results;
	auto note = [&results, &failed](const char* name, bool ok, const QString& detail = QString()) {
		QJsonObject entry;
		entry["name"] = QString::fromLatin1(name);
		entry["ok"] = ok;
		if(!detail.isEmpty()) {
			entry["detail"] = detail;
		}
		results.append(entry);
		if(!ok) {
			++failed;
		}
	};
	auto picture = [&folder](const char* name) { return QDir(folder).filePath(QStringLiteral("dlg-%1.png").arg(QLatin1String(name))); };

	{
		CommandDialog dialog(parent);
		shoot(dialog, picture("command-new"));
		note("command-new", true);
	}
	{
		CommandDialog dialog(parent, UserCommand::TYPE_CHAT_ONCE, UserCommand::CONTEXT_USER | UserCommand::CONTEXT_HUB,
			QStringLiteral("Say hello"), QStringLiteral("hello %[nick]"), QStringLiteral("someone"), QStringLiteral("adc://"));
		shoot(dialog, picture("command-pm"));
		note("command-pm", true);
	}
	{
		UserMatch matcher;
		matcher.name = "Test definition";
		matcher.setFlag(UserMatch::FAVS);
		UserMatch::Rule rule;
		rule.field = UserMatch::Rule::NICK;
		rule.pattern = "bot";
		matcher.addRule(std::move(rule));
		UserMatchDialog dialog(parent, &matcher);
		shoot(dialog, picture("usermatch"));
		note("usermatch", true);
	}
	{
		SearchTypeDialog dialog(parent, QStringLiteral("Audio"), { QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("ogg") });
		shoot(dialog, picture("searchtype"));
		note("searchtype", true);
	}
	{
		ItemsEditDialog dialog(parent, QStringLiteral("Whitelisted URIs to open"), { QStringLiteral("http:"), QStringLiteral("https:") });
		dialog.setTitle(QStringLiteral("Whitelisted URIs to open"));
		dialog.setDescription(QStringLiteral("Whitelisted URIs to open"));
		dialog.setEditTitle(QStringLiteral("Whitelisted URIs to open"));
		shoot(dialog, picture("items"));
		note("items", true);
	}
	{
		ParamDialog dialog(parent, QStringLiteral("New search type"), QStringLiteral("Name of the new search type"), QString());
		shoot(dialog, picture("param"));
		note("param", true);
	}

	{
		HashProgressDialog dialog(parent, false);
		shoot(dialog, picture("hash"));
		note("hash", true);
	}

	// the help: a page with the includes done
	{
		showHelp(parent, QStringLiteral("IDH_UCPAGE"));
		QCoreApplication::processEvents();
		QTextBrowser* browser = nullptr;
		QWidget* window = nullptr;
		for(auto widget : QApplication::topLevelWidgets()) {
			if(widget->windowTitle().startsWith(QStringLiteral("Help for"))) {
				window = widget;
				browser = widget->findChild<QTextBrowser*>();
			}
		}
		const auto text = browser ? browser->toPlainText() : QString();
		note("help-page", browser && text.contains(QStringLiteral("User Command"), Qt::CaseInsensitive) && !text.contains(QStringLiteral("#include")),
			text.left(80));
		if(window) {
			window->grab().save(picture("help-ucpage"));
		}

		// the index has the pages' includes, and a field of the Command dialog has its page
		showHelp(parent, QStringLiteral("IDH_MAIN"));
		QCoreApplication::processEvents();
		const auto main = browser ? browser->toPlainText() : QString();
		note("help-main", !main.isEmpty() && !main.contains(QStringLiteral("#include")), main.left(80));
		if(window) {
			window->grab().save(picture("help-main"));
			window->close();
		}
	}

	return results;
}

// changes made the way a user makes them, to the pages that do more than copy a field to a setting: after OK the
// settings must have them
static QJsonArray runInteractionSmoke(QWidget* parent, int& failed) {
	QJsonArray results;
	auto note = [&results, &failed](const char* name, bool ok, const QString& detail = QString()) {
		QJsonObject entry;
		entry["name"] = QString::fromLatin1(name);
		entry["ok"] = ok;
		if(!detail.isEmpty()) {
			entry["detail"] = detail;
		}
		results.append(entry);
		if(!ok) {
			++failed;
		}
	};

	SettingsDialog dialog(parent);
	dialog.show();
	auto pageNamed = [&dialog](const char* name) -> SettingsPage* {
		for(int i = 0; i < dialog.pageCount(); ++i) {
			if(dialog.pageName(i) == QLatin1String(name)) {
				dialog.selectPage(i);
				return dialog.page(i);
			}
		}
		return nullptr;
	};

	// Notifications: a sound for the first event, and a balloon for the second
	if(auto page = pageNamed("NotificationsPage")) {
		auto table = page->findChild<Table*>();
		table->setCurrentItem(table->topLevelItem(0));
		for(auto box : page->findChildren<QCheckBox*>()) {
			if(box->text() == QStringLiteral("Play a sound") && !box->isChecked()) {
				box->click();
			}
		}
		const auto sound = table->topLevelItem(0)->text(1);
		table->setCurrentItem(table->topLevelItem(1));
		for(auto box : page->findChildren<QCheckBox*>()) {
			if(box->text() == QStringLiteral("Display a balloon popup") && !box->isChecked()) {
				box->click();
			}
		}
		note("notifications-table", sound == QStringLiteral("Beep") && table->topLevelItem(1)->text(2) == QStringLiteral("Yes"), sound + QLatin1Char('/') + table->topLevelItem(1)->text(2));
	}

	// Logs: the main chat is logged to a file of our choosing
	if(auto page = pageNamed("LogPage")) {
		auto list = page->findChild<CheckList*>();
		list->setCurrentRow(0);
		list->item(0)->setCheckState(Qt::Checked);
		list->setCurrentRow(1);
		list->setCurrentRow(0);
		const auto edits = page->findChildren<QLineEdit*>();
		// the directory, the format and the file name, in the order the page makes them
		if(edits.size() >= 3) {
			edits[2]->setText(QStringLiteral("mychat"));
			edits[1]->setText(QStringLiteral("[%Y-%m-%d] %[message]"));
		}
		list->setCurrentRow(1);
		list->setCurrentRow(0);
		note("logs-edit", edits.size() >= 3 && edits[2]->text() == QStringLiteral("mychat") && edits[2]->isEnabled());
	}

	// Connectivity: an IPv4 and an IPv6 address to bind to are chosen from what this computer has; Qt is asked for them too
	const auto addresses = [](bool v6) {
		QStringList found;
		for(const auto& device : QNetworkInterface::allInterfaces()) {
			if(!device.flags().testFlag(QNetworkInterface::IsUp) || device.flags().testFlag(QNetworkInterface::IsLoopBack)) {
				continue;
			}
			for(const auto& entry : device.addressEntries()) {
				if(entry.ip().protocol() == (v6 ? QAbstractSocket::IPv6Protocol : QAbstractSocket::IPv4Protocol)) {
					// (The name of the device on Linux, the one that the user can give it on Windows. An address that is good on one network only has
					// the network behind a %, by its number or by its name.)
					found << device.humanReadableName() + QStringLiteral(" - ") + entry.ip().toString().section(QLatin1Char('%'), 0, 0);
				}
			}
		}
		found.sort();
		return found;
	};
	QString chosen[2];
	if(auto page = pageNamed("ConnectivityManualPage")) {
		for(const bool v6 : { false, true }) {
			auto* box = page->findChild<QComboBox*>(v6 ? QStringLiteral("bind6") : QStringLiteral("bind4"));
			QStringList offered;
			for(int i = 1; box && i < box->count(); ++i) {
				offered << box->itemText(i).section(QLatin1Char('%'), 0, 0);
			}
			offered.sort();
			const auto expected = addresses(v6);
			note(v6 ? "bind-addresses-6" : "bind-addresses-4", box && box->itemText(0) == QStringLiteral("Default") && offered == expected,
				offered.join(QLatin1Char('|')) + QStringLiteral(" / ") + expected.join(QLatin1Char('|')));
			if(box && box->count() > 1) {
				box->setCurrentIndex(box->count() - 1);
				chosen[v6 ? 1 : 0] = box->currentText().section(QStringLiteral(" - "), -1);
			}
		}
	}

	dialog.accept();

	auto settings = SettingsManager::getInstance();
	note("bind-addresses-saved", settings->get(SettingsManager::BIND_ADDRESS) == chosen[0].toStdString() && settings->get(SettingsManager::BIND_ADDRESS6) == chosen[1].toStdString(),
		chosen[0] + QLatin1Char('|') + chosen[1]);
	note("notifications-saved", settings->get(SettingsManager::SOUND_FINISHED_DL) == "beep" && settings->get(SettingsManager::BALLOON_FINISHED_FL) == SettingsManager::BALLOON_ALWAYS,
		QString::fromStdString(settings->get(SettingsManager::SOUND_FINISHED_DL)));
	note("logs-saved", settings->get(SettingsManager::LOG_MAIN_CHAT) && LogManager::getInstance()->getSetting(LogManager::CHAT, LogManager::FILE) == "mychat.log" &&
		LogManager::getInstance()->getSetting(LogManager::CHAT, LogManager::FORMAT) == "[%Y-%m-%d] %[message]",
		QString::fromStdString(LogManager::getInstance()->getSetting(LogManager::CHAT, LogManager::FILE)));

	return results;
}

int runSettingsSmoke(QWidget* parent, const QString& folder) {
	QDir().mkpath(folder);

	NameWatcher names;
	SettingsDialog dialog(parent);
	dialog.show();
	QCoreApplication::processEvents();

	QJsonObject report;
	QJsonArray pages;
	int failed = 0;

	// The tree is as wide as its longest title needs, so it has no bar to the side, in a larger font too; and a frame is drawn
	// round the window so that it is not lost against the dark program behind it.
	{
		QJsonObject look;
		const int narrow = dialog.treeWidth();
		look["treeWidth"] = narrow;
		look["treeScrollsSideways"] = dialog.treeScrollsSideways();
		if(dialog.treeScrollsSideways() || narrow < 170) {
			++failed;
		}
		auto* tree = dialog.findChild<QTreeWidget*>();
		const auto normalFont = tree->font();
		auto big = normalFont;
		big.setPointSizeF(big.pointSizeF() * 1.6);
		tree->setFont(big);
		// the layout and the bars follow in the next passes of the event loop
		for(int i = 0; i < 3; ++i) {
			QCoreApplication::processEvents();
		}
		look["largeFontTreeWidth"] = dialog.treeWidth();
		look["largeFontScrollsSideways"] = dialog.treeScrollsSideways();
		if(dialog.treeScrollsSideways() || dialog.treeWidth() <= narrow) {
			++failed;
		}
		tree->setFont(normalFont);
		for(int i = 0; i < 3; ++i) {
			QCoreApplication::processEvents();
		}
		look["restoredTreeWidth"] = dialog.treeWidth();
		if(dialog.treeScrollsSideways() || dialog.treeWidth() != narrow) {
			++failed;
		}

		const auto picture = pictureOf(&dialog);
		const auto frame = dialog.palette().color(QPalette::Highlight);
		const int w = picture.width(), h = picture.height();
		const QPoint edge[] = { { 0, 0 }, { w / 2, 0 }, { w - 1, h / 2 }, { w / 2, h - 1 }, { 0, h / 2 },
			{ w / 2, SettingsDialog::borderWidth - 1 }, { SettingsDialog::borderWidth - 1, h / 2 } };
		bool framed = true;
		for(const auto& point : edge) {
			framed = framed && picture.pixelColor(point) == frame;
		}
		// and not inside it: the frame is as wide as it says
		framed = framed && picture.pixelColor(QPoint(w / 2, SettingsDialog::borderWidth)) != frame;
		look["framed"] = framed;
		if(!framed) {
			++failed;
		}
		report["look"] = look;
	}

	for(int i = 0; i < dialog.pageCount(); ++i) {
		dialog.selectPage(i);
		QCoreApplication::processEvents();

		QJsonObject entry;
		entry["index"] = i;
		entry["name"] = dialog.pageName(i);
		entry["title"] = dialog.windowTitle();
		entry["expectedTitle"] = dialog.pageTitle(i);
		entry["ok"] = dialog.windowTitle() == dialog.pageTitle(i) && dialog.currentIndex() == i;
		if(!entry["ok"].toBool()) {
			++failed;
		}
		auto page = dialog.page(i);
		entry["pageHelp"] = page->pageHelp();
		entry["pageHeight"] = page->height();
		entry["pageMinimumHeight"] = page->minimumSizeHint().height();
		// The dialog is as wide as the page needs (within the screen), so that nothing has to be scrolled to the side.
		QCoreApplication::processEvents();
		entry["pageMinimumWidth"] = page->minimumSizeHint().width();
		entry["dialogWidth"] = dialog.width();
		entry["scrollsSideways"] = dialog.pageScrollsSideways();
		if(dialog.pageScrollsSideways() && dialog.width() < dialog.screen()->availableGeometry().width()) {
			++failed;
		}
		// A box for a number shows the five digits of a port whole, whatever the font is.
		int narrow = 0;
		for(auto* box : page->findChildren<QLineEdit*>()) {
			if(box->minimumWidth() == box->maximumWidth() && box->width() < box->fontMetrics().horizontalAdvance(QStringLiteral("65535")) + 10) {
				++narrow;
			}
		}
		entry["narrowBoxes"] = narrow;
		if(narrow > 0) {
			++failed;
		}
		pages.append(entry);

		const auto path = QDir(folder).filePath(QStringLiteral("qt-%1.png").arg(i, 2, 10, QLatin1Char('0')));
		dialog.grab().save(path);
	}

	// OK writes every page: with nothing changed, the settings must come out as they went in
	const auto before = snapshot();
	dialog.accept();
	const auto after = snapshot();
	QJsonArray changes;
	for(const auto& [name, value] : before) {
		// the dialog remembers its own size and page
		if(name == "SettingsWidth" || name == "SettingsHeight" || name == "SettingsPage") {
			continue;
		}
		const auto changed = after.find(name);
		if(changed != after.end() && changed->second != value) {
			QJsonObject change;
			change["setting"] = QString::fromStdString(name);
			change["before"] = QString::fromStdString(value);
			change["after"] = QString::fromStdString(changed->second);
			changes.append(change);
		}
	}
	report["roundTripChanges"] = changes;
	// the preferred port mapper is stored as the first one the program offers, as the older Windows dialog does
	for(const auto& change : changes) {
		const auto setting = change.toObject()["setting"].toString();
		if(setting != QStringLiteral("Mapper") && setting != QStringLiteral("Mapper6")) {
			++failed;
		}
	}

	report["dialogs"] = runDialogsSmoke(parent, folder, failed);
	report["interaction"] = runInteractionSmoke(parent, failed);

	report["tree"] = QJsonArray::fromStringList(dialog.treeTitles());
	report["pages"] = pages;
	// A screen reader has a name for each control of the pages and their dialogs.
	report["namedControls"] = names.looked();
	report["nameless"] = QJsonArray::fromStringList(names.nameless());
	if(!names.nameless().isEmpty()) {
		++failed;
	}
	// And each dialog can be made small enough for a small screen.
	report["tooLarge"] = QJsonArray::fromStringList(names.tooLarge());
	if(!names.tooLarge().isEmpty()) {
		++failed;
	}
	// The languages that can be chosen (the page of the Appearance settings).
	for(const auto* box : dialog.findChildren<QComboBox*>()) {
		if(box->property("noxHelp").toString() == QStringLiteral("IDH_SETTINGS_APPEARANCE_LANGUAGE")) {
			QJsonArray languages;
			for(int i = 0; i < box->count(); ++i) {
				languages.append(box->itemText(i));
			}
			report["languages"] = languages;
			report["language"] = box->currentText();
		}
	}
	report["failed"] = failed;
	report["size"] = QJsonArray { dialog.width(), dialog.height() };

	QFile file(QDir(folder).filePath(QStringLiteral("settings.json")));
	if(file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(report).toJson());
	}
	dialog.close();
	return failed == 0 ? 0 : 1;
}

}
