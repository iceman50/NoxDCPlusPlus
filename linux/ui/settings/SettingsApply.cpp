/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "SettingsApply.h"

#include "DesktopIntegration.h"

#include <dcpp/connection/socket/Socket.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/geo/GeoManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>

#include <QStringList>

using namespace dcpp;

namespace nox {

struct SettingsApply::Before {
	int tcp = SETTING(TCP_PORT);
	int udp = SETTING(UDP_PORT);
	int tls = SETTING(TLS_PORT);

	int conn = SETTING(INCOMING_CONNECTIONS);
	int conn6 = SETTING(INCOMING_CONNECTIONS6);
	std::string mapper = SETTING(MAPPER);
	std::string mapper6 = SETTING(MAPPER6);
	bool broad = SETTING(BROAD_DETECTION);
	bool broad6 = SETTING(BROAD_DETECTION6);
	std::string bind = SETTING(BIND_ADDRESS);
	std::string bind6 = SETTING(BIND_ADDRESS6);
	int proxy = CONNSETTING(OUTGOING_CONNECTIONS);

	bool geo = SETTING(GET_USER_COUNTRY);
	std::string geoFormat = SETTING(COUNTRY_FORMAT);
	std::string geoAccount = SETTING(MAXMIND_ACCOUNT_ID);
	std::string geoSource = SETTING(GEOIP_DOWNLOAD_URL);
	bool geoTesting = SETTING(GEOIP_USE_MAXMIND);
	std::string geoKey = SETTING(MAXMIND_LICENSE_KEY);
	int saveInterval = SETTING(SETTINGS_SAVE_INTERVAL);
	bool systemIcons = SETTING(USE_SYSTEM_ICONS);

	bool hubLinks = SETTING(URL_HANDLER);
	bool magnetLinks = SETTING(MAGNET_REGISTER);
	bool pluginFiles = SETTING(DCEXT_REGISTER);
	bool withSession = SETTING(REGISTER_SYSTEM_STARTUP);
};

namespace {

/** What the desktop does is decided there, by any program: the settings that tell of it say what is so now. */
void readDesktop() {
	auto* settings = SettingsManager::getInstance();
	const auto tell = [settings](SettingsManager::BoolSetting setting, bool is) {
		if(settings->get(setting) != is) {
			settings->set(setting, is);
		}
	};
	tell(SettingsManager::URL_HANDLER, desktop::opens(desktop::Kind::Hubs));
	tell(SettingsManager::MAGNET_REGISTER, desktop::opens(desktop::Kind::Magnets));
	tell(SettingsManager::DCEXT_REGISTER, desktop::opens(desktop::Kind::Plugins));
	tell(SettingsManager::REGISTER_SYSTEM_STARTUP, desktop::startsWithSession());
}

} // unnamed namespace

SettingsApply::SettingsApply() {
	readDesktop();
	before.reset(new Before);
}

SettingsApply::~SettingsApply() {
}

QString SettingsApply::apply() {
	SettingsManager::getInstance()->save();

	QString error;
	try {
		ConnectivityManager::getInstance()->setup(
			(SETTING(INCOMING_CONNECTIONS) != before->conn ||
				SETTING(TCP_PORT) != before->tcp || SETTING(UDP_PORT) != before->udp || SETTING(TLS_PORT) != before->tls ||
				SETTING(MAPPER) != before->mapper || before->broad != SETTING(BROAD_DETECTION) ||
				SETTING(BIND_ADDRESS) != before->bind),
			(SETTING(INCOMING_CONNECTIONS6) != before->conn6 ||
				SETTING(TCP_PORT) != before->tcp || SETTING(UDP_PORT) != before->udp || SETTING(TLS_PORT) != before->tls ||
				SETTING(MAPPER6) != before->mapper6 || before->broad6 != SETTING(BROAD_DETECTION6) ||
				SETTING(BIND_ADDRESS6) != before->bind6));
	} catch(const Exception& e) {
		error = QString::fromStdString(e.getError());
	}

	const auto proxy = CONNSETTING(OUTGOING_CONNECTIONS);
	if(proxy != before->proxy || proxy == SettingsManager::OUTGOING_SOCKS5) {
		Socket::socksUpdated();
	}

	// the country database is loaded or let go as the setting says
	if(SETTING(GET_USER_COUNTRY) != before->geo) {
		if(SETTING(GET_USER_COUNTRY)) {
			GeoManager::getInstance()->init();
		} else {
			GeoManager::getInstance()->close();
		}
	}

	ClientManager::getInstance()->infoUpdated();

	QStringList problems;
	const auto tell = [&problems](const QString& problem) {
		if(!problem.isEmpty() && !problems.contains(problem)) {
			problems << problem;
		}
	};
	if(SETTING(URL_HANDLER) != before->hubLinks) {
		tell(desktop::setOpens(desktop::Kind::Hubs, SETTING(URL_HANDLER)));
	}
	if(SETTING(MAGNET_REGISTER) != before->magnetLinks) {
		tell(desktop::setOpens(desktop::Kind::Magnets, SETTING(MAGNET_REGISTER)));
	}
	if(SETTING(DCEXT_REGISTER) != before->pluginFiles) {
		tell(desktop::setOpens(desktop::Kind::Plugins, SETTING(DCEXT_REGISTER)));
	}
	if(SETTING(REGISTER_SYSTEM_STARTUP) != before->withSession) {
		tell(desktop::setStartsWithSession(SETTING(REGISTER_SYSTEM_STARTUP)));
	}
	desktopProblem = problems.join(QLatin1Char('\n'));
	return error;
}

bool SettingsApply::fileIconsChanged() const {
	return SETTING(USE_SYSTEM_ICONS) != before->systemIcons;
}

bool SettingsApply::countriesChanged() const {
	return SETTING(GET_USER_COUNTRY) != before->geo || SETTING(COUNTRY_FORMAT) != before->geoFormat;
}

bool SettingsApply::geoSourceChanged() const {
	return SETTING(MAXMIND_ACCOUNT_ID) != before->geoAccount || SETTING(MAXMIND_LICENSE_KEY) != before->geoKey ||
		SETTING(GEOIP_DOWNLOAD_URL) != before->geoSource || SETTING(GEOIP_USE_MAXMIND) != before->geoTesting;
}

bool SettingsApply::saveIntervalChanged() const {
	return SETTING(SETTINGS_SAVE_INTERVAL) != before->saveInterval;
}

}
