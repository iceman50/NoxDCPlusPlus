/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "PluginLogFrame.h"

#include "Convert.h"
#include "PluginUiQt.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QPlainTextEdit>
#include <QScrollBar>
#include <QVBoxLayout>

#include <dcpp/plugins/dcapi2.h>
#include <dcpp/util/Util.h>

namespace nox {

const int PluginLogFrame::maxLines = 5000;

PluginLogFrame::PluginLogFrame(quint64 viewId, const QString& owner, const QString& title, QWidget* parent) :
	Frame(QStringLiteral("PluginLog:%1").arg(viewId), parent), id(viewId)
{
	setTitle(owner + QStringLiteral(": ") + title);
	setIcon(resIcon("Plugins"));
	setHelpId("IDH_TEXT_VIEWER");

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(4, 4, 4, 4);

	pad = new QPlainTextEdit(this);
	pad->setObjectName(QStringLiteral("pluginLog"));
	pad->setReadOnly(true);
	pad->setUndoRedoEnabled(false);
	pad->setMaximumBlockCount(maxLines);
	pad->setLineWrapMode(QPlainTextEdit::WidgetWidth);
	setHelp(pad, "IDH_TEXT_VIEWER");
	outer->addWidget(pad, 1);
}

PluginLogFrame::~PluginLogFrame() {
	PluginUiQt::logFrameGone(id);
}

void PluginLogFrame::append(int severity, const QString& line) {
	const char* level = "";
	switch(severity) {
	case DCAPI2_SEV_WARNING: level = "Warning: "; break;
	case DCAPI2_SEV_ERROR: level = "Error: "; break;
	default: break;
	}

	// Stay at the end while the reader is at the end; leave the view alone for someone who scrolled up.
	auto* bar = pad->verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 2;

	pad->appendPlainText(QStringLiteral("[") + qs(dcpp::Util::getShortTimeString()) + QStringLiteral("] ") + QLatin1String(level) + line);

	if(atEnd) {
		bar->setValue(bar->maximum());
	}
}

QString PluginLogFrame::text() const {
	return pad->toPlainText();
}

} // namespace nox
