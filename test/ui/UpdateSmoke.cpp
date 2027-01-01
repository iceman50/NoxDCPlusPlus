/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "UpdateSmoke.h"

#include "Convert.h"
#include "MainWindow.h"
#include "ProgramFiles.h"
#include "UpdateDialog.h"
#include "Updates.h"

#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>

#include <dcpp/core/version.h>

namespace nox {

void updateSmoke(MainWindow* window, const QString& address, const QString& key, const QString& report) {
	const auto say = [report](const QString& line) {
		QFile file(report);
		if(file.open(QIODevice::WriteOnly | QIODevice::Append)) {
			file.write(line.toUtf8().replace('\n', ' ') + '\n');
		}
	};
	const auto quit = [window] { QTimer::singleShot(0, window, [window] { window->closeNow(); }); };
	QTimer::singleShot(90 * 1000, window, [say, quit] {
		say(QStringLiteral("too late"));
		quit();
	});

	if(address.isEmpty()) {
		// The program it was started by is still about to end: its file goes when it has.
		say(QStringLiteral("started %1").arg(qs(dcpp::versionString)));
		say(QStringLiteral("previous %1").arg(QFileInfo::exists(programfiles::previous(programfiles::folder())) ? QStringLiteral("there") : QStringLiteral("gone")));
		auto* timer = new QTimer(window);
		QObject::connect(timer, &QTimer::timeout, window, [say, quit, timer] {
			if(programfiles::removeLeftovers(programfiles::folder())) {
				timer->stop();
				say(QStringLiteral("previous removed"));
				quit();
			}
		});
		timer->start(300);
		return;
	}

	auto* updates = window->updater();
	updates->pretend(ss(address), ss(key));
	updates->pretend(Updates::Way::Replace, "windows", "portable");
	QObject::connect(updates, &Updates::checked, window, [window, updates, say, quit](const QString& error) {
		say(error.isEmpty() ? updates->found() ? QStringLiteral("found %1").arg(qs(updates->found()->version)) : QStringLiteral("nothing new") : QStringLiteral("error %1").arg(error));
		if(!updates->found()) {
			quit();
			return;
		}
		QTimer::singleShot(0, window, [window, say] {
			auto* dialog = window->findChild<UpdateDialog*>();
			auto* go = dialog ? dialog->findChild<QPushButton*>(QStringLiteral("UpdateGo")) : nullptr;
			say(go && go->isVisible() && go->isEnabled() ? QStringLiteral("dialog there") : QStringLiteral("no dialog"));
			if(go) {
				go->click();
			}
		});
	});
	QObject::connect(updates, &Updates::downloaded, window, [window, say, quit](const QString& error) {
		say(error.isEmpty() ? QStringLiteral("downloaded") : QStringLiteral("refused %1").arg(error));
		if(!error.isEmpty()) {
			quit();
			return;
		}
		QTimer::singleShot(0, window, [window] { window->findChild<UpdateDialog*>()->findChild<QPushButton*>(QStringLiteral("UpdateGo"))->click(); });
	}, Qt::QueuedConnection);
	window->checkForUpdates();
}

} // namespace nox
