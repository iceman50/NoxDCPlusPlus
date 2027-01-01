/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What is different at the start and the end of the program from system to system: Platform.cpp is the one of Linux,
// win/Platform.cpp the one of Windows.

#pragma once

#include <functional>
#include <optional>

#include <QPalette>
#include <QString>
#include <QStringList>
#include <QtGlobal>

class QApplication;
class QObject;
class QWidget;

namespace nox {

class MainWindow;

namespace platform {

/** The very first thing the program does, before Qt and before there is another thread. What it returns ends the program: it was not
started for its windows then. */
std::optional<int> start(int& argc, char**& argv);

/** The command line, without the name of the program. */
QStringList arguments();
#ifdef Q_OS_WIN
/** What arguments() makes of the words of a command line. A line that begins with a link is one that Windows made of an entry of
the registry: all of it is links, whatever a web page wrote into the link to have it taken for options. */
QStringList argumentsOf(QStringList words);
#endif

/** What the help says of the program, and of the profile folder. */
QString description();
QString profileHelp();

/** The profile folder when none is asked for. */
QString defaultProfile();

/** Waits until the desktop can show a window. */
void waitForDesktop();

/** From now on what ends the program from outside (a signal, the end of the desktop) closes the window first, or saves at least.
`window` is the main window, while there is one. */
void watch(QApplication& app, MainWindow*& window);

/** While the program is locked, the taskbar and the lists of the windows show the icon of its window, not a picture of what is in it. */
void hideContents(const QWidget* window, bool hide);

/** The colors of the system while it is set to a high contrast. Whoever set that needs them, so they count more than any theme. */
std::optional<QPalette> contrastColors();
/** Calls this when they may be others than before, or be there or not. */
void watchContrast(QObject* context, const std::function<void ()>& changed);
/** For the self-test: as if the system were set to it, with the colors it has now. */
void pretendContrast(bool on);

/** How long nobody has used the computer (its keyboard, its mouse), in milliseconds; negative where that is not known. */
qint64 unusedFor();

} // namespace platform

} // namespace nox
