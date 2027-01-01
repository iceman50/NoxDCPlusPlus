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
#include "ProfileImportUi.h"

#include "Convert.h"

#include <QCoreApplication>
#include <QMessageBox>

#include <dcpp/settings/ProfileImport.h>

namespace nox {

using dcpp::ProfileImport;

namespace {

QString say(const char* text) {
	return QCoreApplication::translate("ProfileImport", text);
}

QString listOf(const dcpp::StringList& names) {
	QString text;
	for(const auto& name: names) {
		text += QLatin1Char('\n') + qs(name);
	}
	return text;
}

}

ImportPrompts ImportPrompts::boxes() {
	ImportPrompts prompts;
	prompts.tell = [](const QString& text, bool warning) {
		QMessageBox box(warning ? QMessageBox::Warning : QMessageBox::Information, QStringLiteral("NoxDC++"), text, QMessageBox::Ok);
		box.exec();
	};
	prompts.ask = [](const QString& text, bool withCancel, bool defaultNo) {
		QMessageBox box(QMessageBox::Question, QStringLiteral("NoxDC++"), text,
			QMessageBox::Yes | QMessageBox::No | (withCancel ? QMessageBox::Cancel : QMessageBox::NoButton));
		box.setDefaultButton(defaultNo ? QMessageBox::No : QMessageBox::Yes);
		switch(box.exec()) {
		case QMessageBox::Yes: return Yes;
		case QMessageBox::No: return No;
		default: return Cancel;
		}
	};
	prompts.retry = [](const QString& text) {
		QMessageBox box(QMessageBox::Warning, QStringLiteral("NoxDC++"), text, QMessageBox::Retry | QMessageBox::Cancel);
		return box.exec() == QMessageBox::Retry;
	};
	return prompts;
}

bool importProfile(const ImportRequest& request, const QString& configText, const QString& localText, const QString& programText,
	const ImportPrompts& prompts)
{
	const auto config = ss(configText);
	const auto local = ss(localText);
	const auto program = ss(programText);
	const bool requested = request.requested;
	const bool hasSettings = ProfileImport::hasSettings(config);
	if(!requested && hasSettings) {
		return true;
	}

	// Settings of DC++ right here (this program was unpacked over a portable DC++) go before those in the profile of the
	// user. The program folder is also the settings folder in the portable layout, but not with a packaged install.
	auto source = ProfileImport::describe(requested ? ss(request.folder) : config);
	if(!requested && source.empty()) {
		source = ProfileImport::describe(program);
	}
	if(!requested && source.empty()) {
		source = ProfileImport::findDefault();
	}
	if(source.empty()) {
		if(requested) {
			prompts.tell(say("There are no DC++ settings in \"%1\". Give the folder that holds DCPlusPlus.xml.").arg(request.folder), true);
		}
		return true;
	}

	// DC++ in the folder of this program: both work on the same favorite hubs, queue and hashes.
	const bool shared = ProfileImport::sameFolder(source.config, config);
	if(shared) {
		while(ProfileImport::isRunning(source)) {
			if(!prompts.retry(say("DC++ is running from the folder of NoxDC++. Close it and choose Retry, or choose Cancel to close NoxDC++."))) {
				return false;
			}
		}
	}

	ProfileImport::Options options;
	// Themes and packages in the program folder are found there; a copy in the settings folder would double them.
	options.packages = !ProfileImport::sameFolder(source.config, program);
	if(!requested && shared) {
		const auto answer = prompts.ask(say("The folder of NoxDC++ holds the settings of DC++:\n%1\n\nUse them in NoxDC++?\n\n"
			"Yes: DCPlusPlus.xml is copied to NoxDCPlusPlus.xml, and stays as it is.\n"
			"No: NoxDC++ starts with new settings.\n"
			"Cancel: NoxDC++ closes and nothing is changed.\n\n"
			"With Yes or No, NoxDC++ takes over the other files here (favorite hubs, download queue, certificate, file hashes) "
			"and changes them. To leave those of DC++ alone, choose Cancel, unpack NoxDC++ into a folder of its own and start "
			"it there with --import.").arg(qs(source.config)), true, false);
		if(answer != ImportPrompts::Yes) {
			return answer == ImportPrompts::No;
		}
	} else if(!requested) {
		if(prompts.ask(say("The settings of DC++ are in %1.\n\nCopy them to NoxDC++? Settings, favorite hubs, "
			"the download queue, your certificate and the hashes of your files are copied. Nothing in the folder of DC++ "
			"is changed.\n\nDon't use DC++ and NoxDC++ on the same hub at the same time: they are the same user there.")
			.arg(qs(source.config)), false, false) != ImportPrompts::Yes)
		{
			return true;
		}
	} else if(hasSettings) {
		if(!request.replace && prompts.ask(say("NoxDC++ already has settings in %1.\n\nReplace them with those of DC++ from %2? "
			"Each file that is replaced is kept with .bak added to its name.").arg(qs(config), qs(source.config)), false, true) != ImportPrompts::Yes)
		{
			return true;
		}
		options.overwrite = true;
	}

	while(ProfileImport::isRunning(source)) {
		if(!prompts.retry(say("DC++ is running. Close it and choose Retry to copy everything.\n\nCancel goes on without "
			"the hashes of your files, which means that your share is hashed again.")))
		{
			break;
		}
	}

	const auto result = ProfileImport::import(source, config, local, options);
	if(!result.failed.empty()) {
		prompts.tell(say("These could not be copied:") + listOf(result.failed), true);
	} else if(requested) {
		prompts.tell(say("Copied from %1:").arg(qs(source.config)) + listOf(result.copied), false);
	}
	// Without its settings, a program in the folder of DC++ would go on to change DC++'s other files for nothing.
	return result.settings || !shared;
}

}
