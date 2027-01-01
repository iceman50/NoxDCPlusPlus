/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "Language.h"

#include "Convert.h"
#include "Paths.h"
#include "theme/DataFolder.h"
#include "ProfileLanguage.h"

#include <algorithm>
#include <clocale>
#include <cstring>
#include <memory>

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QLibraryInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>
#include <QTranslator>
#include <QtEndian>

#ifdef _WIN32
// What gettext goes by on Windows when nothing in the environment names a language: the languages the user has in the settings of
// Windows, and the one of the region (intl/).
extern "C" {
const char* _libintl_language_preferences_default(void);
const char* _nl_locale_name_default(void);
}
#endif

namespace nox {

namespace {

/** A text of the older Windows program as the windows here have it: the place for a value is %1 instead of %1%, and a line ends with \n. */
QByteArray asHere(const QByteArray& text) {
	QByteArray result;
	result.reserve(text.size());
	for(qsizetype i = 0; i < text.size(); ++i) {
		if(text[i] == '\r') {
			continue;
		}
		result += text[i];
		if(text[i] != '%') {
			continue;
		}
		auto end = i + 1;
		while(end < text.size() && text[end] >= '0' && text[end] <= '9') {
			++end;
		}
		if(end > i + 1 && end < text.size() && text[end] == '%') {
			result += text.mid(i + 1, end - i - 1);
			i = end;
		}
	}
	return result;
}

/** Without the mark of the key that chooses it ("&File", and "(&F)" at the end in Chinese, Japanese and Korean). */
QString withoutMark(QString text) {
	static const QRegularExpression atTheEnd(QStringLiteral("\\s*\\(&[^&]\\)"));
	text.remove(atTheEnd);
	for(qsizetype i = 0; i < text.size(); ++i) {
		// (Two of them are one that is shown.)
		if(text[i] == QLatin1Char('&') && i + 1 < text.size() && text[i + 1] != QLatin1Char('&')) {
			text.remove(i, 1);
		} else if(text[i] == QLatin1Char('&')) {
			++i;
		}
	}
	return text;
}

/** The words of a text and what stands around them, which the programs do not always have alike ("Settings" and "Settings...", or
"Shared" with a value put behind it there and "Shared: %1" here). */
struct Parts {
	explicit Parts(const QString& text) {
		static const QRegularExpression around(QStringLiteral("^((?:%1)?\\s*)(.*?)(\\s*(?:\\.\\.\\.|[.:\\x{2026}\\x{3002}\\x{FF1A}])?\\s*(?:%1)?\\s*)$"),
			QRegularExpression::DotMatchesEverythingOption | QRegularExpression::UseUnicodePropertiesOption);
		const auto found = around.match(text);
		before = found.captured(1);
		words = found.captured(2);
		after = found.captured(3);
	}

	/** With a value among the words, nothing can be said of the ones around them. */
	bool usable() const { return !words.isEmpty() && !words.contains(QLatin1Char('%')); }

	QString before, words, after;
};

/** The translations of the older Windows program, for the texts of these windows. */
class Catalog : public QTranslator {
public:
	using QTranslator::QTranslator;

	/** Reads a catalog of gettext (a .mo file; the format is in its manual). */
	bool read(const QString& path) {
		QFile file(path);
		if(!file.open(QIODevice::ReadOnly)) {
			return false;
		}
		const auto data = file.readAll();
		const auto number = [&data](qint64 at) {
			return at >= 0 && at + 4 <= data.size() ? qFromLittleEndian<quint32>(data.constData() + at) : 0u;
		};
		if(number(0) != 0x950412de) {
			return false;
		}
		const auto text = [&data, &number](qint64 table, qint64 index) {
			const qint64 length = number(table + index * 8), at = number(table + index * 8 + 4);
			return at + length <= data.size() ? data.mid(at, length) : QByteArray();
		};
		const auto count = std::min<qint64>(number(8), data.size() / 16);
		for(qint64 i = 0; i < count; ++i) {
			const auto source = text(number(12), i);
			const auto translation = text(number(16), i);
			if(source.isEmpty() || translation.isEmpty()) {
				continue;   // (the first one is the head of the catalog)
			}
			// A text on a number of things has one for a single thing and one for several, and a translation has as many as the
			// language needs, of which the last one is for many.
			const auto sources = source.split('\0'), translations = translation.split('\0');
			add(sources.front(), translations.front());
			if(sources.size() > 1) {
				add(sources.back(), translations.back());
			}
		}
		return !texts.isEmpty();
	}

	/** Which way the language is written, for when Qt has no translation of its own that says it. */
	void setDirection(Qt::LayoutDirection value) { direction = value; }

	bool isEmpty() const override { return texts.isEmpty(); }

	QString translate(const char*, const char* source, const char* = nullptr, int = -1) const override {
		if(!source || !*source) {
			return QString();
		}
		if(std::strcmp(source, "QT_LAYOUT_DIRECTION") == 0) {
			return direction == Qt::RightToLeft ? QStringLiteral("RTL") : QStringLiteral("LTR");
		}
		const auto text = QByteArray::fromRawData(source, static_cast<qsizetype>(qstrlen(source)));
		const auto found = texts.constFind(text);
		if(found != texts.cend()) {
			return *found;
		}
		const auto plain = withoutMark(QString::fromUtf8(text));
		if(const auto same = unmarked.constFind(plain); same != unmarked.cend()) {
			return *same;
		}
		const Parts parts(plain);
		const auto other = words.constFind(parts.words);
		return parts.usable() && other != words.cend() ? parts.before + *other + parts.after : QString();
	}

private:
	void add(const QByteArray& windowsText, const QByteArray& windowsTranslation) {
		const auto source = asHere(windowsText);
		const auto translation = QString::fromUtf8(asHere(windowsTranslation));
		texts.insert(source, translation);
		// The keys of a menu item are a part of its text in Windows, after a tab; here they are given to the item.
		const auto tab = source.indexOf('\t');
		const auto shorter = translation.section(QLatin1Char('\t'), 0, 0);
		if(tab > 0 && !texts.contains(source.left(tab))) {
			texts.insert(source.left(tab), shorter);
		}
		const auto plain = withoutMark(QString::fromUtf8(tab > 0 ? source.left(tab) : source));
		if(!unmarked.contains(plain)) {
			unmarked.insert(plain, withoutMark(shorter));
		}
		const Parts from(plain), to(withoutMark(shorter));
		if(from.usable() && to.usable() && !words.contains(from.words)) {
			words.insert(from.words, to.words);
		}
	}

	QHash<QByteArray, QString> texts;
	/** Without the marks of the keys, for a text that has another one here, or none. */
	QHash<QString, QString> unmarked;
	/** Only the words, for a text that has something else around them here. */
	QHash<QString, QString> words;
	Qt::LayoutDirection direction = Qt::LeftToRight;
};

QString current;

/** The names of the languages to look for, the best one first. The language of the desktop is found as gettext does it, so that the
windows and the messages of the core have the same. */
QStringList wantedLanguages(const std::string& chosen) {
	if(!chosen.empty()) {
		return { qs(chosen) };
	}
#ifdef _WIN32
	QString locale;
	for(const char* variable: { "LC_ALL", "LC_MESSAGES", "LANG" }) {
		if(locale.isEmpty()) {
			locale = qEnvironmentVariable(variable);
		}
	}
	const bool named = !locale.isEmpty();
	if(!named) {
		locale = QString::fromLatin1(::_nl_locale_name_default());
	}
#else
	const auto locale = QString::fromLocal8Bit(std::setlocale(LC_MESSAGES, nullptr));
#endif
	if(locale.isEmpty() || locale == QLatin1String("C") || locale == QLatin1String("POSIX") || locale.startsWith(QLatin1String("C."))) {
		return {};
	}
	const auto listed = qEnvironmentVariable("LANGUAGE").split(QLatin1Char(':'), Qt::SkipEmptyParts);
#ifdef _WIN32
	if(const char* const preferred = listed.isEmpty() && !named ? ::_libintl_language_preferences_default() : nullptr) {
		return QString::fromLatin1(preferred).split(QLatin1Char(':'), Qt::SkipEmptyParts);
	}
#endif
	return listed.isEmpty() ? QStringList(locale) : listed;
}

/** Where the translations of Qt itself are: in the program on Windows, which has none but its own files. */
QString qtTranslations() {
#ifdef _WIN32
	return QStringLiteral(":/qt-translations");
#else
	return QLibraryInfo::path(QLibraryInfo::TranslationsPath);
#endif
}

}

std::string languageFolder() {
	const auto data = dataFolder();
	return data.empty() ? data : ss(systemFolder(qs(data + "locale")));
}

QString currentLanguage() {
	return current;
}

void useLanguage(const QString& profileFolder) {
	static Catalog* windows = nullptr;
	static QTranslator* qt = nullptr;
	for(auto* old: { static_cast<QTranslator*>(windows), qt }) {
		if(old) {
			QCoreApplication::removeTranslator(old);
			delete old;
		}
	}
	windows = nullptr;
	qt = nullptr;
	current.clear();

	const auto chosen = languageOfProfile(ss(systemFolder(profileFolder)));
	setMessageLanguage(chosen);

	for(const auto& wanted: wantedLanguages(chosen)) {
		// "de_DE.UTF-8@euro" is looked for as "de_DE" and as "de".
		const auto country = wanted.section(QLatin1Char('.'), 0, 0).section(QLatin1Char('@'), 0, 0);
		for(const auto& name: QStringList { country, country.section(QLatin1Char('_'), 0, 0) }) {
			if(name == QLatin1String("en") || name == QLatin1String("en_US") || name == QLatin1String("C") || name == QLatin1String("POSIX")) {
				return;   // the texts are in English
			}
			auto catalog = std::make_unique<Catalog>(QCoreApplication::instance());
			if(name.contains(QLatin1Char('/')) || !catalog->read(qs(languageFolder()) + name + QStringLiteral("/LC_MESSAGES/dcpp-win32.mo"))) {
				continue;
			}
			current = name;
			catalog->setDirection(QLocale(name).textDirection());
			windows = catalog.release();
			QCoreApplication::installTranslator(windows);
			// The texts of Qt itself (the buttons and the dialogs for files), when its translations are installed. Asked first.
			auto own = std::make_unique<QTranslator>(QCoreApplication::instance());
			if(own->load(QStringLiteral("qtbase_") + name, qtTranslations())) {
				qt = own.release();
				QCoreApplication::installTranslator(qt);
			}
			return;
		}
	}
}

}
