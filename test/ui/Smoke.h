/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// A self-test the program runs on request (--smoke-hub): open a hub, wait until it is connected and has users,
// say a line, wait for the hub to send it back, write what the windows show as JSON and as a picture, and end.
// It uses the real windows, so a test needs no display (QT_QPA_PLATFORM=offscreen) and no scripting.

#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace nox {

class HubWidget;
class MainWindow;
class PmWidget;

struct SmokeOptions {
	QString hub;
	/** A line to say once the hub has users; the hub is expected to send it back to everybody. */
	QString say;
	/** The private chat steps, in this order: open the chat with this user of the hub (else the chat the hub opens by
	sending a private message is used); try the menu of the user with this nick; open a direct channel and wait for it;
	say `pm`; wait until `expect` shows in the chat; say `reply`; stay `lingerSeconds` more, so that what was sent
	arrives. Each is left out when empty. */
	QString peer, menuNick, pm, expect, reply, type;
	bool direct = false;
	int lingerSeconds = 0;
	/** The file list steps: ask for the list of this user (all of it, or with `listBrowse` its top folder), wait until
	it is shown; then choose the folders `listPick` (separated by |; for a partial list each is asked for, and the step
	waits until it is there); then download the file `listGet` of what is shown to the folder `listTo` and wait until it is there with
	the size `listSize`. Each is left out when empty. */
	QString listNick, listPick, listGet, listTo;
	qint64 listSize = -1;
	bool listBrowse = false;
	/** The RTF... button, in the chat of the hub (or in the private chat with `peer`): once the button is there, a draft is
	typed in the box, the editor is opened with it, `rtf` is put in as the text and sent, and the step waits until the chat shows it. */
	QString rtf;
	/** A file to drop on the chat of the hub (or on the private chat with `peer`), and to send. */
	QString drop;
	/** Where somebody else sends a picture, "hub" or "private": the offer below the message is clicked on, and the step waits until the chat shows the
	picture. */
	QString picture;
	QString shotPath;
	/** With the private chat and the user menu shown, as two more pictures: <prefix>-pm.png and <prefix>-menu.png. */
	QString extraShotPrefix;
	QString reportPath;
	int minUsers = 1;
	int timeoutSeconds = 30;
};

class Smoke : public QObject {
	Q_OBJECT

public:
	Smoke(MainWindow* window, const SmokeOptions& options, QObject* parent = nullptr);
	void start();

private Q_SLOTS:
	void poll();

private:
	void finish(bool ok, const QString& why);
	/** Tries the menu of a user: what it offers, and that the actions that can be undone work. */
	void checkMenu();
	/** The file list steps; true when they are done. */
	bool pollList();
	/** The step of the RTF... button; true when it is done. */
	bool pollRtf(PmWidget* chat);
	/** The steps of a file that is dropped, and of a picture of somebody else; true when they are done. */
	bool pollDrop(PmWidget* chat);
	bool pollPicture(PmWidget* chat);
	/** Fills in the editor that the button opened, and sends. */
	void driveRichEditor();

	QJsonObject listReport;
	QString listCid;
	QStringList listBefore, listPicks;
	int listStage = 0;
	int listPicked = 0;
	bool listAsked = false;

	QJsonObject menuReport;
	QJsonObject rtfReport;
	QJsonObject pictureReport;
	int dropStage = 0;
	bool pictureAsked = false;
	int rtfStage = 0;
	int rtfTries = 0;
	bool rtfBusy = false;

	MainWindow* window;
	SmokeOptions options;
	HubWidget* hub = nullptr;
	QTimer timer;
	QElapsedTimer clock;
	bool said = false;
	int step = 0;
	bool started = false;
	bool directAsked = false;
	bool typed = false;
	bool pmSaid = false;
	bool replied = false;
	qint64 lingerFrom = 0;
	bool finishing = false;
};

} // namespace nox
