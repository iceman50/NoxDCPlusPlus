/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What the program does when the settings dialog is accepted, as MainWindow::handleSettings of the Windows
// program does: the core is told what changed (the connectivity is set up again, the hubs hear of a new
// description), and the settings are saved. The one place of the settings code that calls the core's managers.

#pragma once

#include <QString>

#include <memory>

namespace nox {

class SettingsApply {
public:
	/** Take note of the settings the core has to react to: call it before the dialog opens. */
	SettingsApply();
	~SettingsApply();

	/** Save the settings and let the core react to what changed. Returns the reason when a port could not be
	 * opened (shown to the user), otherwise an empty string. */
	QString apply();

	/** After apply(): what the desktop did not take (the links it opens, the start with the session); empty when all is well. */
	const QString& desktopError() const { return desktopProblem; }
	/** After apply(): the icons of files and folders come from another place than before. */
	bool fileIconsChanged() const;
	/** After apply(): the interval of the periodic save of the settings is not the one it was. */
	bool saveIntervalChanged() const;
	/** After apply(): the country database was turned on or off, or the format of countries changed (the lists show them again). */
	bool countriesChanged() const;
	/** After apply(): what decides where the country database is downloaded from changed. */
	bool geoSourceChanged() const;

private:
	struct Before;
	std::unique_ptr<Before> before;
	QString desktopProblem;
};

}
