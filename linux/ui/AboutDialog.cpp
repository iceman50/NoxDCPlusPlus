/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "AboutDialog.h"

#include "Core.h"
#include "Convert.h"
#include "settings/Icons.h"
#include "theme/Appearance.h"
#include "theme/IconPacks.h"

#include <atomic>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>

#include <unistd.h>

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QStyle>
#include <QSysInfo>
#include <QTimer>
#include <QVBoxLayout>

#include <bzlib.h>
#include <maxminddb.h>
#include <miniupnpc/miniupnpc.h>
#include <openssl/crypto.h>
#include <openssl/opensslv.h>
#include <zlib.h>
#include <zstd.h>
#ifdef DCPP_HAVE_ICU
#include <unicode/uvernum.h>
#endif

#include <dcpp/core/io/db/SQLiteDB.h>
#include <dcpp/core/version.h>
#include <dcpp/hash/value/MerkleTree.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace {

const char* const Project = "https://github.com/iceman50/NoxDCPlusPlus";

/** The TTH of the program file, made on a thread of its own when the program starts. */
class ProgramHash {
public:
	static ProgramHash& instance() {
		static ProgramHash value;
		return value;
	}

	void start() {
		std::lock_guard<std::mutex> lock(mutex);
		if(started) {
			return;
		}
		started = true;
		const auto path = QCoreApplication::applicationFilePath().toStdString();
		worker = std::thread([this, path] {
			std::string root;
			try {
				std::ifstream file(path, std::ios::binary | std::ios::ate);
				const auto size = static_cast<int64_t>(file.tellg());
				if(file && size >= 0) {
					file.seekg(0);
					dcpp::TigerTree tree(dcpp::TigerTree::calcBlockSize(size, 1));
					std::vector<char> buffer(1 << 20);
					while(file.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || file.gcount() > 0) {
						tree.update(buffer.data(), static_cast<size_t>(file.gcount()));
					}
					tree.finalize();
					root = tree.getRoot().toBase32();
				}
			} catch(...) {
			}
			std::lock_guard<std::mutex> lock(mutex);
			result = QString::fromStdString(root);
		});
	}

	QString value() {
		std::lock_guard<std::mutex> lock(mutex);
		return result;
	}

	~ProgramHash() {
		if(worker.joinable()) {
			worker.join();
		}
	}

private:
	std::mutex mutex;
	std::thread worker;
	bool started = false;
	QString result;
};

void addLine(QString& info, const QString& name, const QString& value) {
	info += name + QStringLiteral(": ") + value + QLatin1Char('\n');
}

void addLine(QString& info, const char* name, const std::string& value) {
	addLine(info, QString::fromLatin1(name), qs(value));
}

QString fileText(const QString& path) {
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

/** A value of /proc/self/status or /proc/meminfo in kB, as bytes; -1 when it is not there. */
qint64 kilobytesOf(const QString& text, const QString& key) {
	const auto match = QRegularExpression(QLatin1Char('^') + key + QStringLiteral(":\\s+(\\d+)\\s*kB"), QRegularExpression::MultilineOption).match(text);
	return match.hasMatch() ? match.captured(1).toLongLong() * 1024 : -1;
}

QString bytesText(qint64 bytes) {
	return bytes < 0 ? QStringLiteral("Unavailable") : qs(dcpp::Util::formatBytes(bytes));
}

QString openSslVersion() {
	const std::string runtime = OpenSSL_version(OPENSSL_VERSION);
	if(runtime == OPENSSL_VERSION_TEXT) {
		return qs(runtime);
	}
	return qs(runtime) + QStringLiteral(" (headers: " OPENSSL_VERSION_TEXT ")");
}

void addProcessInfo(QString& info) {
	addLine(info, QStringLiteral("Process ID"), QString::number(::getpid()));
	addLine(info, QStringLiteral("Executable"), QCoreApplication::applicationFilePath());

	// /proc/self/stat: what follows the name of the program (in parentheses) starts at the third field.
	const auto stat = fileText(QStringLiteral("/proc/self/stat"));
	const auto fields = stat.mid(stat.lastIndexOf(QLatin1Char(')')) + 2).split(QLatin1Char(' '));
	const double ticks = static_cast<double>(::sysconf(_SC_CLK_TCK));
	QString uptime = QStringLiteral("Unavailable"), cpu = QStringLiteral("Unavailable");
	if(fields.size() > 19 && ticks > 0) {
		const auto system = fileText(QStringLiteral("/proc/uptime")).split(QLatin1Char(' ')).value(0).toDouble();
		const double started = fields[19].toDouble() / ticks;
		if(system >= started) {
			uptime = qs(dcpp::Util::formatSeconds(static_cast<int64_t>(system - started)));
		}
		cpu = QStringLiteral("%1 kernel, %2 user (h:mm:ss)")
			.arg(qs(dcpp::Util::formatSeconds(static_cast<int64_t>(fields[12].toDouble() / ticks))))
			.arg(qs(dcpp::Util::formatSeconds(static_cast<int64_t>(fields[11].toDouble() / ticks))));
	}
	addLine(info, QStringLiteral("Uptime (h:mm:ss)"), uptime);
	addLine(info, QStringLiteral("CPU time"), cpu);

	const auto status = fileText(QStringLiteral("/proc/self/status"));
	const auto threads = QRegularExpression(QStringLiteral("^Threads:\\s+(\\d+)"), QRegularExpression::MultilineOption).match(status);
	addLine(info, QStringLiteral("Threads"), threads.hasMatch() ? threads.captured(1) : QStringLiteral("Unavailable"));
	const auto handles = QDir(QStringLiteral("/proc/self/fd")).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).size();
	addLine(info, QStringLiteral("Open files and sockets"), handles > 0 ? QString::number(handles) : QStringLiteral("Unavailable"));
	addLine(info, QStringLiteral("Resident memory (VmRSS)"), bytesText(kilobytesOf(status, QStringLiteral("VmRSS"))));
	addLine(info, QStringLiteral("Peak resident memory (VmHWM)"), bytesText(kilobytesOf(status, QStringLiteral("VmHWM"))));
	addLine(info, QStringLiteral("Virtual memory (VmSize)"), bytesText(kilobytesOf(status, QStringLiteral("VmSize"))));
	addLine(info, QStringLiteral("Data segment (VmData)"), bytesText(kilobytesOf(status, QStringLiteral("VmData"))));
}

void addAppearanceInfo(QString& info) {
	auto* settings = dcpp::SettingsManager::getInstance();
	const int mode = settings->get(dcpp::SettingsManager::THEME_MODE);
	addLine(info, QStringLiteral("Theme mode"), mode == dcpp::SettingsManager::THEME_SYSTEM ? QStringLiteral("System") :
		mode == dcpp::SettingsManager::THEME_DARK ? QStringLiteral("Dark") : QStringLiteral("Light"));
	addLine(info, QStringLiteral("Effective appearance"), Appearance::instance().isDark() ? QStringLiteral("Dark") : QStringLiteral("Light"));
	addLine(info, QStringLiteral("Qt style"), QApplication::style() ? QApplication::style()->objectName() : QString());
	const auto configured = qs(settings->get(dcpp::SettingsManager::ICON_PACK));
	addLine(info, QStringLiteral("Configured icon pack"), configured.isEmpty() ? QStringLiteral("Automatic") :
		configured == QLatin1String(IconPacks::embedded()) ? QStringLiteral("Embedded resources") : configured);
	const auto path = IconPacks::resolvePackage(configured);
	IconPacks::Package package;
	if(path.isEmpty() || !IconPacks::inspect(path, package)) {
		addLine(info, QStringLiteral("Active icon pack"), QStringLiteral("Embedded resources"));
	} else {
		addLine(info, QStringLiteral("Active icon pack"), package.name);
		addLine(info, QStringLiteral("Icon pack version"), package.version);
		addLine(info, QStringLiteral("Icon pack path"), package.path);
		addLine(info, QStringLiteral("Icons declared in pack"), QString::number(package.iconCount));
	}
}

} // namespace

void AboutDialog::startHashingProgram() {
	ProgramHash::instance().start();
}

QString AboutDialog::programHash() {
	return ProgramHash::instance().value();
}

QString AboutDialog::runtimeInformation() {
	QString info;
	info += QStringLiteral("Application\n");
	addLine(info, QStringLiteral("Full name"), QStringLiteral(FULL_APPNAME));
	addLine(info, QStringLiteral("Core identity"), QStringLiteral(APPNAME));
	addLine(info, "Version", dcpp::versionString);
	addLine(info, "Git commit", dcpp::revisionString);
#ifdef NDEBUG
	addLine(info, QStringLiteral("Build type"), QStringLiteral("Release"));
#else
	addLine(info, QStringLiteral("Build type"), QStringLiteral("Debug"));
#endif
	addLine(info, QStringLiteral("Build architecture"), QSysInfo::buildCpuArchitecture());
	info += QLatin1Char('\n');

	info += QStringLiteral("System\n");
	addLine(info, QStringLiteral("Linux"), QSysInfo::prettyProductName() + QStringLiteral(" (kernel ") + QSysInfo::kernelVersion() + QLatin1Char(')'));
	addLine(info, QStringLiteral("Native architecture"), QSysInfo::currentCpuArchitecture());
	const auto memory = fileText(QStringLiteral("/proc/meminfo"));
	const auto total = kilobytesOf(memory, QStringLiteral("MemTotal")), available = kilobytesOf(memory, QStringLiteral("MemAvailable"));
	addLine(info, QStringLiteral("Physical memory"), total < 0 ? QStringLiteral("Unknown") : QStringLiteral("%1 total, %2 available").arg(bytesText(total), bytesText(available)));
	addLine(info, QStringLiteral("Display platform"), QGuiApplication::platformName());
	info += QLatin1Char('\n');

	info += QStringLiteral("Process (snapshot; use Refresh to update)\n");
	addProcessInfo(info);
	info += QStringLiteral("\nAppearance and icons\n");
	addAppearanceInfo(info);
	info += QLatin1Char('\n');

	info += QStringLiteral("Toolchain\n");
#ifdef __GNUC__
	addLine(info, QStringLiteral("Compiler"), QStringLiteral("GCC ") + QString::fromLatin1(__VERSION__));
#else
	addLine(info, QStringLiteral("Compiler"), QStringLiteral("Unknown"));
#endif
	addLine(info, QStringLiteral("C++ standard"), QString::number(static_cast<long long>(__cplusplus)));
	info += QLatin1Char('\n');

	info += QStringLiteral("Libraries\n");
	addLine(info, QStringLiteral("OpenSSL"), openSslVersion());
	addLine(info, "SQLite", dcpp::SQLiteDB::getLibraryVersion());
	addLine(info, QStringLiteral("Zstandard (zstd)"), QString::fromLatin1(ZSTD_versionString()) + QStringLiteral(" (headers: " ZSTD_VERSION_STRING "; bundled, static)"));
	addLine(info, QStringLiteral("zlib"), QString::fromLatin1(zlibVersion()) + QStringLiteral(" (headers: " ZLIB_VERSION ")"));
	addLine(info, QStringLiteral("bzip2"), QString::fromLatin1(BZ2_bzlibVersion()));
	addLine(info, QStringLiteral("MiniUPnPc"), QStringLiteral(MINIUPNPC_VERSION " (API %1)").arg(MINIUPNPC_API_VERSION));
	addLine(info, QStringLiteral("libnatpmp"), QStringLiteral("Bundled"));
	const auto geo = MMDB_lib_version();
	addLine(info, QStringLiteral("libmaxminddb"), geo && *geo ? QString::fromLatin1(geo) : QStringLiteral("Bundled"));
	const auto qtRuntime = QString::fromLatin1(qVersion());
	addLine(info, QStringLiteral("Qt"), qtRuntime == QLatin1String(QT_VERSION_STR) ? qtRuntime : qtRuntime + QStringLiteral(" (headers: " QT_VERSION_STR ")"));
#ifdef DCPP_HAVE_ICU
	addLine(info, QStringLiteral("ICU"), QStringLiteral(U_ICU_VERSION));
#else
	addLine(info, QStringLiteral("ICU"), QStringLiteral("Not used"));
#endif
	return info;
}

AboutDialog::AboutDialog(QWidget* parent) :
	QDialog(parent),
	caption(new QLabel(this)),
	link(new QLabel(this)),
	tth(new QLineEdit(this)),
	info(new QPlainTextEdit(this)),
	refresh(new QPushButton(tr("Refresh"), this)),
	copy(new QPushButton(tr("Copy information"), this)),
	ok(new QPushButton(tr("OK"), this)),
	uploaded(new QLabel(this)),
	ratio(new QLabel(this)),
	hashTimer(new QTimer(this)),
	urlOpener([](const QUrl& url) { QDesktopServices::openUrl(url); })
{
	setWindowTitle(tr("About NoxDC++"));
	setWindowIcon(resIcon("DCPlusPlus"));
	resize(520, 680);

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(9, 9, 9, 9);

	auto* top = new QGroupBox(this);
	top->setAlignment(Qt::AlignHCenter);
	auto* topLayout = new QVBoxLayout(top);
	auto* icon = new QLabel(top);
	icon->setPixmap(resIcon("DCPlusPlus").pixmap(48, 48));
	icon->setAlignment(Qt::AlignCenter);
	topLayout->addWidget(icon);
	caption->setAlignment(Qt::AlignCenter);
	caption->setText(QStringLiteral(FULL_APPNAME) + QStringLiteral(" v") + qs(dcpp::versionString + " " + dcpp::revisionString) +
		QStringLiteral("\n(c) Copyright 2026 iceman50\n") + tr("Based on DC++"));
	topLayout->addWidget(caption);
	link->setAlignment(Qt::AlignCenter);
	link->setTextFormat(Qt::RichText);
	link->setText(QStringLiteral("<a href=\"%1\">%1</a>").arg(QLatin1String(Project)));
	link->setTextInteractionFlags(Qt::TextBrowserInteraction);
	connect(link, &QLabel::linkActivated, this, [this](const QString& address) { urlOpener(QUrl(address)); });
	topLayout->addWidget(link);
	auto* hash = new QGroupBox(tr("TTH"), top);
	hash->setAlignment(Qt::AlignHCenter);
	auto* hashLayout = new QVBoxLayout(hash);
	tth->setReadOnly(true);
	tth->setFrame(false);
	hashLayout->addWidget(tth);
	topLayout->addWidget(hash);
	layout->addWidget(top);

	auto* runtime = new QGroupBox(tr("Build and Runtime Information"), this);
	runtime->setAlignment(Qt::AlignHCenter);
	auto* runtimeLayout = new QVBoxLayout(runtime);
	info->setReadOnly(true);
	info->setLineWrapMode(QPlainTextEdit::NoWrap);
	runtimeLayout->addWidget(info);
	layout->addWidget(runtime, 1);

	auto* actions = new QHBoxLayout;
	actions->addWidget(refresh, 1);
	actions->addWidget(copy, 1);
	layout->addLayout(actions);
	connect(refresh, &QPushButton::clicked, this, [this] { info->setPlainText(runtimeInformation()); });
	connect(copy, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(info->toPlainText()); });

	auto* totals = new QGroupBox(tr("Totals"), this);
	totals->setAlignment(Qt::AlignHCenter);
	auto* totalsLayout = new QVBoxLayout(totals);
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto up = settings->get(dcpp::SettingsManager::TOTAL_UPLOAD), down = settings->get(dcpp::SettingsManager::TOTAL_DOWNLOAD);
	uploaded->setAlignment(Qt::AlignCenter);
	uploaded->setText(tr("Upload: %1, Download: %2").arg(qs(dcpp::Util::formatBytes(up)), qs(dcpp::Util::formatBytes(down))));
	ratio->setAlignment(Qt::AlignCenter);
	ratio->setText(down > 0 ? tr("Ratio (up/down): %1").arg(static_cast<double>(up) / static_cast<double>(down), 0, 'f', 2) : tr("No transfers yet"));
	totalsLayout->addWidget(uploaded);
	totalsLayout->addWidget(ratio);
	layout->addWidget(totals);

	auto* buttons = new QHBoxLayout;
	buttons->addStretch(1);
	ok->setDefault(true);
	buttons->addWidget(ok);
	layout->addLayout(buttons);
	connect(ok, &QPushButton::clicked, this, &QDialog::accept);

	info->setPlainText(runtimeInformation());
	showHash();
	if(programHash().isEmpty()) {
		// The program file is still being read: the field fills when that is done.
		connect(hashTimer, &QTimer::timeout, this, [this] { showHash(); });
		hashTimer->start(250);
	}
}

AboutDialog::~AboutDialog() = default;

void AboutDialog::showHash() {
	const auto value = programHash();
	tth->setText(value.isEmpty() ? tr("Calculating...") : value);
	if(!value.isEmpty()) {
		hashTimer->stop();
	}
}

QString AboutDialog::infoText() const {
	return info->toPlainText();
}

QString AboutDialog::tthText() const {
	return tth->text();
}

QStringList AboutDialog::totalsTexts() const {
	return { uploaded->text(), ratio->text() };
}

} // namespace nox
