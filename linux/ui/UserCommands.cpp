/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "UserCommands.h"

#include "Core.h"
#include "Convert.h"
#include "settings/Dialogs.h"

#include <memory>

#include <QMenu>
#include <QPointer>

#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/StringTokenizer.h>

namespace nox {

using namespace dcpp;

namespace {

/** What each window typed for the commands of its menus the last time, so that a window starts with it. */
QHash<const QWidget*, std::shared_ptr<LineParams>>& memories() {
	static QHash<const QWidget*, std::shared_ptr<LineParams>> all;
	return all;
}

std::shared_ptr<LineParams> memoryOf(QWidget* window) {
	auto& all = memories();
	auto found = all.find(window);
	if(found == all.end()) {
		found = all.insert(window, std::make_shared<LineParams>());
		QObject::connect(window, &QObject::destroyed, [](QObject* gone) { memories().remove(static_cast<const QWidget*>(gone)); });
	}
	return *found;
}

} // namespace

bool askLineParams(QWidget* parent, const UserCommand& command, LineParams& params) {
	ParamDialog dialog(parent, qs(Util::toString(" > ", command.getDisplayName())));

	const string& text = command.getCommand();
	string::size_type i = 0;
	StringList names;

	while((i = text.find("%[line:", i)) != string::npos) {
		i += 7;
		const auto j = text.find(']', i);
		if(j == string::npos) {
			break;
		}

		const string name = text.substr(i, j - i);
		if(std::find(names.begin(), names.end(), name) == names.end()) {
			QString caption = qs(name);
			if(command.adc()) {
				caption.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
				caption.replace(QStringLiteral("\\s"), QStringLiteral(" "));
			}

			// Slashes (but not double ones) make a list: caption, the number of the one that is chosen first, the values.
			int selected = -1;
			QString listCaption = caption;
			listCaption.replace(QStringLiteral("//"), QStringLiteral("\t"));
			QStringList values = listCaption.split(QLatin1Char('/'));
			if(values.size() > 2) {
				listCaption = values.takeFirst();
				bool number = false;
				const auto chosen = values.takeFirst().toULongLong(&number);
				selected = number && chosen < static_cast<qulonglong>(values.size()) ? static_cast<int>(chosen) : -1;
			}

			const auto key = qs("line:" + name);
			if(selected >= 0) {
				for(auto& value: values) {
					value.replace(QLatin1Char('\t'), QLatin1Char('/'));
				}
				// What was chosen before is chosen again.
				const auto before = values.indexOf(params.value(key));
				dialog.addComboBox(listCaption, values, before >= 0 ? before : selected);
			} else {
				dialog.addTextBox(caption, params.value(key));
			}

			names.push_back(name);
		}
		i = j + 1;
	}

	if(names.empty()) {
		return true;
	}
	if(dialog.exec() != QDialog::Accepted) {
		return false;
	}
	const auto& values = dialog.values();
	for(int n = 0; n < values.size() && n < static_cast<int>(names.size()); ++n) {
		params[qs("line:" + names[n])] = values[n];
	}
	return true;
}

void addUserCommands(QMenu* menu, int context, const QStringList& hubs, QWidget* parent,
	const std::function<void (const UserCommand&, const LineParams&)>& run)
{
	StringList urls;
	for(const auto& hub: hubs) {
		urls.push_back(ss(hub));
	}
	const auto commands = FavoriteManager::getInstance()->getUserCommands(context, urls);
	if(commands.empty()) {
		return;
	}

	menu->addSeparator();
	// Commands of a hub may only make or use menus after the window's own items.
	const int own = menu->actions().size();
	// A hub can have thousands of commands, each in menus of its own. Making them would hold up the click for many seconds.
	constexpr int maxMenus = 500;
	int menus = 0;
	const auto memory = memoryOf(parent);
	QMenu* current = menu;
	for(const auto& command: commands) {
		if(command.getType() == UserCommand::TYPE_SEPARATOR) {
			// Never two in a row.
			const auto actions = current->actions();
			if(!actions.isEmpty() && !actions.last()->isSeparator()) {
				current->addSeparator();
			}
		} else if(command.isRaw() || command.isChat()) {
			// A hub chooses the depth of the menus: not deeper than this.
			if(command.getDisplayName().size() > 16) {
				continue;
			}

			current = menu;
			const auto& levels = command.getDisplayName();
			for(auto level = levels.begin(); level != levels.end(); ++level) {
				const auto name = qs(*level).replace(QLatin1Char('&'), QStringLiteral("&&"));
				if(level + 1 == levels.end()) {
					const QPointer<QWidget> window(parent);
					current->addAction(name, current, [command, memory, window, run] {
						if(!window || !askLineParams(window, command, *memory)) {
							return;
						}
						run(command, *memory);
					});
					continue;
				}
				// An item of the same name is a menu to use.
				QMenu* next = nullptr;
				const auto actions = current->actions();
				for(int k = current == menu ? own : 0; k < actions.size(); ++k) {
					if(actions[k]->menu() && actions[k]->text().compare(name, Qt::CaseInsensitive) == 0) {
						next = actions[k]->menu();
						break;
					}
				}
				if(!next) {
					if(++menus > maxMenus) {
						break;
					}
					next = current->addMenu(name);
				}
				current = next;
			}
		}
	}
}

QHash<QString, QString> fileCommandParams(bool isFile, const QString& path, qint64 size, const QString& tth, const QString& magnet) {
	QHash<QString, QString> values;
	values[QStringLiteral("type")] = isFile ? QStringLiteral("File") : QStringLiteral("Directory");
	values[QStringLiteral("fileFN")] = path;
	values[QStringLiteral("fileSI")] = QString::number(size);
	values[QStringLiteral("fileSIshort")] = qs(Util::formatBytes(size));
	values[QStringLiteral("fileTR")] = isFile && !tth.isEmpty() ? tth : QStringLiteral("NONE");
	if(isFile && !magnet.isEmpty()) {
		values[QStringLiteral("fileMN")] = magnet;
	}
	// Compatibility with 0.674 and earlier.
	values[QStringLiteral("file")] = values[QStringLiteral("fileFN")];
	values[QStringLiteral("filesize")] = values[QStringLiteral("fileSI")];
	values[QStringLiteral("filesizeshort")] = values[QStringLiteral("fileSIshort")];
	values[QStringLiteral("tth")] = values[QStringLiteral("fileTR")];
	return values;
}

void sendUserCommand(const QString& cid, const QString& hub, const UserCommand& command, const LineParams& params,
	const QHash<QString, QString>& extra)
{
	auto* clients = ClientManager::getInstance();
	const auto user = clients->findUser(CID(ss(cid)));
	if(!user) {
		return;
	}
	ParamMap map;
	for(auto i = params.begin(); i != params.end(); ++i) {
		map[ss(i.key())] = ss(i.value());
	}
	for(auto i = extra.begin(); i != extra.end(); ++i) {
		map[ss(i.key())] = ss(i.value());
	}
	clients->userCommand(HintedUser(user, ss(hub)), command, map, true);
}

} // namespace nox
