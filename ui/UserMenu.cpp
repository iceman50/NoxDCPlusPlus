/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "UserMenu.h"

#include "UserActions.h"
#include "UserModel.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>

namespace nox {

namespace {
// The context of the texts below.
class Text {
	Q_DECLARE_TR_FUNCTIONS(UserMenu)
};

QString joined(const QVector<UserRow>& users, const std::function<QString (const UserRow&)>& part, const QString& separator) {
	QStringList parts;
	for(const auto& user: users) {
		const auto text = part(user);
		if(!text.isEmpty()) {
			parts << text;
		}
	}
	return parts.join(separator);
}
} // namespace

QString userInfoText(const UserRow& user, bool forTip) {
	QStringList lines{ user.cid.isEmpty() ? user.nick : useractions::nicks(user.cid) };
	const auto add = [&lines](const QString& label, const QString& value) {
		if(!value.isEmpty()) {
			lines << label + QStringLiteral(": ") + value;
		}
	};
	if(!user.cid.isEmpty()) {
		add(Text::tr("Hubs"), useractions::hubNames(user.cid));
	}
	if(user.hidden) {
		lines << Text::tr("Hidden user");
	}
	if(user.bot) {
		lines << Text::tr("Bot");
	}
	if(user.op) {
		lines << Text::tr("Hub operator");
	}
	if(user.away) {
		lines << Text::tr("In away mode");
	}
	add(Text::tr("Shared"), UserModel::sizeText(user.shared));
	add(Text::tr("Description"), user.description);
	add(Text::tr("Tag"), user.tag);
	add(Text::tr("Connection"), user.connection);
	add(Text::tr("IP"), user.ip);
	add(Text::tr("Country"), user.country);
	add(Text::tr("E-mail"), user.email);
	if(!user.slots.isEmpty()) {
		add(Text::tr("Slots"), user.freeSlots.isEmpty() ? user.slots : user.freeSlots + QLatin1Char('/') + user.slots);
	}
	if(forTip) {
		// As much of a line as the older Windows program shows.
		for(auto& line: lines) {
			if(line.size() > 100) {
				line = line.left(97) + QStringLiteral("...");
			}
		}
	} else {
		add(Text::tr("CID"), user.cid);
	}
	return lines.join(QLatin1Char('\n'));
}

QMenu* makeUserMenu(QWidget* parent, const QString& hub, const QVector<UserRow>& users, const UserMenuActions& actions) {
	auto* menu = new QMenu(parent);
	if(users.isEmpty()) {
		return menu;
	}
	const UserRow& first = users.first();
	bool anySelf = false;
	for(const auto& user: users) {
		anySelf = anySelf || user.self;
	}
	const auto state = useractions::state(first.cid, hub);

	const auto copy = [](const QString& text) { QApplication::clipboard()->setText(text); };
	// The file lists of the user, and what the queue has of them.
	{
		const bool known = !first.cid.isEmpty();
		auto* getList = menu->addAction(Text::tr("&Get file list"));
		getList->setEnabled(known);
		QObject::connect(getList, &QAction::triggered, menu, [users, hub] {
			for(const auto& user: users) {
				useractions::getList(user.cid, hub, false);
			}
		});
		auto* browse = menu->addAction(Text::tr("&Browse file list"));
		browse->setEnabled(known);
		QObject::connect(browse, &QAction::triggered, menu, [users, hub] {
			for(const auto& user: users) {
				useractions::getList(user.cid, hub, true);
			}
		});
		auto* match = menu->addAction(Text::tr("&Match queue"));
		match->setEnabled(known && !anySelf);
		QObject::connect(match, &QAction::triggered, menu, [users, hub] {
			for(const auto& user: users) {
				if(!user.self) {
					useractions::matchQueue(user.cid, hub);
				}
			}
		});
	}
	if(actions.privateMessage) {
		auto* pm = menu->addAction(Text::tr("&Send private message"));
		pm->setEnabled(!anySelf && !first.cid.isEmpty());
		QObject::connect(pm, &QAction::triggered, menu, [users, actions] {
			for(const auto& user: users) {
				if(!user.self) {
					actions.privateMessage(user);
				}
			}
		});
	}
	if(actions.mention) {
		auto* mention = menu->addAction(Text::tr("&Insert name in message"));
		QObject::connect(mention, &QAction::triggered, menu, [users, actions] {
			QStringList nicks;
			for(const auto& user: users) {
				nicks << user.nick;
			}
			actions.mention(nicks);
		});
	}

	auto* copyMenu = menu->addMenu(Text::tr("&Copy"));
	struct Part {
		QString label;
		std::function<QString (const UserRow&)> value;
		QString separator;
	};
	const QVector<Part> parts{
		{ Text::tr("Nick"), [](const UserRow& u) { return u.nick; }, QStringLiteral(" ") },
		{ Text::tr("IP address"), [](const UserRow& u) { return u.ip; }, QStringLiteral("\n") },
		{ Text::tr("CID"), [](const UserRow& u) { return u.cid; }, QStringLiteral("\n") },
		{ Text::tr("Tag"), [](const UserRow& u) { return u.tag; }, QStringLiteral("\n") },
		{ Text::tr("Description"), [](const UserRow& u) { return u.description; }, QStringLiteral("\n") },
		{ Text::tr("Everything known"), [](const UserRow& u) { return userInfoText(u, false); }, QStringLiteral("\n\n") },
	};
	for(const auto& part: parts) {
		auto* action = copyMenu->addAction(part.label);
		action->setEnabled(!joined(users, part.value, part.separator).isEmpty());
		QObject::connect(action, &QAction::triggered, menu, [copy, users, part] { copy(joined(users, part.value, part.separator)); });
	}

	menu->addSeparator();

	auto* favorite = menu->addAction(state.favorite ? Text::tr("Remove From &Favorites") : Text::tr("Add To &Favorites"));
	favorite->setEnabled(!anySelf && !first.cid.isEmpty());
	QObject::connect(favorite, &QAction::triggered, menu, [users, state] {
		for(const auto& user: users) {
			if(!user.self) {
				useractions::setFavorite(user.cid, !state.favorite);
			}
		}
	});

	auto* ignore = menu->addAction(state.ignored ? Text::tr("Un-ig&nore chat") : Text::tr("Ig&nore chat"));
	ignore->setEnabled(!anySelf && !first.cid.isEmpty() && state.online);
	QObject::connect(ignore, &QAction::triggered, menu, [users, state, hub] {
		for(const auto& user: users) {
			if(!user.self) {
				useractions::setIgnored(user.cid, hub, !state.ignored);
			}
		}
	});

	auto* removeUser = menu->addAction(Text::tr("Remove user from &queue"));
	removeUser->setEnabled(!anySelf && !first.cid.isEmpty());
	QObject::connect(removeUser, &QAction::triggered, menu, [users] {
		for(const auto& user: users) {
			if(!user.self) {
				useractions::removeFromQueue(user.cid);
			}
		}
	});

	auto* grant = menu->addAction(Text::tr("Grant &extra slot"));
	grant->setEnabled(!anySelf && !first.cid.isEmpty() && state.online);
	QObject::connect(grant, &QAction::triggered, menu, [users, hub] {
		for(const auto& user: users) {
			if(!user.self) {
				useractions::grantSlot(user.cid, hub);
			}
		}
	});
	return menu;
}

} // namespace nox
