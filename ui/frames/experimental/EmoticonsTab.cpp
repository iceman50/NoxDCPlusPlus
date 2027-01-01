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
#include "EmoticonsTab.h"

#include "ChatView.h"
#include "Convert.h"
#include "EmoticonPackDialog.h"
#include "FileDialogs.h"
#include "LiveSettings.h"
#include "settings/SettingsPage.h"
#include "theme/EmoticonImages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>

#include <algorithm>

#include <dcpp/core/io/File.h>
#include <dcpp/message/EmoticonManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::EmoticonManager;
using dcpp::Exception;
using dcpp::SettingsManager;

namespace {

const char* const emoticonsHelp = "IDH_SETTINGS_EXPERIMENTAL_EMOTICONS";
const char* const emojiHelp = "IDH_SETTINGS_EXPERIMENTAL_EMOJI_SIZE";
constexpr int bytesPerKiB = 1024;
/** The largest count of KiB a setting kept in bytes can hold. */
constexpr int maxKiB = static_cast<int>((static_cast<long long>(0x7fffffff) + bytesPerKiB - 1) / bytesPerKiB);
/** The most emoticons the preview lists. */
constexpr size_t maxPreviewItems = 128;

/** Bind a drop-down of numbers to an int setting, `fallback` being the entry to show for any other value. */
void addNumberCombo(LiveSettings& live, QComboBox* box, int setting, const QList<int>& values, int fallback) {
	live.addCombo(box, setting, [box, setting, values, fallback] {
		const int stored = SettingsManager::getInstance()->get(static_cast<SettingsManager::IntSetting>(setting));
		const int found = values.indexOf(stored);
		box->setCurrentIndex(found < 0 ? fallback : found);
	}, [box, setting, values, fallback] {
		const int index = box->currentIndex();
		const int value = values.at(index >= 0 && index < values.size() ? index : fallback);
		auto* settings = SettingsManager::getInstance();
		if(value == settings->get(static_cast<SettingsManager::IntSetting>(setting))) {
			return false;
		}
		settings->set(static_cast<SettingsManager::IntSetting>(setting), value);
		return true;
	});
}

}

const QList<int>& EmoticonsTab::displaySizes() {
	static const QList<int> sizes { 20, 24, 28, 32 };
	return sizes;
}

const QList<int>& EmoticonsTab::bitDepths() {
	static const QList<int> depths { 16, 24, 32 };
	return depths;
}

EmoticonsTab::EmoticonsTab(LiveSettings& live, QWidget* parent) : ExperimentalTab(tr("Emoticons"), live, parent) {
}

EmoticonsTab::~EmoticonsTab() = default;

void EmoticonsTab::build() {
	{
		auto* group = addGroup(Left, tr("Emoticons"), emoticonsHelp);
		auto* grid = groupGrid(group);
		enable = addCheck(group, tr("Enable emoticons in chat"), SettingsManager::ENABLE_EMOTICONS, emoticonsHelp);

		auto* row = new QHBoxLayout;
		packages = new QComboBox(group);
		packages->setAccessibleName(tr("Emoticon package"));
		packages->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		packages->setMinimumContentsLength(16);
		setHelp(packages, emoticonsHelp);
		row->addWidget(packages, 1);
		auto* browseButton = new QPushButton(tr("Browse..."), group);
		auto* buildButton = new QPushButton(tr("Build..."), group);
		auto* importButton = new QPushButton(tr("Import XML..."), group);
		for(auto* button: { browseButton, buildButton, importButton }) {
			setHelp(button, emoticonsHelp);
			row->addWidget(button);
		}
		grid->addLayout(row, nextRow(group), 0, 1, 4);
		connect(packages, QOverload<int>::of(&QComboBox::activated), this, [this](int) { handlePackageSelection(); });
		connect(browseButton, &QPushButton::clicked, this, [this] { browse(); });
		connect(buildButton, &QPushButton::clicked, this, [this] { buildPackage(); });
		connect(importButton, &QPushButton::clicked, this, [this] { importXml(); });

		auto* sizeRow = new QHBoxLayout;
		sizeRow->addWidget(new QLabel(tr("Display size"), group));
		sizes = new QComboBox(group);
		sizes->setAccessibleName(tr("Emoticon display size"));
		for(const int size: displaySizes()) {
			sizes->addItem(tr("%1 x %1").arg(size), size);
		}
		setHelp(sizes, emoticonsHelp);
		sizeRow->addWidget(sizes, 1);
		grid->addLayout(sizeRow, nextRow(group), 0, 1, 4);
		addNumberCombo(live, sizes, SettingsManager::EMOTICON_SIZE, displaySizes(), 1);

		auto* depthRow = new QHBoxLayout;
		depthRow->addWidget(new QLabel(tr("Preferred emoticon bit depth"), group));
		depths = new QComboBox(group);
		depths->setAccessibleName(tr("Preferred emoticon bit depth"));
		for(const int depth: bitDepths()) {
			depths->addItem(tr("%1 bpp").arg(depth), depth);
		}
		setHelp(depths, emoticonsHelp);
		depthRow->addWidget(depths, 1);
		grid->addLayout(depthRow, nextRow(group), 0, 1, 4);
		addNumberCombo(live, depths, SettingsManager::EMOTICON_BIT_DEPTH, bitDepths(), 0);

		addNote(group, tr("Choose Custom / edit selected from the package list\nto add, update, or remove emoticons."), emoticonsHelp);
	}

	{
		auto* group = addGroup(Left, tr("Emoji"), emojiHelp);
		emojiSize = addInt(group, tr("Emoji size"), SettingsManager::EMOJI_SIZE, emojiHelp, tr("% of the text"),
			SettingsManager::EMOJI_SIZE_MIN, SettingsManager::EMOJI_SIZE_MAX);
		emojiSize->setSingleStep(10);
		// A chat of its own, which looks like the others and is drawn again with them.
		sample = new ChatView(group);
		sample->setAccessibleName(tr("Emoji preview"));
		sample->setFixedHeight(90);
		setHelp(sample, emojiHelp);
		ChatLine line;
		line.kind = ChatLine::Message;
		line.nick = QStringLiteral("NoxDC++");
		line.text = tr("Preview") + QString::fromUtf8(" \xF0\x9F\x98\x80 \xF0\x9F\x91\x8D \xE2\x9D\xA4\xEF\xB8\x8F \xF0\x9F\x8E\x89");
		sample->add(line);
		groupGrid(group)->addWidget(sample, nextRow(group), 0, 1, 4);
	}

	{
		auto* group = addGroup(Left, tr("Package extraction limits"), "IDH_SETTINGS_EXPERIMENTAL_ARCHIVE_MAX_ENTRIES");
		addInt(group, tr("Maximum package entries"), SettingsManager::ARCHIVE_MAX_ENTRIES, "IDH_SETTINGS_EXPERIMENTAL_ARCHIVE_MAX_ENTRIES",
			tr("entries"), SettingsManager::ARCHIVE_MAX_ENTRIES_MIN, SettingsManager::ARCHIVE_MAX_ENTRIES_MAX);
		addInt(group, tr("Maximum extracted file size"), SettingsManager::ARCHIVE_MAX_FILE_BYTES, "IDH_SETTINGS_EXPERIMENTAL_ARCHIVE_MAX_FILE_BYTES",
			tr("KiB"), SettingsManager::ARCHIVE_MAX_BYTES_MIN / bytesPerKiB, maxKiB, bytesPerKiB);
		addInt(group, tr("Maximum total extracted size"), SettingsManager::ARCHIVE_MAX_TOTAL_BYTES, "IDH_SETTINGS_EXPERIMENTAL_ARCHIVE_MAX_TOTAL_BYTES",
			tr("KiB"), SettingsManager::ARCHIVE_MAX_BYTES_MIN / bytesPerKiB, maxKiB, bytesPerKiB);
	}

	{
		auto* group = addGroup(Right, tr("Loaded emoticons"), emoticonsHelp, true);
		auto* grid = groupGrid(group);
		preview = new QTextEdit(group);
		preview->setReadOnly(true);
		preview->setMinimumHeight(160);
		preview->setAccessibleName(tr("Emoticon package preview"));
		setHelp(preview, emoticonsHelp);
		grid->addWidget(preview, nextRow(group), 0, 1, 4);
		grid->setRowStretch(grid->rowCount() - 1, 1);
		// Filled in once the preview is read; a line high already, so nothing moves then.
		previewStatus = new QLabel(QStringLiteral(" "), group);
		previewStatus->setTextFormat(Qt::PlainText);
		previewStatus->setWordWrap(true);
		setHelp(previewStatus, emoticonsHelp);
		grid->addWidget(previewStatus, nextRow(group), 0, 1, 4);
	}

	// Reading the packages and extracting the preview wait until the tab is on screen.
	QTimer::singleShot(0, this, [this] {
		reloadPackages(qs(SETTING(EMOTICON_PACK)));
		updatePreview();
	});
}

void EmoticonsTab::refresh() {
	if(!packages || packages->count() == 0) {
		// Not listed yet.
		return;
	}
	if(selectedPackagePath().compare(qs(SETTING(EMOTICON_PACK)), Qt::CaseInsensitive) != 0) {
		selectPackage(qs(SETTING(EMOTICON_PACK)));
		updatePreview();
	}
}

QStringList EmoticonsTab::packagePaths() const {
	QStringList result { QString() };
	for(const auto& choice: choices) {
		result << choice.path;
	}
	return result;
}

QString EmoticonsTab::selectedPackagePath() const {
	const int selected = packages ? packages->currentIndex() : 0;
	return selected > 0 && static_cast<size_t>(selected) <= choices.size() ? choices[static_cast<size_t>(selected) - 1].path : QString();
}

void EmoticonsTab::applyPackage() {
	const auto path = selectedPackagePath();
	if(ss(path) != SETTING(EMOTICON_PACK)) {
		SettingsManager::getInstance()->set(SettingsManager::EMOTICON_PACK, ss(path));
		live.notify(SettingsManager::EMOTICON_PACK);
	}
	updatePreview();
}

void EmoticonsTab::selectPackage(const QString& path) {
	changingSelection = true;
	if(path.isEmpty()) {
		packages->setCurrentIndex(0);
		retainedPackagePath.clear();
		changingSelection = false;
		return;
	}
	for(size_t index = 0; index < choices.size(); ++index) {
		if(choices[index].path.compare(path, Qt::CaseInsensitive) == 0) {
			packages->setCurrentIndex(static_cast<int>(index + 1));
			retainedPackagePath = choices[index].path;
			changingSelection = false;
			return;
		}
	}
	if(!QFileInfo::exists(path)) {
		// A package that moved: the one of the same name in the folders.
		for(size_t index = 0; index < choices.size(); ++index) {
			if(QFileInfo(choices[index].path).fileName().compare(QFileInfo(path).fileName(), Qt::CaseInsensitive) == 0) {
				packages->setCurrentIndex(static_cast<int>(index + 1));
				retainedPackagePath = choices[index].path;
				changingSelection = false;
				return;
			}
		}
	}
	try {
		const auto package = EmoticonManager::inspectPackage(ss(path));
		choices.push_back({ qs(package.name) + tr(" (external DCEMO)"), qs(package.path) });
		// before "Custom / edit selected..."
		packages->insertItem(static_cast<int>(choices.size()), choices.back().name);
		packages->setCurrentIndex(static_cast<int>(choices.size()));
		retainedPackagePath = choices.back().path;
	} catch(const Exception& e) {
		QMessageBox::critical(this, tr("Emoticon package"), tr("Unable to load the emoticon package:\n%1").arg(qs(e.getError())));
	}
	changingSelection = false;
}

void EmoticonsTab::reloadPackages(const QString& selectedPath) {
	choices.clear();
	for(const auto& package: EmoticonManager::getPackages()) {
		choices.push_back({ tr("%1 (DCEMO)").arg(qs(package.name)), qs(package.path) });
	}
	changingSelection = true;
	packages->clear();
	packages->addItem(tr("(No package)"));
	for(const auto& choice: choices) {
		packages->addItem(choice.name);
	}
	packages->addItem(tr("Custom / edit selected..."));
	changingSelection = false;
	selectPackage(selectedPath);
	filled = true;
}

void EmoticonsTab::choosePackage(int index) {
	packages->setCurrentIndex(index);
	handlePackageSelection();
}

void EmoticonsTab::handlePackageSelection() {
	if(changingSelection) {
		return;
	}
	if(packages->currentIndex() == static_cast<int>(choices.size() + 1)) {
		editSelectedPackage();
		return;
	}
	retainedPackagePath = selectedPackagePath();
	applyPackage();
}

void EmoticonsTab::runPackageDialog(const QString& initialImport, const QString& defaultExport) {
	EmoticonPackDialog dialog(this, initialImport, defaultExport);
	if(dialog.exec() == QDialog::Accepted) {
		reloadPackages(dialog.exportedPath());
		applyPackage();
	}
}

void EmoticonsTab::editSelectedPackage() {
	// The choice goes back to the package that was selected, whatever the dialog ends with.
	const auto source = retainedPackagePath;
	selectPackage(source);
	const auto fileName = source.isEmpty() ? QStringLiteral("Custom.dcemo") : QFileInfo(source).fileName();
	runPackageDialog(source, qs(EmoticonManager::getDirectory()) + fileName);
}

void EmoticonsTab::browse() {
	const auto current = selectedPackagePath();
	const auto folder = current.isEmpty() ? qs(EmoticonManager::getDirectory()) : QFileInfo(current).absolutePath();
	const auto path = filedialogs::openFile(this, tr("Browse"), folder, tr("NoxDC++ emoticon packages (*.dcemo);;All files (*)"));
	if(!path.isEmpty()) {
		selectPackage(path);
		applyPackage();
	}
}

void EmoticonsTab::buildPackage() {
	runPackageDialog(QString(), qs(EmoticonManager::getDirectory()) + QStringLiteral("Custom.dcemo"));
}

void EmoticonsTab::importXml() {
	const auto source = filedialogs::openFile(this, tr("Import XML"), QString(), tr("XML emoticon packages (*.xml);;All files (*)"));
	if(!source.isEmpty()) {
		runPackageDialog(source, QString());
	}
}

void EmoticonsTab::updatePreview() {
	preview->clear();
	const auto path = selectedPackagePath();
	if(path.isEmpty()) {
		previewStatus->setText(tr("No emoticon package selected."));
		return;
	}
	try {
		const auto package = EmoticonManager::previewPackage(ss(path));
		const auto previewItems = std::min(package.items.size(), maxPreviewItems);
		size_t ruleCount = 0;
		for(const auto& item: package.items) {
			ruleCount += item.rules.size();
		}
		size_t failedImages = 0;
		QTextCursor cursor(preview->document());
		for(size_t index = 0; index < previewItems; ++index) {
			const auto& item = package.items[index];
			QStringList rules;
			for(const auto& rule: item.rules) {
				rules << qs(rule);
			}
			QTextBlockFormat block;
			block.setTabPositions({ QTextOption::Tab(64, QTextOption::LeftTab), QTextOption::Tab(190, QTextOption::LeftTab) });
			if(index > 0) {
				cursor.insertBlock(block);
			} else {
				cursor.setBlockFormat(block);
			}
			const auto image = emoticonFileImage(item.iconPath, 40);
			if(image.isNull()) {
				cursor.insertText(tr("[image unavailable]"));
				++failedImages;
			} else {
				const auto resource = QStringLiteral("nox-emoticon-preview:") + QString::number(index);
				preview->document()->addResource(QTextDocument::ImageResource, QUrl(resource), image);
				QTextImageFormat picture;
				picture.setName(resource);
				picture.setVerticalAlignment(QTextCharFormat::AlignMiddle);
				cursor.insertImage(picture);
			}
			QTextCharFormat plain, bold;
			bold.setFontWeight(QFont::Bold);
			cursor.insertText(QStringLiteral("\t"), plain);
			cursor.insertText(qs(item.name), bold);
			cursor.insertText(QStringLiteral("\t") + rules.join(QStringLiteral("   ")), plain);
		}
		preview->moveCursor(QTextCursor::Start);
		auto status = tr("%1 version %2: %3 emoticons, %4 shortcuts").arg(qs(package.name), qs(package.version))
			.arg(package.items.size()).arg(ruleCount);
		if(previewItems < package.items.size()) {
			status += tr("; showing the first %1").arg(previewItems);
		}
		if(failedImages) {
			status += tr("; %1 images unavailable").arg(failedImages);
		}
		previewStatus->setText(status);
	} catch(const Exception& e) {
		previewStatus->setText(tr("Unable to preview package: ") + qs(e.getError()));
	}
}

}
