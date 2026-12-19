/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Pages.h"

#include "AdvancedPages.h"
#include "BandwidthLimitPage.h"
#include "CertificatesPage.h"
#include "ConnectivityManualPage.h"
#include "ConnectivityPage.h"
#include "DownloadPage.h"
#include "ExperimentalLinkPage.h"
#include "FavoriteDirsPage.h"
#include "GeneralPage.h"
#include "NotificationsPage.h"
#include "OptionPages.h"
#include "PluginPage.h"
#include "ProxyPage.h"
#include "QueuePage.h"
#include "SearchTypesPage.h"
#include "SettingsDialog.h"
#include "UCPage.h"
#include "UploadFilteringPage.h"
#include "UploadPage.h"
#include "UserMatchPage.h"

#include <QCoreApplication>

namespace nox {

namespace {

template<typename Page>
std::function<SettingsPage* (QWidget*)> make() {
	return [](QWidget* parent) -> SettingsPage* { return new Page(parent); };
}

QString T(const char* text) {
	return QCoreApplication::translate("SettingsDialog", text);
}

}

// win32/settings/base/SettingsDialog.cpp, page by page
void registerPages(SettingsDialog& d) {
	d.addPage(QStringLiteral("GeneralPage"), T("Personal information"), "User", make<GeneralPage>(), nullptr);

	{
		auto item = d.addPage(QStringLiteral("ConnectivityPage"), T("Connectivity"), "ConnBlue", make<ConnectivityPage>(), nullptr);
		d.addPage(QStringLiteral("ConnectivityManualPage"), T("Manual configuration"), "ConnGrey", make<ConnectivityManualPage>(), item);
		d.addPage(QStringLiteral("BandwidthLimitPage"), T("Bandwidth limiting"), "BandwidthLimiter", make<BandwidthLimitPage>(), item);
		d.addPage(QStringLiteral("ProxyPage"), T("Proxy"), "Proxy", make<ProxyPage>(), item);
	}

	{
		auto item = d.addPage(QStringLiteral("DownloadPage"), T("Downloads"), "Download", make<DownloadPage>(), nullptr);
		d.addPage(QStringLiteral("FavoriteDirsPage"), T("Favorites"), "FavoriteDirs", make<FavoriteDirsPage>(), item);
		d.addPage(QStringLiteral("QueuePage"), T("Queue"), "Queue", make<QueuePage>(), item);
	}

	{
		auto item = d.addPage(QStringLiteral("UploadPage"), T("Sharing"), "Upload", make<UploadPage>(), nullptr);
		d.addPage(QStringLiteral("UploadFilteringPage"), T("Filtering"), "UploadFiltering", make<UploadFilteringPage>(), item);
	}

	{
		auto item = d.addPage(QStringLiteral("AppearancePage"), T("Appearance"), "DCPlusPlus", make<AppearancePage>(), nullptr);
		d.addPage(QStringLiteral("UserMatchPage"), T("Styles / User matching"), "Users", make<UserMatchPage>(), item);
		d.addPage(QStringLiteral("TabsPage"), T("Tabs"), "Tabs", make<TabsPage>(), item);
		d.addPage(QStringLiteral("WindowsPage"), T("Windows"), "Windows", make<WindowsPage>(), item);
	}

	d.addPage(QStringLiteral("NotificationsPage"), T("Notifications"), "Notifications", make<NotificationsPage>(), nullptr);

	{
		auto item = d.addPage(QStringLiteral("HistoryPage"), T("History"), "Clock", make<HistoryPage>(), nullptr);
		d.addPage(QStringLiteral("LogPage"), T("Logs"), "Logs", make<LogPage>(), item);
	}

	{
		auto item = d.addPage(QStringLiteral("AdvancedPage"), T("Advanced"), "Advanced", make<AdvancedPage>(), nullptr);
		d.addPage(QStringLiteral("ExpertsPage"), T("Experts only"), "Expert", make<ExpertsPage>(), item);
		d.addPage(QStringLiteral("UCPage"), T("User commands"), "UserOp", make<UCPage>(), item);
		d.addPage(QStringLiteral("CertificatesPage"), T("Security & certificates"), "Secure", make<CertificatesPage>(), item);
		d.addPage(QStringLiteral("SearchTypesPage"), T("Search types"), "Search", make<SearchTypesPage>(), item);
	}

	d.addPage(QStringLiteral("ExperimentalLinkPage"), T("Experimental"), "Expert", make<ExperimentalLinkPage>(), nullptr);
	d.addPage(QStringLiteral("PluginPage"), T("Plugins"), "Plugins", make<PluginPage>(), nullptr);
}

}
