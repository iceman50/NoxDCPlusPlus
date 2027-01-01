/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "ExperimentalLinkPage.h"

#include "Icons.h"
#include "SettingsDialog.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace nox {

ExperimentalLinkPage::ExperimentalLinkPage(QWidget* parent) :
SettingsPage(parent, "IDH_EXPERIMENTALPAGE")
{
	grid->setColumnStretch(0, 1);
	grid->setRowStretch(1, 1);

	auto group = addGroup(tr("Experimental"), "IDH_EXPERIMENTALPAGE");
	grid->addWidget(group, 0, 0);

	auto cur = vbox(group);
	cur->setSpacing(10);

	auto text = makeLabel(tr("Themes, icon and emoticon packages and the options NoxDC++ adds have a window of their own: "
		"View > Experimental. Its tabs are Themes, Icons, Emoticons, Chat and sharing, Chat reports, Transfers and hashing, "
		"Private Send, Protocol limits, Web server and Other, which has the password lock and the country database."));
	text->setWordWrap(true);
	cur->addWidget(text);
	cur->addWidget(makeLabel(tr("Changes made there apply at once and are saved automatically.")));

	auto open = makeButton(tr("&Open the Experimental window"), "IDH_EXPERIMENTALPAGE", this);
	open->setIcon(resIcon("Expert"));
	connect(open, &QPushButton::clicked, this, [this] {
		if(auto* dialog = qobject_cast<SettingsDialog*>(window())) {
			dialog->closeAndOpenExperimental();
		}
	});
	cur->addWidget(open, 0, Qt::AlignLeft);
}

}
