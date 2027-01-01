/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The self-test of the windows that are tabs (--smoke-frames FOLDER): drives the favorite hubs, the public hub list,
// and what comes after them through the program's own code, and writes what it found as JSON (FOLDER/frames.json)
// with a picture of each window.

#pragma once

#include <QString>

namespace nox {

class MainWindow;

struct FramesSmokeOptions {
	/** A public hub list that can be fetched (http://127.0.0.1:port/hublist.xml). */
	QString hubList;
	/** A hub to open in a window and drive (the fake hub of the test: it makes users join and leave when told to). */
	QString hub;
	/** The address (https://127.0.0.1:port) of a local server that has the country database to download; empty for none. */
	QString geoServer;
	/** A plugin package (.dcext2) to install, use and remove: the SDK's example plugin, which the build packs for the test. */
	QString plugin;
	/** The address (https://127.0.0.1:port/) of a local server that has lists of plugins for the plugin browser; empty for none. */
	QString pluginLists;
	/** The public key that its plugins.xml is signed for. */
	QString pluginKey;
	/** Which part of it to do, so that several copies of the program can do them at the same time: "commands", "parts", "tools" or "lists".
	 * Empty for all of them, one after the other. */
	QString part;
	bool does(const char* name) const { return part.isEmpty() || part == QLatin1String(name); }
};

/** Returns 0 when every check passed. */
int runFramesSmoke(MainWindow* window, const QString& folder, const FramesSmokeOptions& options);

} // namespace nox
