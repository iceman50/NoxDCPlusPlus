/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Keeps the country database (GeoLite2 Country) up to date, as the older Windows program's GeoIPUpdate does: once a day, from
// MaxMind with the user's account and license key, or from an HTTPS address of the user's choice. The download runs on
// a thread of its own, through the core's HTTP manager (so the transfer list shows it); the window asks every second
// whether it finished.

#pragma once

#include <memory>
#include <string>

namespace nox {

class GeoIpTransfer;

class GeoIpUpdate {
public:
	~GeoIpUpdate();

	/** Starts a download when one is due (the database is older than a day and none was tried in the last six hours), or
	 * at once when `force` is set. Does nothing when the country database is off, or one is under way. With `force`,
	 * a setting that is missing is said in the system log. */
	void startUpdate(bool force);
	/** Whether a download that was under way has finished with a new database (once per download); logs how it ended. */
	bool poll();
	/** Whether a download is under way. */
	bool running() const;
	/** Stops the download that is under way. */
	void stop();

	/** What goes into the settings for a license key (readable only with the key file of this profile), and back; the
	 * Windows program uses the data protection of the user's account the same way. An empty string for a key that
	 * is empty, damaged or from another profile. */
	static std::string protectKey(const std::string& key);
	static std::string unprotectKey(const std::string& stored);
	/** Protects a license key that was stored as typed (by an earlier version), leaving the setting as it is otherwise. */
	static void protectStoredKey();
	/** An HTTPS address without a user name or control characters. */
	static bool validHostedUrl(const std::string& url);

private:
	std::shared_ptr<GeoIpTransfer> transfer;
	bool pending = false;
};

} // namespace nox
