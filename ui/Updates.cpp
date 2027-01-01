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

#include "Updates.h"

#include "Core.h"

#include "Convert.h"
#include "Paths.h"
#include "ProgramFiles.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

#include <openssl/evp.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QSettings>

#include <dcpp/connection/http/HttpConnection.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/compress/Archive.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/version.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::Exception;
using dcpp::File;
using dcpp::HttpConnection;
using dcpp::SettingsManager;
using dcpp::UpdateInfo;

namespace {

constexpr int64_t Day = 24 * 3600;
/** More than any package unpacks to. */
constexpr uint64_t MaxUnpacked = 4ull * 1024 * 1024 * 1024;

class Sha256 {
public:
	Sha256() : context(EVP_MD_CTX_new(), EVP_MD_CTX_free) {
		if(!context || EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) != 1) {
			throw Exception("SHA-256 failed");
		}
	}

	void add(const void* data, size_t size) {
		if(EVP_DigestUpdate(context.get(), data, size) != 1) {
			throw Exception("SHA-256 failed");
		}
	}

	std::string hex() {
		std::array<unsigned char, EVP_MAX_MD_SIZE> bytes;
		unsigned int size = 0;
		if(EVP_DigestFinal_ex(context.get(), bytes.data(), &size) != 1) {
			throw Exception("SHA-256 failed");
		}
		return QByteArray::fromRawData(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(size)).toHex().toStdString();
	}

private:
	std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context;
};

HttpConnection::Options transport(const std::atomic<bool>& cancelled, const std::string& proxy) {
	HttpConnection::Options options;
	options.httpsOnly = true;
	options.proxy = proxy;
	options.cancelled = [&cancelled] { return cancelled.load(); };
	return options;
}

/** What an exception of the core says; a library can throw others. */
template<typename Work>
QString attempt(Work work) {
	try {
		work();
		return QString();
	} catch(const std::exception& e) {
		return qs(e.what());
	}
}

/** Where a setup program is downloaded to. */
QString setupFolder() {
	return qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_LOCAL) + "Updates" PATH_SEPARATOR_STR);
}

#ifdef Q_OS_WIN
/** Whether the setup program put this copy where it is. */
bool installedBySetup() {
	const QSettings registry(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\NoxDC++"), QSettings::Registry64Format);
	const auto folder = registry.value(QStringLiteral("Install_Dir")).toString();
	return !folder.isEmpty() && QDir(folder) == QDir(programfiles::folder());
}
#else
/** What the distribution installs: "deb", "rpm" or "arch"; nothing for one that none of the packages is for. */
std::string packageKind() {
	QFile file(QStringLiteral("/etc/os-release"));
	QStringList names;
	if(file.open(QIODevice::ReadOnly)) {
		for(const auto& line: QString::fromUtf8(file.read(16384)).split(QLatin1Char('\n'))) {
			if(line.startsWith(QLatin1String("ID=")) || line.startsWith(QLatin1String("ID_LIKE="))) {
				names += line.mid(line.indexOf(QLatin1Char('=')) + 1).remove(QLatin1Char('"')).split(QLatin1Char(' '), Qt::SkipEmptyParts);
			}
		}
	}
	const auto any = [&names](std::initializer_list<const char*> wanted) {
		return std::any_of(wanted.begin(), wanted.end(), [&names](const char* name) { return names.contains(QLatin1String(name)); });
	};
	return any({ "debian", "ubuntu" }) ? "deb" : any({ "fedora", "rhel" }) ? "rpm" : any({ "arch" }) ? "arch" : "";
}
#endif

} // unnamed namespace

Updates::Updates(QObject* parent) : QObject(parent), address(UpdateInfo::ADDRESS), key(UpdateInfo::PUBLIC_KEY) {
#ifdef Q_OS_WIN
	system = "windows";
#else
	system = "linux";
#endif
}

Updates::~Updates() {
	stop();
}

void Updates::pretend(const std::string& address_, const std::string& key_) {
	address = address_;
	key = key_;
}

void Updates::pretend(Way way, const std::string& system_, const std::string& kind_) {
	pretendedWay = way;
	system = system_;
	kind = kind_;
}

void Updates::start(std::function<void ()> work) {
	stop();
	cancelled = false;
	running = true;
	worker = std::thread(std::move(work));
}

void Updates::stop() {
	cancelled = true;
	++round;
	running = false;
	if(worker.joinable()) {
		worker.join();
	}
}

void Updates::tell(std::function<void ()> what) {
	QMetaObject::invokeMethod(this, std::move(what), Qt::QueuedConnection);
}

void Updates::check(bool asked) {
	auto* settings = SettingsManager::getInstance();
	const auto now = static_cast<int64_t>(dcpp::TimerManager::getTime());
	if(running) {
		return;
	}
	if(!asked) {
		const auto last = settings->get(SettingsManager::LAST_VERSION_CHECK);
		// (A clock that was wrong once, and ahead, doesn't count.)
		if(plan || !settings->get(SettingsManager::CHECK_NEW_VERSION) || (last <= now && now - last < Day)) {
			return;
		}
	}
	settings->set(SettingsManager::LAST_VERSION_CHECK, now);
	info.reset();
	start([this, asked, mine = round + 1, address = address, key = key, proxy = settings->get(SettingsManager::HTTP_PROXY)] {
		auto result = std::make_shared<std::optional<UpdateInfo>>();
		const auto error = attempt([&] {
			HttpConnection connection(APPNAME " Update");
			auto options = transport(cancelled, proxy);
			options.maxBody = UpdateInfo::MAX_SIZE;
			options.timeoutMs = 60000;
			std::string text;
			try {
				connection.downloadBlocking(address, options, [&](const HttpConnection&, const uint8_t* data, size_t size) {
					text.append(reinterpret_cast<const char*>(data), size);
				});
			} catch(const Exception&) {
				if(connection.getStatusCode() == 404) {
					throw Exception(ss(tr("No release of NoxDC++ has been published there yet")));
				}
				throw;
			}
			*result = UpdateInfo::read(text, key);
		});
		tell([this, asked, mine, error, result] {
			if(mine != round) {
				return;
			}
			running = false;
			if(*result && UpdateInfo::newer((*result)->version, dcpp::versionString)) {
				const auto skipped = SettingsManager::getInstance()->get(SettingsManager::SKIPPED_VERSION);
				if(asked || skipped.empty() || UpdateInfo::newer((*result)->version, skipped)) {
					info = std::move(*result);
				}
			}
			Q_EMIT checked(error, asked);
		});
	});
}

void Updates::skip() {
	if(info) {
		SettingsManager::getInstance()->set(SettingsManager::SKIPPED_VERSION, info->version);
	}
}

Updates::Way Updates::way() const {
	if(pretendedWay) {
		return *pretendedWay;
	}
#ifdef Q_OS_WIN
	return installedBySetup() ? Way::Setup : programfiles::writable(programfiles::folder()) ? Way::Replace : Way::Page;
#else
	return QCoreApplication::applicationDirPath() == QLatin1String("/usr/bin") && !packageKind().empty() ? Way::Package : Way::Page;
#endif
}

const UpdateInfo::Package* Updates::package() const {
	if(!info) {
		return nullptr;
	}
	const auto wanted = [&]() -> std::string {
		if(!kind.empty()) {
			return kind;
		}
		switch(way()) {
		case Way::Replace: return "portable";
		case Way::Setup: return "installer";
#ifndef Q_OS_WIN
		case Way::Package: return packageKind();
#endif
		default: return {};
		}
	}();
	return info->find(system, wanted);
}

void Updates::download() {
	const auto* wanted = package();
	if(!wanted || running) {
		return;
	}
	plan.reset();
	Plan next;
	next.way = way();
	next.sha256 = wanted->sha256;
	next.version = info->version;
	QString file, unpacked;
	if(next.way == Way::Replace) {
		const auto staging = programfiles::prepare(programfiles::folder());
		if(staging.isEmpty()) {
			Q_EMIT downloaded(tr("Nothing can be written into the folder of the program"));
			return;
		}
		file = staging + QStringLiteral("package.zip");
		unpacked = systemFolder(staging + QStringLiteral("files"));
		next.path = unpacked;
	} else {
		next.path = file = (next.way == Way::Setup ? setupFolder() : qs(dcpp::Util::getPath(dcpp::Util::PATH_DOWNLOADS))) + qs(wanted->fileName());
	}

	start([this, mine = round + 1, next, file, unpacked, wanted = *wanted, proxy = SettingsManager::getInstance()->get(SettingsManager::HTTP_PROXY)] {
		// (Until it is known to be good it has another name.)
		const auto path = ss(file), partial = path + ".part";
		const auto error = attempt([&] {
			File::ensureDirectory(path);
			{
				File output(partial, File::WRITE, File::CREATE | File::TRUNCATE);
				Sha256 hash;
				int64_t done = 0;
				auto last = std::chrono::steady_clock::now();
				HttpConnection connection(APPNAME " Update");
				auto options = transport(cancelled, proxy);
				options.maxBody = static_cast<uint64_t>(wanted.size);
				options.timeoutMs = 6 * 3600 * 1000ull;
				options.idleTimeoutMs = 60000;
				connection.downloadBlocking(wanted.url, options, [&](const HttpConnection&, const uint8_t* data, size_t size) {
					output.write(data, size);
					hash.add(data, size);
					done += static_cast<int64_t>(size);
					if(const auto now = std::chrono::steady_clock::now(); now - last > std::chrono::milliseconds(200)) {
						last = now;
						tell([this, mine, done, all = wanted.size] {
							if(mine == round) {
								Q_EMIT progress(done, all);
							}
						});
					}
				});
				output.flush();
				if(done != wanted.size || hash.hex() != wanted.sha256) {
					throw Exception(ss(tr("What was downloaded is not the package that the version file names")));
				}
			}
			File::deleteFile(path);
			File::renameFile(partial, path);
			if(!unpacked.isEmpty()) {
				dcpp::Archive(path).extract(ss(unpacked), 16384, MaxUnpacked, MaxUnpacked);
				File::deleteFile(path);
			}
		});
		if(!error.isEmpty()) {
			File::deleteFile(partial);
		}
		tell([this, mine, error, next] {
			if(mine != round) {
				return;
			}
			running = false;
			if(error.isEmpty()) {
				plan = next;
			} else if(next.way == Way::Replace) {
				programfiles::removeLeftovers(programfiles::folder());
			}
			Q_EMIT downloaded(error);
		});
	});
}

void Updates::cancel() {
	const bool under = running;
	stop();
	if(plan && plan->way == Way::Setup) {
		File::deleteFile(ss(plan->path));
	}
	if(under || (plan && plan->way == Way::Replace)) {
		programfiles::removeLeftovers(programfiles::folder());
	}
	plan.reset();
}

void Updates::removeLeftovers() {
	if(running || plan) {
		return;
	}
	programfiles::removeLeftovers(programfiles::folder());
	// (A setup program that is still open can't be removed: the next start does it. The folder goes when nothing else is in it.)
	QDir folder(setupFolder());
	for(const auto& name: folder.entryList({ QStringLiteral("NoxDCPlusPlus-*-Setup.exe"), QStringLiteral("NoxDCPlusPlus-*-Setup.exe.part") }, QDir::Files)) {
		folder.remove(name);
	}
	QDir().rmdir(folder.path());
}

QString Updates::command() const {
#ifndef Q_OS_WIN
	if(plan && plan->way == Way::Package) {
		auto file = plan->path;
		file.replace(QLatin1Char('\''), QLatin1String("'\\''"));
		const auto type = kind.empty() ? packageKind() : kind;
		const auto tool = type == "deb" ? QStringLiteral("sudo apt install") : type == "rpm" ? QStringLiteral("sudo dnf install") : QStringLiteral("sudo pacman -U");
		return tool + QStringLiteral(" '") + file + QLatin1Char('\'');
	}
#endif
	return QString();
}

QString Updates::install(const Plan& plan, const QStringList& arguments) {
	const auto program = QCoreApplication::applicationFilePath();
	if(plan.way == Way::Replace) {
		const auto error = programfiles::replace(plan.path, programfiles::folder());
		// (The version there was starts again when it could not be replaced.)
		if(!QProcess::startDetached(program, arguments) && error.isEmpty()) {
			return tr("NoxDC++ could not be started again");
		}
		return error;
	}
	if(plan.way == Way::Setup) {
		return attempt([&] {
			// As long as it is open here nobody can write to it: what is started is what the version file names.
			File setup(ss(plan.path), File::READ, File::OPEN);
			Sha256 hash;
			std::vector<char> buffer(1024 * 1024);
			for(size_t size = buffer.size(); setup.read(buffer.data(), size) > 0; size = buffer.size()) {
				hash.add(buffer.data(), size);
			}
			if(hash.hex() != plan.sha256) {
				throw Exception(ss(tr("The setup program is not the one that was downloaded")));
			}
			// (Windows asks for the rights that it needs.)
			if(!QProcess::startDetached(plan.path, {})) {
				throw Exception(ss(tr("The setup program could not be started: %1").arg(QDir::toNativeSeparators(plan.path))));
			}
		});
	}
	return QString();
}

} // namespace nox
