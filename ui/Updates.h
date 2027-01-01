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

#pragma once

#include <dcpp/core/update/UpdateInfo.h>

#include <atomic>
#include <functional>
#include <optional>
#include <thread>
#include <utility>

#include <QObject>
#include <QString>
#include <QStringList>

namespace nox {

/**
 * Looks for a new release of NoxDC++, once a day and when the user asks, and gets it when the user wants it. What may be installed is decided by the
 * signature of the version file (dcpp/core/update/UpdateInfo.h). Nothing is downloaded or installed on its own.
 */
class Updates : public QObject {
	Q_OBJECT

public:
	/** How this copy of the program takes a new version. */
	enum class Way {
		/** The program replaces its own files: a copy that was unpacked into a folder (Windows). */
		Replace,
		/** The setup program does it: a copy that was installed with it (Windows). */
		Setup,
		/** The package is downloaded, and the user installs it with the tool of the distribution (Linux). */
		Package,
		/** Only the page of the release is shown: a copy that was built from the sources, or one in a folder that can't be written to. */
		Page
	};

	/** What main() does when the program has saved everything and closed. */
	struct Plan {
		Way way = Way::Page;
		/** The folder with the new files, or the setup program. */
		QString path;
		std::string sha256;
		std::string version;
	};

	explicit Updates(QObject* parent = nullptr);
	~Updates() override;

	/** Looks for a new version: at once when it was asked for, and otherwise when the setting is on and the last time was a day ago. checked() says what
	 * came of it. */
	void check(bool asked);
	/** What the last check found, when that is newer than this program. */
	const std::optional<dcpp::UpdateInfo>& found() const { return info; }
	/** The user doesn't want to hear of this version again until there is a newer one. */
	void skip();

	Way way() const;
	/** The package that is for this copy; null when the release has none. */
	const dcpp::UpdateInfo::Package* package() const;

	/** Downloads the package, compares it with the version file and, with Way::Replace, unpacks it. downloaded() says what came of it. */
	void download();
	/** Stops what is under way and removes what was downloaded. */
	void cancel();
	/** Removes what an update that was installed has left: the files there were before it, and the setup program. Not while there is one under way. */
	void removeLeftovers();
	bool busy() const { return running; }
	/** What was downloaded and is ready. */
	const std::optional<Plan>& ready() const { return plan; }
	/** Gives away what is ready, for main(): cancel() leaves it alone from now on. Or takes it back. */
	std::optional<Plan> take() { return std::exchange(plan, std::nullopt); }
	void giveBack(std::optional<Plan> value) { plan = std::move(value); }
	/** Way::Package: the command that installs what was downloaded. */
	QString command() const;

	/** Installs it, when the core is stopped, and starts the program again with these arguments (with Way::Setup the setup program is started).
	 * @return what went wrong, or nothing */
	static QString install(const Plan& plan, const QStringList& arguments);

	/** For the self-test: another server and another key, and the way and the system that the package is for. */
	void pretend(const std::string& address, const std::string& key);
	void pretend(Way way, const std::string& system, const std::string& kind);
	void pretend(std::optional<dcpp::UpdateInfo> found) { info = std::move(found); }

Q_SIGNALS:
	/** @param error why it is not known whether there is a new version; empty when it is */
	void checked(const QString& error, bool asked);
	void progress(qint64 done, qint64 size);
	/** @param error why there is none; empty when ready() has it */
	void downloaded(const QString& error);

private:
	/** Does this on a thread of its own; there is never more than one. */
	void start(std::function<void ()> work);
	/** Calls this in the thread of the window. */
	void tell(std::function<void ()> what);
	void stop();

	std::string address, key;
	std::optional<Way> pretendedWay;
	std::string system, kind;
	std::optional<dcpp::UpdateInfo> info;
	std::optional<Plan> plan;
	std::thread worker;
	std::atomic<bool> cancelled { false };
	/** Something is under way (as the thread of the window sees it). */
	bool running = false;
	/** What a thread says that was stopped since is not listened to. */
	unsigned round = 0;
};

} // namespace nox
