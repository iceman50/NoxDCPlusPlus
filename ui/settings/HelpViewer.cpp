/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "HelpViewer.h"

#include "HelpPages.h"
#include "Icons.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QEvent>
#include <QHBoxLayout>
#include <QImage>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <dcpp/core/version.h>

namespace nox {

namespace {

const HelpFile* findFile(const QString& name) {
	const auto wanted = name.toUtf8();
	for(int i = 0; i < helpFileCount; ++i) {
		if(wanted == helpFiles[i].name) {
			return &helpFiles[i];
		}
	}
	return nullptr;
}

QString pageOf(const QString& id) {
	const auto wanted = id.toUtf8();
	for(int i = 0; i < helpTopicCount; ++i) {
		if(wanted == helpTopics[i].id) {
			return QString::fromUtf8(helpTopics[i].file);
		}
	}
	return QStringLiteral("index.html");
}

/** The pages come from the program itself. */
class Browser : public QTextBrowser {
public:
	explicit Browser(QWidget* parent) : QTextBrowser(parent) {
		// the links are looked at here: a page of the help is shown, a web page is handed to the browser
		setOpenLinks(false);
		setAccessibleName(QObject::tr("Help"));
		connect(this, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
			if(url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")) {
				QDesktopServices::openUrl(url);
			} else if(url.scheme().isEmpty()) {
				setSource(url);
			}
		});
	}

protected:
	/** The colors of the links are put into a page when it is read, so another theme needs it read again. */
	void changeEvent(QEvent* event) override {
		QTextBrowser::changeEvent(event);
		if(event->type() == QEvent::PaletteChange && !source().isEmpty()) {
			QTimer::singleShot(0, this, [this] {
				const auto place = verticalScrollBar()->value();
				reload();
				verticalScrollBar()->setValue(place);
			});
		}
	}

	QVariant loadResource(int type, const QUrl& name) override {
		// a name is a file of the help, without a folder
		const auto file = findFile(name.path().section(QLatin1Char('/'), -1));
		if(!file) {
			return QVariant();
		}

		const QByteArray data(file->data, file->size);
		switch(type) {
		case QTextDocument::ImageResource:
			return QImage::fromData(data);
		case QTextDocument::StyleSheetResource:
		case QTextDocument::HtmlResource:
			return QString::fromUtf8(data);
		default:
			return data;
		}
	}
};

class HelpWindow : public QWidget {
public:
	explicit HelpWindow(QWidget* parent) : QWidget(parent, Qt::Window) {
		setAttribute(Qt::WA_DeleteOnClose);
		setWindowTitle(QCoreApplication::translate("HelpWindow", "Help for %1").arg(QStringLiteral(APPNAME)));
		setWindowIcon(resIcon("Help"));
		resize(800, 600);

		auto column = new QVBoxLayout(this);
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);

		auto bar = new QHBoxLayout();
		bar->setContentsMargins(4, 4, 4, 4);
		auto back = new QPushButton(QCoreApplication::translate("HelpWindow", "Back"), this);
		auto forward = new QPushButton(QCoreApplication::translate("HelpWindow", "Forward"), this);
		auto home = new QPushButton(QCoreApplication::translate("HelpWindow", "Home"), this);
		for(auto button : { back, forward, home }) {
			button->setAutoDefault(false);
			bar->addWidget(button);
		}
		bar->addStretch(1);
		column->addLayout(bar);

		browser = new Browser(this);
		column->addWidget(browser, 1);

		connect(back, &QPushButton::clicked, browser, &QTextBrowser::backward);
		connect(forward, &QPushButton::clicked, browser, &QTextBrowser::forward);
		connect(home, &QPushButton::clicked, browser, &QTextBrowser::home);
		connect(browser, &QTextBrowser::backwardAvailable, back, &QWidget::setEnabled);
		connect(browser, &QTextBrowser::forwardAvailable, forward, &QWidget::setEnabled);
		back->setEnabled(false);
		forward->setEnabled(false);

		browser->setSource(QUrl(QStringLiteral("index.html")));
	}

	void showPage(const QString& page) {
		browser->setSource(QUrl(page));
		QWidget::show();
		raise();
		activateWindow();
	}

private:
	QTextBrowser* browser;
};

}

void showHelp(QWidget* parent, const QString& id) {
	static QPointer<HelpWindow> window;

	// a window that has the dialog that asks for the help as its parent stays usable while that dialog is modal
	auto owner = parent ? parent->window() : nullptr;
	if(window && window->parentWidget() != owner) {
		window->close();
		window.clear();
	}
	if(!window) {
		window = new HelpWindow(owner);
	}
	window->showPage(pageOf(id));
}

}
