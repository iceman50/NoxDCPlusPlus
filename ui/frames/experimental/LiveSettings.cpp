/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "Core.h"
#include "LiveSettings.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QTimer>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

using dcpp::SettingsManager;

struct LiveSettings::Field {
	int setting = 0;
	/** Shows the stored value in the control. */
	std::function<void ()> read;
	/** Stores what the control shows; true if the setting changed. */
	std::function<bool ()> write;
	/** An edit waits for the end of the typing pause. */
	bool pending = false;
	QTimer* timer = nullptr;
};

LiveSettings::LiveSettings(ChangedF changed, QObject* parent) : QObject(parent), changed(std::move(changed)) { }

LiveSettings::~LiveSettings() = default;

void LiveSettings::show(Field& field) {
	const bool was = loading;
	loading = true;
	field.read();
	loading = was;
}

void LiveSettings::commit(Field& field) {
	if(field.timer) {
		field.timer->stop();
	}
	if(!field.pending) {
		return;
	}
	field.pending = false;
	if(field.write()) {
		changed(field.setting);
	}
}

// What starts an edit that applies after the pause, and what ends it at once.
void LiveSettings::watch(Field& field, QTimer* timer) {
	field.timer = timer;
	timer->setSingleShot(true);
	timer->setInterval(typingPause);
	connect(timer, &QTimer::timeout, this, [this, &field] { commit(field); });
}

void LiveSettings::addBool(QCheckBox* box, int setting) {
	auto field = std::make_unique<Field>();
	field->setting = setting;
	field->read = [box, setting] {
		box->setChecked(SettingsManager::getInstance()->get(static_cast<SettingsManager::BoolSetting>(setting)));
	};
	connect(box, &QCheckBox::toggled, this, [this, setting](bool checked) {
		if(loading) {
			return;
		}
		auto* settings = SettingsManager::getInstance();
		const auto key = static_cast<SettingsManager::BoolSetting>(setting);
		if(settings->get(key) != checked) {
			settings->set(key, checked);
			changed(setting);
		}
	});
	show(*field);
	fields.push_back(std::move(field));
}

void LiveSettings::addNumber(QSpinBox* box, int setting, std::function<int ()> read, std::function<bool (int)> write) {
	auto field = std::make_unique<Field>();
	field->setting = setting;
	field->read = [box, read = std::move(read)] {
		// A field that is being edited keeps its text until it is applied.
		const auto value = read();
		if(box->value() != value) {
			box->setValue(value);
		}
	};
	field->write = [box, write = std::move(write)] { return write(box->value()); };
	auto* raw = field.get();
	watch(*raw, new QTimer(box));
	const auto edited = [this, raw] {
		if(loading) {
			return;
		}
		raw->pending = true;
		raw->timer->start();
	};
	connect(box, QOverload<int>::of(&QSpinBox::valueChanged), this, edited);
	connect(box, &QSpinBox::editingFinished, this, [this, raw] { commit(*raw); });
	show(*field);
	fields.push_back(std::move(field));
}

void LiveSettings::addInt(QSpinBox* box, int setting, int multiplier) {
	addNumber(box, setting, [setting, multiplier] {
		return SettingsManager::getInstance()->get(static_cast<SettingsManager::IntSetting>(setting)) / multiplier;
	}, [setting, multiplier](int value) {
		auto* settings = SettingsManager::getInstance();
		const auto key = static_cast<SettingsManager::IntSetting>(setting);
		const long long wanted = static_cast<long long>(value) * multiplier;
		const int stored = wanted > 0x7fffffffLL ? 0x7fffffff : static_cast<int>(wanted);
		if(settings->get(key) == stored) {
			return false;
		}
		settings->set(key, stored);
		return true;
	});
}

void LiveSettings::addText(QLineEdit* box, int setting, std::function<QString ()> read, std::function<bool (const QString&)> write) {
	auto field = std::make_unique<Field>();
	field->setting = setting;
	field->read = [box, read = std::move(read)] {
		const auto text = read();
		if(box->text() != text) {
			box->setText(text);
		}
	};
	field->write = [box, write = std::move(write)] { return write(box->text()); };
	auto* raw = field.get();
	watch(*raw, new QTimer(box));
	connect(box, &QLineEdit::textEdited, this, [this, raw] {
		if(loading) {
			return;
		}
		raw->pending = true;
		raw->timer->start();
	});
	connect(box, &QLineEdit::editingFinished, this, [this, raw] { commit(*raw); });
	show(*field);
	fields.push_back(std::move(field));
}

void LiveSettings::addCombo(QComboBox* box, int setting, std::function<void ()> read, std::function<bool ()> write) {
	auto field = std::make_unique<Field>();
	field->setting = setting;
	field->read = std::move(read);
	field->write = std::move(write);
	auto* raw = field.get();
	connect(box, QOverload<int>::of(&QComboBox::activated), this, [this, raw](int) {
		if(loading) {
			return;
		}
		raw->pending = true;
		commit(*raw);
	});
	show(*field);
	fields.push_back(std::move(field));
}

void LiveSettings::reload() {
	for(auto& field: fields) {
		if(!field->pending && field->read) {
			show(*field);
		}
	}
}

void LiveSettings::commitAll() {
	for(auto& field: fields) {
		commit(*field);
	}
}

void LiveSettings::notify(int setting) {
	changed(setting);
}

}
