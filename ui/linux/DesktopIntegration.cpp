/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "DesktopIntegration.h"

#include "Convert.h"
#include "settings/Icons.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QPixmap>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>

#include <dcpp/util/Util.h>

namespace nox::desktop {

namespace {

const QString desktopId = QStringLiteral("noxdcpp.desktop");
const QString pluginType = QStringLiteral("application/x-noxdcpp-plugin");
/** What the program was called until it was the only one with windows. */
const QString olderName = QStringLiteral("nox-qt");
/** The line that tells the files this program wrote from the ones of a package or of the user. */
const QString ownMark = QStringLiteral("X-NoxDCpp-Written=true");

QString tr(const char* text) {
	return QCoreApplication::translate("DesktopIntegration", text);
}

QStringList typesOf(Kind kind) {
	const auto scheme = [](const char* name) { return QStringLiteral("x-scheme-handler/") + QString::fromLatin1(name); };
	switch(kind) {
	case Kind::Hubs: return { scheme("adc"), scheme("adcs"), scheme("dchub"), scheme("dchubs"), scheme("nmdcs") };
	case Kind::Magnets: return { scheme("magnet") };
	case Kind::Plugins: return { pluginType };
	}
	return {};
}

QString configFolder() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation); }
QString dataFolder() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation); }

/** The profile folder when it is not the usual one: a link that is opened later is for this copy, so its folder is named. */
QString otherProfile() {
	const auto folder = QDir::cleanPath(qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG)));
	return folder == QDir::cleanPath(QDir::homePath() + QStringLiteral("/.noxdc++")) ? QString() : folder;
}

// ---- The entries of programs (.desktop files) ------------------------------------------------------------------------------------

/** The value of a key of the entry; empty when the file or the key is not there. */
QString entryValue(const QString& path, const QString& key) {
	QFile file(path);
	if(path.isEmpty() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		return QString();
	}
	bool inEntry = false;
	const auto lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
	for(const auto& line: lines) {
		if(line.startsWith(QLatin1Char('['))) {
			inEntry = line.trimmed() == QStringLiteral("[Desktop Entry]");
		} else if(inEntry && line.section(QLatin1Char('='), 0, 0).trimmed() == key) {
			return line.section(QLatin1Char('='), 1).trimmed();
		}
	}
	return QString();
}

QString execLine() {
	const auto profile = otherProfile();
	return QStringLiteral("Exec=") + quoted(QCoreApplication::applicationFilePath())
		+ (profile.isEmpty() ? QString() : QStringLiteral(" --config ") + quoted(profile));
}

bool isOurs(const QString& path) {
	return !entryValue(path, ownMark.section(QLatin1Char('='), 0, 0)).isEmpty();
}

/** The entry starts this very program (a copy of another build is not the one). */
bool startsThis(const QString& path) {
	const auto exec = entryValue(path, QStringLiteral("Exec"));
	if(exec.isEmpty()) {
		return false;
	}
	auto name = programOf(exec);
	if(!name.contains(QLatin1Char('/'))) {
		// An entry can leave the folder to the search path.
		name = QStandardPaths::findExecutable(name);
	}
	const QFileInfo program(name);
	return !name.isEmpty() && program.exists() && program.canonicalFilePath() == QFileInfo(QCoreApplication::applicationFilePath()).canonicalFilePath();
}

/** The entry starts this program with the profile in use. */
bool startsThisProfile(const QString& path) {
	const auto profile = otherProfile();
	const auto exec = entryValue(path, QStringLiteral("Exec"));
	return startsThis(path) && (profile.isEmpty() ? !exec.contains(QStringLiteral("--config")) : exec.contains(QStringLiteral("--config ") + quoted(profile)));
}

QString writeFile(const QString& path, const QByteArray& data) {
	QDir().mkpath(QFileInfo(path).absolutePath());
	QSaveFile file(path);
	if(!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
		return tr("Cannot write %1: %2").arg(path, file.errorString());
	}
	return QString();
}

/** An entry that starts nox-qt in the folder of this program, where it is no more, starts this program from now on. All else in the
entry stays: the profile, and what the user or the desktop switched off in it. */
void renameProgram(const QString& path) {
	const QFileInfo current(QCoreApplication::applicationFilePath());
	const auto exec = entryValue(path, QStringLiteral("Exec"));
	const auto named = programOf(exec);
	const QFileInfo older(named);
	if(older.fileName() != olderName) {
		return;
	}
	if(named == olderName) {
		// An entry can leave the folder to the search path.
		if(!QStandardPaths::findExecutable(olderName).isEmpty() || QStandardPaths::findExecutable(current.fileName()).isEmpty()) {
			return;
		}
	} else if(older.exists() || QFileInfo(older.absolutePath()).canonicalFilePath() != QFileInfo(current.absolutePath()).canonicalFilePath()) {
		return;
	}
	const auto wanted = named.chopped(olderName.size()) + current.fileName();
	for(auto at = exec.indexOf(olderName); at >= 0; at = exec.indexOf(olderName, at + 1)) {
		// (A folder can have that name, too.)
		auto line = exec;
		line.replace(at, olderName.size(), current.fileName());
		if(programOf(line) != wanted) {
			continue;
		}
		QFile file(path);
		if(file.open(QIODevice::ReadOnly)) {
			auto text = QString::fromUtf8(file.readAll());
			file.close();
			writeFile(path, text.replace(exec, line).toUtf8());
		}
		return;
	}
}

QString menuEntry() { return dataFolder() + QStringLiteral("/applications/") + desktopId; }
QString menuIcon() { return dataFolder() + QStringLiteral("/icons/hicolor/48x48/apps/noxdcpp.png"); }
QString typeFile() { return dataFolder() + QStringLiteral("/mime/packages/noxdcpp.xml"); }
QString sessionEntry() { return configFolder() + QStringLiteral("/autostart/") + desktopId; }

/** The entry the desktop finds first under the name of the program. */
QString foundEntry() {
	return QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("applications/") + desktopId);
}

QByteArray entryText(bool session) {
	QStringList lines{ QStringLiteral("[Desktop Entry]"), QStringLiteral("Type=Application"), QStringLiteral("Name=NoxDC++"),
		QStringLiteral("GenericName=Direct Connect client"), QStringLiteral("Comment=Chat in Direct Connect hubs, search and share files"),
		execLine() + (session ? QString() : QStringLiteral(" %U")), QStringLiteral("Icon=noxdcpp"), QStringLiteral("Terminal=false") };
	if(session) {
		lines << QStringLiteral("X-GNOME-Autostart-enabled=true");
	} else {
		QStringList types;
		for(const auto kind: { Kind::Magnets, Kind::Hubs, Kind::Plugins }) {
			types += typesOf(kind);
		}
		lines << QStringLiteral("Categories=Network;FileTransfer;P2P;Qt;") << QStringLiteral("MimeType=") + types.join(QLatin1Char(';')) + QLatin1Char(';')
			<< QStringLiteral("StartupNotify=true") << QStringLiteral("StartupWMClass=noxdcpp");
	}
	lines << ownMark << QString();
	return lines.join(QLatin1Char('\n')).toUtf8();
}

/** Sees to it that the desktop knows the program: by the entry of a package, or by one of the user that this writes. */
QString provideEntry() {
	const auto own = menuEntry();
	if(startsThisProfile(foundEntry())) {
		return QString();
	}
	// An entry the package installed is used again once the one written for another build is gone.
	if(isOurs(own)) {
		QFile::remove(own);
		if(startsThisProfile(foundEntry())) {
			return QString();
		}
	}
	if(QFileInfo::exists(own)) {
		return tr("%1 is an entry of another copy of the program; it was left as it is.").arg(own);
	}
	const auto error = writeFile(own, entryText(false));
	if(error.isEmpty() && !QIcon::hasThemeIcon(QStringLiteral("noxdcpp")) && !QFileInfo::exists(menuIcon())) {
		QDir().mkpath(QFileInfo(menuIcon()).absolutePath());
		programIcon("DCPlusPlus").pixmap(QSize(48, 48), 1.0).save(menuIcon(), "PNG");
	}
	return error;
}

// ---- What is opened with what (mimeapps.list) ------------------------------------------------------------------------------------

/** A file of associations. Its lines stay as they are, but for the ones that change. */
class Associations {
public:
	explicit Associations(const QString& path) : path(path) {
		QFile file(path);
		if(file.open(QIODevice::ReadOnly | QIODevice::Text)) {
			lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
			while(!lines.isEmpty() && lines.back().trimmed().isEmpty()) {
				lines.removeLast();
			}
		}
	}

	QStringList programs(const char* group, const QString& type) const {
		const int line = find(group, type);
		return line < 0 ? QStringList() : lines[line].section(QLatin1Char('='), 1).split(QLatin1Char(';'), Qt::SkipEmptyParts);
	}

	void setPrograms(const char* group, const QString& type, const QStringList& programs) {
		const int line = find(group, type);
		if(programs.isEmpty()) {
			if(line >= 0) {
				lines.removeAt(line);
				dropEmptyGroup(group);
				changed = true;
			}
			return;
		}
		const auto text = type + QLatin1Char('=') + programs.join(QLatin1Char(';')) + QLatin1Char(';');
		if(line >= 0) {
			changed = changed || lines[line] != text;
			lines[line] = text;
			return;
		}
		changed = true;
		int place = heading(group);
		if(place < 0) {
			if(!lines.isEmpty()) {
				lines << QString();
			}
			lines << QLatin1Char('[') + QString::fromLatin1(group) + QLatin1Char(']');
			place = static_cast<int>(lines.size()) - 1;
		}
		lines.insert(place + 1, text);
	}

	/** Adds this program to a list, at the front. */
	void add(const char* group, const QString& type) {
		auto all = programs(group, type);
		all.removeAll(desktopId);
		all.prepend(desktopId);
		setPrograms(group, type, all);
	}

	void remove(const char* group, const QString& type) {
		auto all = programs(group, type);
		if(all.removeAll(desktopId) > 0) {
			setPrograms(group, type, all);
		}
	}

	QString save() {
		if(!changed) {
			return QString();
		}
		changed = false;
		return writeFile(path, (lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
	}

private:
	/** A group whose last line went leaves nothing behind, so that a kind that is switched on and off again changes nothing. */
	void dropEmptyGroup(const char* group) {
		const int start = heading(group);
		int end = start + 1;
		while(end < lines.size() && lines[end].trimmed().isEmpty()) {
			++end;
		}
		if(start < 0 || (end < lines.size() && !lines[end].startsWith(QLatin1Char('[')))) {
			return;
		}
		lines.remove(start, end - start);
		while(!lines.isEmpty() && lines.back().trimmed().isEmpty()) {
			lines.removeLast();
		}
	}

	int heading(const char* group) const {
		const auto wanted = QLatin1Char('[') + QString::fromLatin1(group) + QLatin1Char(']');
		for(int i = 0; i < lines.size(); ++i) {
			if(lines[i].trimmed() == wanted) {
				return i;
			}
		}
		return -1;
	}

	int find(const char* group, const QString& type) const {
		const int start = heading(group);
		for(int i = start + 1; start >= 0 && i < lines.size() && !lines[i].startsWith(QLatin1Char('[')); ++i) {
			if(lines[i].section(QLatin1Char('='), 0, 0).trimmed() == type) {
				return i;
			}
		}
		return -1;
	}

	QString path;
	QStringList lines;
	bool changed = false;
};

const char* const Defaults = "Default Applications";
const char* const Added = "Added Associations";
const char* const Removed = "Removed Associations";

/** The names a file of associations can have in a folder: the one of the desktop in use comes before the one of all of them. */
QStringList associationNames() {
	QStringList names;
	const auto desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(QLatin1Char(':'), Qt::SkipEmptyParts);
	for(const auto& desktop: desktops) {
		names << desktop + QStringLiteral("-mimeapps.list");
	}
	names << QStringLiteral("mimeapps.list");
	return names;
}

/** The files of associations of the user: the ones this program may change. */
QStringList ownAssociations() {
	QStringList files;
	for(const auto& name: associationNames()) {
		files << configFolder() + QLatin1Char('/') + name;
	}
	return files;
}

/** All of them, in the order they count. */
QStringList allAssociations() {
	QStringList files;
	const auto add = [&files](const QStringList& folders, const QString& below) {
		for(const auto& folder: folders) {
			for(const auto& name: associationNames()) {
				files << folder + below + QLatin1Char('/') + name;
			}
		}
	};
	add(QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation), QString());
	add(QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation), QStringLiteral("/applications"));
	return files;
}

bool isInstalled(const QString& id) {
	return !QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("applications/") + id).isEmpty();
}

/** The program the desktop opens a type with: the default, or else the first one that says it can. */
QString openerOf(const QString& type) {
	QStringList associated, refused;
	for(const auto& path: allAssociations()) {
		const Associations file(path);
		for(const auto& id: file.programs(Defaults, type)) {
			if(isInstalled(id)) {
				return id;
			}
		}
		refused += file.programs(Removed, type);
		associated += file.programs(Added, type);
	}
	for(const auto& folder: QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
		associated += Associations(folder + QStringLiteral("/applications/mimeinfo.cache")).programs("MIME Cache", type);
	}
	for(const auto& id: associated) {
		if(!refused.contains(id) && isInstalled(id)) {
			return id;
		}
	}
	return QString();
}

/** The desktop has to know what a package of a plugin is before it can open one: a package of the program tells it, and for a
copy that is not installed this does. */
QString providePluginType() {
	if(!QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("mime/packages/noxdcpp.xml")).isEmpty()) {
		return QString();
	}
	const auto tool = QStandardPaths::findExecutable(QStringLiteral("update-mime-database"));
	if(tool.isEmpty()) {
		return tr("The program update-mime-database (package shared-mime-info) is needed to tell the desktop about .dcext2 files.");
	}
	QFile source(QStringLiteral(":/noxdcpp-mime.xml"));
	if(!source.open(QIODevice::ReadOnly)) {
		return source.errorString();
	}
	const auto error = writeFile(typeFile(), source.readAll());
	if(error.isEmpty()) {
		QProcess::execute(tool, { dataFolder() + QStringLiteral("/mime") });
	}
	return error;
}

void forgetPluginType() {
	if(QFile::remove(typeFile())) {
		const auto tool = QStandardPaths::findExecutable(QStringLiteral("update-mime-database"));
		if(!tool.isEmpty()) {
			QProcess::execute(tool, { dataFolder() + QStringLiteral("/mime") });
		}
	}
}

} // unnamed namespace

QString quoted(const QString& argument) {
	QString text;
	for(const auto letter: argument) {
		if(letter == QLatin1Char('\\')) {
			text += QStringLiteral("\\\\\\\\");
		} else if(letter == QLatin1Char('"') || letter == QLatin1Char('`') || letter == QLatin1Char('$')) {
			text += QStringLiteral("\\\\") + letter;
		} else if(letter == QLatin1Char('%')) {
			text += QStringLiteral("%%");
		} else {
			text += letter;
		}
	}
	return QLatin1Char('"') + text + QLatin1Char('"');
}

QString programOf(const QString& exec) {
	QString line = exec.trimmed();
	line.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
	QString program;
	const bool inQuotes = line.startsWith(QLatin1Char('"'));
	for(qsizetype i = inQuotes ? 1 : 0; i < line.size(); ++i) {
		const auto letter = line[i];
		if(inQuotes ? letter == QLatin1Char('"') : letter.isSpace()) {
			break;
		}
		if(letter == QLatin1Char('\\') && i + 1 < line.size()) {
			program += line[++i];
		} else {
			program += letter;
		}
	}
	return program.replace(QStringLiteral("%%"), QStringLiteral("%"));
}

bool startsWithSession() {
	const auto entry = sessionEntry();
	return startsThisProfile(entry) && entryValue(entry, QStringLiteral("Hidden")) != QStringLiteral("true")
		&& entryValue(entry, QStringLiteral("X-GNOME-Autostart-enabled")) != QStringLiteral("false");
}

QString setStartsWithSession(bool on) {
	const auto entry = sessionEntry();
	if(on) {
		return writeFile(entry, entryText(true));
	}
	// The entry of another build, or of another profile, is not this program's to take away.
	if(startsThisProfile(entry) && !QFile::remove(entry)) {
		return tr("Cannot remove %1.").arg(entry);
	}
	return QString();
}

bool opens(Kind kind) {
	if(!startsThisProfile(foundEntry())) {
		return false;
	}
	for(const auto& type: typesOf(kind)) {
		if(openerOf(type) != desktopId) {
			return false;
		}
	}
	return true;
}

QString updateEntries() {
	renameProgram(menuEntry());
	renameProgram(sessionEntry());
	// A package takes the older program away when it is updated, and so does an installation into the same folder.
	const auto left = QStandardPaths::findExecutable(olderName);
	return left.isEmpty() ? QString() :
		tr("An older copy of NoxDC++ is still installed: %1. The program is called noxdcpp now. Update the package of the older copy, or delete it.").arg(left);
}

QString setOpens(Kind kind, bool on) {
	if(on) {
		auto error = provideEntry();
		if(error.isEmpty() && kind == Kind::Plugins) {
			error = providePluginType();
		}
		if(!error.isEmpty()) {
			return error;
		}
	}
	const auto files = ownAssociations();
	for(const auto& path: files) {
		// The file of all desktops is the one to write to; the one of the desktop in use only when it has a say already.
		const bool common = path == files.back();
		Associations file(path);
		for(const auto& type: typesOf(kind)) {
			if(on) {
				if(common || !file.programs(Defaults, type).isEmpty()) {
					file.add(Defaults, type);
				}
				if(common) {
					file.add(Added, type);
				}
				file.remove(Removed, type);
			} else {
				file.remove(Defaults, type);
				file.remove(Added, type);
			}
		}
		const auto error = file.save();
		if(!error.isEmpty()) {
			return error;
		}
	}
	if(!on) {
		// Where the program is the only one there is for a type, the desktop goes on using it unless it is told not to.
		Associations file(files.back());
		for(const auto& type: typesOf(kind)) {
			if(openerOf(type) == desktopId) {
				file.add(Removed, type);
			}
		}
		const auto error = file.save();
		if(!error.isEmpty()) {
			return error;
		}
		if(kind == Kind::Plugins) {
			forgetPluginType();
		}
		// The entry that was written for this goes with the last kind.
		if(isOurs(menuEntry()) && !opens(Kind::Hubs) && !opens(Kind::Magnets) && !opens(Kind::Plugins)) {
			QFile::remove(menuEntry());
			QFile::remove(menuIcon());
		}
	}
	return QString();
}

// ---- Wayland ---------------------------------------------------------------------------------------------------------------------

namespace {

int waylandPretended = -1;
/** Where Qt looks for the token when a window asks for the front. */
const char tokenVariable[] = "XDG_ACTIVATION_TOKEN";

}

bool onWayland() {
	return waylandPretended >= 0 ? waylandPretended != 0 : QGuiApplication::platformName().startsWith(QStringLiteral("wayland"));
}

void pretendWayland(int state) {
	waylandPretended = state;
}

void setActivationToken(const QString& token) {
	if(!token.isEmpty() && onWayland()) {
		qputenv(tokenVariable, token.toUtf8());
	}
}

bool hasActivationToken() {
	return !qEnvironmentVariableIsEmpty(tokenVariable);
}

void forgetActivationToken() {
	qunsetenv(tokenVariable);
}

QString minimizeNote() {
	return onWayland() ? tr("A Wayland desktop may not tell NoxDC++ that its window was minimized. This option does nothing then.") : QString();
}

} // namespace nox::desktop
