/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Limiter.h"

#include "Core.h"
#include "Convert.h"
#include "settings/Dialogs.h"
#include "settings/Icons.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

#include <QAction>
#include <QMenu>

#include <dcpp/connection/ThrottleManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/TransferRate.h>
#include <dcpp/util/Util.h>

namespace nox {

void fillLimiterMenu(QMenu* menu, bool upload, QWidget* parent) {
	using dcpp::ThrottleManager;
	const auto title = upload ? QObject::tr("Upload limit") : QObject::tr("Download limit");
	menu->setTitle(title);
	menu->setIcon(resIcon(upload ? "ULimit" : "DLimit"));

	const auto setting = ThrottleManager::getCurSetting(upload ? dcpp::SettingsManager::MAX_UPLOAD_SPEED_MAIN : dcpp::SettingsManager::MAX_DOWNLOAD_SPEED_MAIN);
	const int64_t x = dcpp::SettingsManager::getInstance()->get(setting);

	int64_t arr[] = { 0 /* disabled */, x /* current value */,
		x + 1, x + 2, x + 5, x + 10, x + 20, x + 50, x + 100,
		x - 1, x - 2, x - 5, x - 10, x - 20, x - 50, x - 100,
		x * 11 / 10, x * 6 / 5, x * 3 / 2, x * 2, x * 3, x * 4, x * 5, x * 10, x * 100,
		x * 10 / 11, x * 5 / 6, x * 2 / 3, x / 2, x / 3, x / 4, x / 5, x / 10, x / 100 };

	// A set keeps them in order and without doubles; the ones out of range, or too near the current one, are left out.
	const auto minDelta = (x >= 1024) ? (20 * std::pow(1024, std::floor(std::log(static_cast<float>(x)) / std::log(1024.)) - 1)) : 0;
	std::set<int> values(std::begin(arr), std::remove_if(std::begin(arr), std::end(arr), [x, minDelta](int64_t i) {
		return i < 0 || i > ThrottleManager::MAX_LIMIT || (minDelta > 0 && i != x && std::abs(i - x) < minDelta);
	}));

	for(const int value : values) {
		const bool same = value == x;
		const auto text = value ? qs(dcpp::Util::formatBytes(dcpp::TransferRate::fromKiB(value))).replace(QLatin1Char('&'), QStringLiteral("&&")) + QStringLiteral("/s") : QObject::tr("Disabled");
		auto* action = menu->addAction(text, menu, [setting, value] { ThrottleManager::setSetting(setting, value); });
		action->setCheckable(true);
		action->setChecked(same);
		action->setEnabled(!same);
		if(!value) {
			menu->addSeparator();
		}
	}

	menu->addSeparator();
	menu->addAction(QObject::tr("Custom..."), menu, [parent, title, setting, x] {
		ParamDialog dialog(parent, title);
		dialog.addIntTextBox(QObject::tr("New limit (KiB/s) (0 = infinite)"), QString::number(x), 0, ThrottleManager::MAX_LIMIT);
		if(dialog.exec() == QDialog::Accepted) {
			ThrottleManager::setSetting(setting, dialog.value().toInt());
		}
	});
}

} // namespace nox
