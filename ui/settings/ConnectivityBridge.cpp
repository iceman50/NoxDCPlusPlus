/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "ConnectivityBridge.h"

#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/connectivity/MappingManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

#include <QMetaObject>
#include <QWidget>

using namespace dcpp;

namespace nox {

class ConnectivityBridge::Listener : public ConnectivityManagerListener {
public:
	explicit Listener(ConnectivityBridge* owner) : owner(owner) {
		ConnectivityManager::getInstance()->addListener(this);
	}
	~Listener() override {
		ConnectivityManager::getInstance()->removeListener(this);
	}

private:
	ConnectivityBridge* owner;

	// the core calls from threads of its own: the window hears of it on its thread
	void on(Message, const std::string& text) noexcept override {
		const auto line = QString::fromStdString(text);
		auto target = owner;
		QMetaObject::invokeMethod(target, [target, line] { Q_EMIT target->message(line); }, Qt::QueuedConnection);
	}
	void on(Started) noexcept override {
		auto target = owner;
		QMetaObject::invokeMethod(target, [target] { Q_EMIT target->started(); }, Qt::QueuedConnection);
	}
	void on(Finished) noexcept override {
		auto target = owner;
		QMetaObject::invokeMethod(target, [target] { Q_EMIT target->finished(); }, Qt::QueuedConnection);
	}
	void on(SettingChanged) noexcept override {
		auto target = owner;
		QMetaObject::invokeMethod(target, [target] { Q_EMIT target->settingChanged(); }, Qt::QueuedConnection);
	}
	void on(FirewallChanged) noexcept override {
		auto target = owner;
		QMetaObject::invokeMethod(target, [target] { Q_EMIT target->firewallChanged(); }, Qt::QueuedConnection);
	}
};

ConnectivityBridge::ConnectivityBridge(QObject* parent) : QObject(parent), listener(new Listener(this)) {
}

ConnectivityBridge::~ConnectivityBridge() {
}

QString ConnectivityBridge::status(bool v6) {
	return QString::fromStdString(ConnectivityManager::getInstance()->getStatus(v6));
}

bool ConnectivityBridge::isRunning() {
	return ConnectivityManager::getInstance()->isRunning();
}

bool ConnectivityBridge::hasDetected() {
	return ConnectivityManager::getInstance()->ok();
}

void ConnectivityBridge::detectNow() {
	ConnectivityManager::getInstance()->detectConnection();
}

void ConnectivityBridge::editDetected() {
	ConnectivityManager::getInstance()->editAutoSettings();
}

void ConnectivityBridge::setAutoDetect(bool on) {
	SettingsManager::getInstance()->set(SettingsManager::AUTO_DETECT_CONNECTION, on);
	ConnectivityManager::getInstance()->fire(ConnectivityManagerListener::SettingChanged());
}

QStringList ConnectivityBridge::mappers(bool v6) {
	QStringList names;
	for(const auto& name : MappingManager::getInstance()->getMappers(v6)) {
		names << QString::fromStdString(name);
	}
	return names;
}

QList<ConnectivityBridge::Address> ConnectivityBridge::addresses(bool v6) {
	QList<Address> result;
	for(const auto& info : Util::getIpAddresses(v6)) {
		result.push_back({ QString::fromStdString(info.adapterName), QString::fromStdString(info.ip) });
	}
	return result;
}

ConnectivityBridge::Firewall ConnectivityBridge::firewall() {
	const auto state = ConnectivityManager::getInstance()->getFirewall();
	Firewall result;
	switch(state.state) {
	case ConnectivityManager::FirewallState::NOT_CHECKED:
		result.text = tr("Windows Firewall will be checked once the connectivity settings are applied.");
		break;
	case ConnectivityManager::FirewallState::NOT_NEEDED:
		result.text = tr("NoxDC++ is not in active mode, so other users don't connect to it and Windows Firewall doesn't matter.");
		break;
	case ConnectivityManager::FirewallState::CHECKING:
		result.text = state.fixing ? tr("Allowing NoxDC++ in Windows Firewall...") : tr("Checking Windows Firewall...");
		break;
	case ConnectivityManager::FirewallState::CHECKED:
		result.text = QString::fromStdString(WindowsFirewall::describe(state.verdict));
		if(state.verdict.canFix) {
			result.text += QLatin1Char(' ')
				+ tr("Press the button below to allow NoxDC++ on private and domain networks; Windows asks for administrator permission.");
		}
		result.canAllow = state.verdict.canFix && !state.fixing;
		break;
	}
	return result;
}

void ConnectivityBridge::checkFirewall() {
	ConnectivityManager::getInstance()->checkFirewall();
}

void ConnectivityBridge::allowInFirewall(const QWidget* window) {
	ConnectivityManager::getInstance()->allowInFirewall(reinterpret_cast<void*>(window->window()->winId()));
}

}
