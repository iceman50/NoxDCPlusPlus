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

// Fields that change settings as they are edited, as win32/settings/base/LiveSettings does for the Windows
// Experimental window: a check box applies when it is clicked, a number or a text when the typing pauses, when Enter is
// pressed or when the field is left. The settings are the core's, named by their SettingsManager index.

#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <QObject>
#include <QString>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;
class QTimer;

namespace nox {

class LiveSettings : public QObject {
	Q_OBJECT

public:
	/** Called after a setting changed, with its SettingsManager index. */
	typedef std::function<void (int setting)> ChangedF;

	explicit LiveSettings(ChangedF changed, QObject* parent = nullptr);
	~LiveSettings() override;

	void addBool(QCheckBox* box, int setting);

	/** A number field (the limits are the box's), shown in units of `multiplier`: a setting kept in bytes and edited in KiB
	 * has a multiplier of 1024. */
	void addInt(QSpinBox* box, int setting, int multiplier = 1);

	/** A number field of a value kept somewhere else: `read` returns it, and `write` keeps it and says whether it changed. */
	void addNumber(QSpinBox* box, int setting, std::function<int ()> read, std::function<bool (int)> write);

	/** A text field: `read` returns the text to show, `write` keeps the text and says whether the setting changed. */
	void addText(QLineEdit* box, int setting, std::function<QString ()> read, std::function<bool (const QString&)> write);

	/** A drop-down: `read` selects the stored value, `write` stores the selection and says whether the setting changed. */
	void addCombo(QComboBox* box, int setting, std::function<void ()> read, std::function<bool ()> write);

	/** Show the stored values again after something else changed them. A field with an edit still waiting to be applied
	 * keeps its text. */
	void reload();

	/** Apply every field with an edit still waiting for its typing pause. */
	void commitAll();

	/** Report a setting that something stored itself, without a field here. */
	void notify(int setting);

	/** How long the typing must pause before a field applies, in milliseconds. */
	static constexpr int typingPause = 700;

private:
	struct Field;

	void show(Field& field);
	void commit(Field& field);
	void watch(Field& field, QTimer* timer);

	ChangedF changed;
	std::vector<std::unique_ptr<Field>> fields;
	bool loading = false;
};

}
