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

#include "ProgramFiles.h"

#include "Convert.h"
#include "Paths.h"

#include <filesystem>
#include <system_error>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QThread>

#include <dcpp/core/io/FsPath.h>

namespace nox::programfiles {

namespace fs = std::filesystem;

namespace {

const QString previousName = QStringLiteral("previous-version");
const QString stagingName = QStringLiteral("new-version");
/** Only folders with this in them are removed: one of the user may have the same name. */
const QString markerName = QStringLiteral("made-by-the-update-of-noxdc.txt");

fs::path pathOf(const QString& file) {
	return dcpp::toFsPath(ss(file));
}

bool mark(const QString& folder) {
	QFile marker(QDir(folder).filePath(markerName));
	return QDir().mkpath(folder) && marker.open(QIODevice::WriteOnly) &&
		marker.write("The update of NoxDC++ made this folder. It removes it when the new version has run for a while.\n") > 0;
}

bool ours(const QString& folder) {
	return QFileInfo::exists(QDir(folder).filePath(markerName));
}

/** Moves a file within a disk. A program that looks for viruses may have a new file open for a moment. */
std::error_code move(const QString& from, const QString& to) {
	std::error_code error;
	for(int attempt = 0; attempt < 10; ++attempt) {
		if(attempt > 0) {
			QThread::msleep(200);
		}
		fs::rename(pathOf(from), pathOf(to), error);
		if(!error) {
			break;
		}
	}
	return error;
}

bool remove(const QString& folder) {
	if(!QFileInfo::exists(folder)) {
		return true;
	}
	if(!ours(folder)) {
		return false;
	}
	// The marker goes last: what can't be removed now is found again.
	std::vector<QString> folders;
	QDirIterator files(folder, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
	bool done = true;
	while(files.hasNext()) {
		const auto info = files.nextFileInfo();
		if(info.isDir() && !info.isSymLink()) {
			folders.push_back(info.filePath());
		} else if(info.fileName() != markerName) {
			done &= QFile::remove(info.filePath());
		}
	}
	if(!done) {
		return false;
	}
	for(auto i = folders.rbegin(); i != folders.rend(); ++i) {
		done &= QDir().rmdir(*i);
	}
	return done && QFile::remove(QDir(folder).filePath(markerName)) && QDir().rmdir(folder);
}

} // unnamed namespace

QString folder() {
	return systemFolder(QCoreApplication::applicationDirPath());
}

bool writable(const QString& folder) {
	// (What the system says of the rights to a folder is not the whole truth on Windows.)
	QTemporaryFile probe(QDir(folder).filePath(QStringLiteral("nox-XXXXXX.tmp")));
	return probe.open();
}

QString prepare(const QString& folder) {
	const auto staging = QDir(folder).filePath(stagingName);
	return remove(staging) && mark(staging) ? systemFolder(staging) : QString();
}

QString previous(const QString& folder) {
	return systemFolder(QDir(folder).filePath(previousName));
}

QString replace(const QString& from, const QString& folder) {
	const auto text = [](const char* message) { return QCoreApplication::translate("ProgramFiles", message); };
	const QDir source(from), target(folder), previous(programfiles::previous(folder));
	if(!remove(previous.path())) {
		return text(QT_TRANSLATE_NOOP("ProgramFiles", "The folder %1 is in the way")).arg(QDir::toNativeSeparators(previous.path()));
	}
	std::vector<QString> names;
	QDirIterator files(from, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
	while(files.hasNext()) {
		names.push_back(source.relativeFilePath(files.next()));
	}
	if(names.empty()) {
		return text(QT_TRANSLATE_NOOP("ProgramFiles", "The new version has no files"));
	}

	// What was done, in its order: from where to where a file was moved.
	std::vector<std::pair<QString, QString>> moved;
	QString problem;
	const auto step = [&](const QString& file, const QString& to) {
		const auto error = QDir().mkpath(QFileInfo(to).path()) ? move(file, to) : std::make_error_code(std::errc::permission_denied);
		if(error) {
			problem = text(QT_TRANSLATE_NOOP("ProgramFiles", "%1 can't be moved: %2")).arg(QDir::toNativeSeparators(file), QString::fromLocal8Bit(error.message().c_str()));
			return false;
		}
		moved.emplace_back(file, to);
		return true;
	};
	if(!mark(previous.path())) {
		return text(QT_TRANSLATE_NOOP("ProgramFiles", "Nothing can be written into the folder of the program"));
	}
	for(const auto& name: names) {
		const auto file = target.filePath(name);
		const bool there = QFileInfo::exists(file);
		if(name == markerName || (there && name.compare(QLatin1String("noxboot.xml"), Qt::CaseInsensitive) == 0)) {
			continue;
		}
		if((there && !step(file, previous.filePath(name))) || !step(source.filePath(name), file)) {
			break;
		}
	}
	if(!problem.isEmpty()) {
		for(auto i = moved.rbegin(); i != moved.rend(); ++i) {
			if(const auto error = move(i->second, i->first)) {
				// (The files are all there, in the two folders. This says so, as nothing else can be done about it.)
				return problem + QLatin1Char('\n') + text(QT_TRANSLATE_NOOP("ProgramFiles", "%1 could not be put back. The files of the version you had are in %2"))
					.arg(QDir::toNativeSeparators(i->first), QDir::toNativeSeparators(previous.path()));
			}
		}
		remove(previous.path());
	}
	return problem;
}

bool removeLeftovers(const QString& folder) {
	const QDir target(folder);
	bool done = true;
	for(const auto& name: { previousName, stagingName }) {
		const auto path = target.filePath(name);
		done &= !ours(path) || remove(path);
	}
	return done;
}

} // namespace nox::programfiles
