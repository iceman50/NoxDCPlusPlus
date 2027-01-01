/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"

#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/favorites/HubEntry.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/private/PrivateTransferProtocol.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/Util.h>

#include <atomic>
#include <limits>
#include <thread>
#include <vector>

using namespace dcpp;

class SettingsMigrationTest : public testing::Test {
protected:
	void SetUp() override {
		SettingsManager::newInstance();
		ConnectivityManager::newInstance();
	}

	void TearDown() override {
		ConnectivityManager::deleteInstance();
		SettingsManager::deleteInstance();
	}
};

TEST_F(SettingsMigrationTest, uses_readable_emoticon_size_by_default)
{
	EXPECT_EQ(24, SettingsManager::getInstance()->get(SettingsManager::EMOTICON_SIZE));
	EXPECT_EQ(100, SettingsManager::getInstance()->get(SettingsManager::EMOJI_SIZE));
}

// The format is a text of the user's, and the time may be one that a hub or a user has sent.
TEST_F(SettingsMigrationTest, time_stamps_take_any_format_and_any_time)
{
	auto settings = SettingsManager::getInstance();
	const time_t june = 1781524800; // 2026-06-15 12:00 UTC
	settings->set(SettingsManager::TIME_STAMPS_FORMAT, "%Y \xC3\xBC \xE2\x82\xAC");
	EXPECT_EQ("2026 \xC3\xBC \xE2\x82\xAC", Util::getShortTimeString(june));
	settings->set(SettingsManager::TIME_STAMPS_FORMAT, string(400, 'x') + "%Y");
	EXPECT_EQ("", Util::getShortTimeString(june));

	settings->set(SettingsManager::TIME_STAMPS_FORMAT, "%Y");
	EXPECT_EQ("2026", Util::getShortTimeString(june));
	for(auto time : { std::numeric_limits<time_t>::min(), std::numeric_limits<time_t>::max() }) {
		EXPECT_EQ("xx:xx", Util::getShortTimeString(time));
		EXPECT_EQ("xx:xx:xx", Util::getTimeString(time));
		EXPECT_EQ("", Util::formatTime("%Y", time));
	}
	// The years that not every system knows: a time or none, but no end of the program.
	for(auto time : { static_cast<time_t>(-1), static_cast<time_t>(32535215999LL), static_cast<time_t>(32535216000LL),
			static_cast<time_t>(253402300800LL) }) {
		Util::getShortTimeString(time);
		Util::getTimeString(time);
		Util::formatTime("%Y", time);
	}
}

// All threads read the settings when they need them, while the settings dialog or the web interface changes them.
TEST_F(SettingsMigrationTest, a_text_that_somebody_reads_outlives_its_setting)
{
	auto settings = SettingsManager::getInstance();
	const auto text = [](int i) { return string(100 + i % 50, static_cast<char>('a' + i % 26)); };
	settings->set(SettingsManager::DESCRIPTION, text(0));
	const auto& held = settings->get(SettingsManager::DESCRIPTION);

	std::atomic<bool> stop { false };
	std::atomic<int> read { 0 }, wrong { 0 };
	std::vector<std::thread> readers;
	for(int i = 0; i < 4; ++i) {
		readers.emplace_back([&] {
			while(!stop) {
				const string now = settings->get(SettingsManager::DESCRIPTION);
				if(!now.empty() && (now.size() < 100 || now.find_first_not_of(now[0]) != string::npos)) {
					++wrong;
				}
				++read;
			}
		});
	}
	for(int i = 1; i <= 20000 || read < 1000; ++i) {
		settings->set(SettingsManager::DESCRIPTION, i % 100 ? text(i) : string());
	}
	stop = true;
	for(auto& reader: readers) {
		reader.join();
	}
	EXPECT_EQ(0, wrong);
	EXPECT_EQ(text(0), held);

	settings->set(SettingsManager::DESCRIPTION, "now");
	EXPECT_EQ("now", settings->get(SettingsManager::DESCRIPTION));
	settings->set(SettingsManager::DESCRIPTION, "");
	EXPECT_TRUE(settings->isDefault(SettingsManager::DESCRIPTION));
	EXPECT_EQ(settings->getDefault(SettingsManager::DESCRIPTION), settings->get(SettingsManager::DESCRIPTION));
}

TEST_F(SettingsMigrationTest, search_types_can_change_while_they_are_listed)
{
	auto settings = SettingsManager::getInstance();
	settings->setSearchTypeDefaults();
	const auto before = settings->getSearchTypes().size();
	std::atomic<bool> stop { false };
	std::thread reader([&] {
		while(!stop) {
			for(const auto& type: settings->getSearchTypes()) {
				for(const auto& extension: type.second) {
					EXPECT_FALSE(extension.empty());
				}
			}
		}
	});
	for(int i = 0; i < 300; ++i) {
		const auto name = "type " + std::to_string(i);
		settings->addSearchType(name, StringList { "one", "two" });
		settings->modSearchType(name, StringList { "three" });
		settings->renameSearchType(name, "new " + name);
		if(i % 2) {
			settings->delSearchType("new " + name);
		}
	}
	stop = true;
	reader.join();
	EXPECT_EQ(before + 150, settings->getSearchTypes().size());
	EXPECT_EQ(StringList { "three" }, settings->getExtensions("new type 298"));
	EXPECT_THROW(settings->getExtensions("type 298"), SearchTypeException);
	EXPECT_THROW(settings->addSearchType("new type 298", StringList()), SearchTypeException);

	// Whoever hears of a new name does not find the old one any more.
	class : public SettingsManagerListener {
	public:
		void on(SearchTypesChanged) noexcept override {
			++heard;
			const auto types = SettingsManager::getInstance()->getSearchTypes();
			old += types.count("new type 298");
			current += types.count("other name");
		}
		size_t heard = 0, old = 0, current = 0;
	} listener;
	settings->addListener(&listener);
	settings->renameSearchType("new type 298", "other name");
	settings->removeListener(&listener);
	EXPECT_EQ(1u, listener.heard);
	EXPECT_EQ(0u, listener.old);
	EXPECT_EQ(1u, listener.current);
	EXPECT_EQ(StringList { "three" }, settings->getExtensions("other name"));
}

TEST_F(SettingsMigrationTest, persists_optional_themed_dialog_borders)
{
	const auto path = Util::getTempPath() + "dcpp-test-dialog-border-settings.xml";
	auto settings = SettingsManager::getInstance();
	EXPECT_TRUE(settings->get(SettingsManager::THEMED_DIALOG_BORDERS));
	settings->set(SettingsManager::THEMED_DIALOG_BORDERS, false);
	settings->save(path);
	settings->set(SettingsManager::THEMED_DIALOG_BORDERS, true);
	settings->load(path);
	EXPECT_FALSE(settings->get(SettingsManager::THEMED_DIALOG_BORDERS));
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, persists_outbox_limits)
{
	const auto path = Util::getTempPath() + "dcpp-test-outbox-settings.xml";
	auto settings = SettingsManager::getInstance();
	EXPECT_EQ(500, settings->get(SettingsManager::OUTBOX_MAX_ENTRIES));
	EXPECT_EQ(16 * 1024, settings->get(SettingsManager::OUTBOX_MAX_MESSAGE_BYTES));
	EXPECT_EQ(7, settings->get(SettingsManager::OUTBOX_EXPIRY_DAYS));
	settings->set(SettingsManager::OUTBOX_MAX_ENTRIES, 42);
	settings->set(SettingsManager::OUTBOX_MAX_MESSAGE_BYTES, 32 * 1024);
	settings->set(SettingsManager::OUTBOX_EXPIRY_DAYS, 14);
	settings->save(path);
	SettingsManager::deleteInstance();
	SettingsManager::newInstance();
	settings = SettingsManager::getInstance();
	settings->load(path);
	EXPECT_EQ(42, settings->get(SettingsManager::OUTBOX_MAX_ENTRIES));
	EXPECT_EQ(32 * 1024, settings->get(SettingsManager::OUTBOX_MAX_MESSAGE_BYTES));
	EXPECT_EQ(14, settings->get(SettingsManager::OUTBOX_EXPIRY_DAYS));
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, persists_global_hub_user_icon_size_and_embedded_icons)
{
	const auto path = Util::getTempPath() + "dcpp-test-hub-icon-settings.xml";
	File::deleteFile(path);
	auto settings = SettingsManager::getInstance();
	EXPECT_EQ(16, settings->get(SettingsManager::HUB_USER_ICON_SIZE));
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 32);
	settings->set(SettingsManager::ICON_PACK, "@embedded");
	settings->save(path);
	SettingsManager::deleteInstance();
	SettingsManager::newInstance();
	settings = SettingsManager::getInstance();
	settings->load(path);
	EXPECT_EQ(32, settings->get(SettingsManager::HUB_USER_ICON_SIZE));
	EXPECT_EQ("@embedded", settings->get(SettingsManager::ICON_PACK));
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, private_lan_peers_are_off_by_default_and_set_per_group_and_hub)
{
	auto settings = SettingsManager::getInstance();
	EXPECT_FALSE(settings->get(SettingsManager::ALLOW_PRIVATE_PEERS));
	auto resolved = settings->getHubSettings();
	EXPECT_FALSE(static_cast<bool>(resolved.get(HubSettings::AllowPrivatePeers)));

	// Group yes, favorite default: the group decides; favorite no: the favorite decides.
	HubSettings group;
	group.get(HubSettings::AllowPrivatePeers) = true;
	FavoriteHubEntry favorite;
	resolved.merge(group);
	resolved.merge(favorite);
	EXPECT_TRUE(static_cast<bool>(resolved.get(HubSettings::AllowPrivatePeers)));
	favorite.get(HubSettings::AllowPrivatePeers) = false;
	resolved = settings->getHubSettings();
	resolved.merge(group);
	resolved.merge(favorite);
	EXPECT_FALSE(static_cast<bool>(resolved.get(HubSettings::AllowPrivatePeers)));

	// The global default applies to hubs that set nothing.
	settings->set(SettingsManager::ALLOW_PRIVATE_PEERS, true);
	resolved = settings->getHubSettings();
	resolved.merge(FavoriteHubEntry());
	EXPECT_TRUE(static_cast<bool>(resolved.get(HubSettings::AllowPrivatePeers)));
	settings->set(SettingsManager::ALLOW_PRIVATE_PEERS, false);

	// A favorite's choice is saved with it; an unset one stays unset.
	SimpleXML xml;
	xml.addTag("Hub");
	favorite.get(HubSettings::AllowPrivatePeers) = true;
	favorite.save(xml);
	xml.resetCurrentChild();
	xml.findChild("Hub");
	FavoriteHubEntry loaded;
	loaded.load(xml);
	EXPECT_TRUE(static_cast<bool>(loaded.get(HubSettings::AllowPrivatePeers)));
	SimpleXML unsetXml;
	unsetXml.addTag("Hub");
	FavoriteHubEntry().save(unsetXml);
	unsetXml.resetCurrentChild();
	unsetXml.findChild("Hub");
	FavoriteHubEntry unset;
	unset.load(unsetXml);
	EXPECT_TRUE(indeterminate(unset.get(HubSettings::AllowPrivatePeers)));
}

TEST_F(SettingsMigrationTest, hub_user_icon_sizes_inherit_without_changing_other_hubs)
{
	auto settings = SettingsManager::getInstance();
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 24);
	auto resolved = settings->getHubSettings();
	EXPECT_EQ(24, resolved.get(HubSettings::UserIconSize));
	HubSettings group;
	group.get(HubSettings::UserIconSize) = 28;
	resolved.merge(group);
	FavoriteHubEntry favorite, otherHub;
	favorite.get(HubSettings::UserIconSize) = 40;
	resolved.merge(favorite);
	EXPECT_EQ(40, resolved.get(HubSettings::UserIconSize));
	EXPECT_EQ(24, settings->get(SettingsManager::HUB_USER_ICON_SIZE));
	auto otherResolved = settings->getHubSettings();
	otherResolved.merge(otherHub);
	EXPECT_EQ(24, otherResolved.get(HubSettings::UserIconSize));

	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 32);
	resolved = settings->getHubSettings();
	resolved.merge(favorite);
	EXPECT_EQ(40, resolved.get(HubSettings::UserIconSize));
	favorite.get(HubSettings::UserIconSize) = HubSettings::getMinInt();
	resolved = settings->getHubSettings();
	resolved.merge(favorite);
	EXPECT_EQ(32, resolved.get(HubSettings::UserIconSize));
	resolved.merge(group);
	resolved.merge(favorite);
	EXPECT_EQ(28, resolved.get(HubSettings::UserIconSize));
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 999);
	EXPECT_EQ(16, settings->getHubSettings().get(HubSettings::UserIconSize));
}

TEST_F(SettingsMigrationTest, favorite_hub_icon_size_round_trip_and_default_reset)
{
	FavoriteHubEntry favorite;
	for(auto size: HubSettings::userIconSizes) {
		favorite.get(HubSettings::UserIconSize) = size;
		SimpleXML saved;
		saved.addTag("Hub");
		favorite.save(saved);
		SimpleXML restored;
		restored.fromXML(saved.toXML());
		ASSERT_TRUE(restored.findChild("Hub"));
		FavoriteHubEntry loaded;
		loaded.load(restored);
		EXPECT_EQ(size, loaded.get(HubSettings::UserIconSize));
	}
	favorite.get(HubSettings::UserIconSize) = HubSettings::getMinInt();
	SimpleXML defaults;
	defaults.addTag("Hub");
	favorite.save(defaults);
	EXPECT_EQ(string::npos, defaults.toXML().find("UserIconSize"));
	for(const auto& xml: { "<Hub/>", "<Hub UserIconSize=\"0\"/>", "<Hub UserIconSize=\"17\"/>", "<Hub UserIconSize=\"999\"/>" }) {
		SimpleXML legacy;
		legacy.fromXML(xml);
		ASSERT_TRUE(legacy.findChild("Hub"));
		favorite.get(HubSettings::UserIconSize) = 48;
		favorite.load(legacy);
		EXPECT_EQ(HubSettings::getMinInt(), favorite.get(HubSettings::UserIconSize));
	}
}

TEST_F(SettingsMigrationTest, persists_icon_pack_selection)
{
	const auto path = Util::getTempPath() + "dcpp-test-icon-pack-settings.xml";
	File::deleteFile(path);
	auto settings = SettingsManager::getInstance();
	EXPECT_TRUE(settings->get(SettingsManager::ICON_PACK).empty());
	settings->set(SettingsManager::ICON_PACK, "IconPacks/Custom.dcico");
	settings->save(path);

	SettingsManager::deleteInstance();
	SettingsManager::newInstance();
	settings = SettingsManager::getInstance();
	settings->load(path);
	EXPECT_EQ("IconPacks/Custom.dcico", settings->get(SettingsManager::ICON_PACK));
	File::deleteFile(path);
}

namespace {

// What save() wrote, with the root tag that DC++ gives its settings.
void asFileOfDcpp(const string& path) {
	auto data = File(path, File::READ, File::OPEN).read();
	for(const string tag: { "<NoxDCPlusPlus>", "</NoxDCPlusPlus>" }) {
		const auto i = data.find(tag);
		ASSERT_NE(string::npos, i);
		data.erase(i + (tag[1] == '/' ? 2 : 1), 3);
	}
	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(data);
}

} // namespace

TEST_F(SettingsMigrationTest, repairs_values_truncated_by_experimental_page_spinner)
{
	const auto path = Util::getTempPath() + "dcpp-test-truncated-spinner-settings.xml";
	File::deleteFile(path);

	auto settings = SettingsManager::getInstance();
	settings->set(SettingsManager::MAX_QUEUED_PROTOCOL_DATA, 32767);
	settings->set(SettingsManager::MAX_PARTIAL_LIST_BYTES, 32767);
	settings->set(SettingsManager::RICH_TEXT_MAX_SIZE, 32767);
	// Other settings that legitimately used the same maximum must remain untouched.
	settings->set(SettingsManager::MAX_SUDP_PACKET, 32767);
	settings->save(path);
	// Only a file of DC++ can have this in it.
	asFileOfDcpp(path);

	SettingsManager::deleteInstance();
	SettingsManager::newInstance();
	settings = SettingsManager::getInstance();
	settings->load(path);

	EXPECT_TRUE(settings->isDefault(SettingsManager::MAX_QUEUED_PROTOCOL_DATA));
	EXPECT_EQ(16 * 1024 * 1024, settings->get(SettingsManager::MAX_QUEUED_PROTOCOL_DATA));
	EXPECT_TRUE(settings->isDefault(SettingsManager::MAX_PARTIAL_LIST_BYTES));
	EXPECT_EQ(64 * 1024 * 1024, settings->get(SettingsManager::MAX_PARTIAL_LIST_BYTES));
	EXPECT_TRUE(settings->isDefault(SettingsManager::RICH_TEXT_MAX_SIZE));
	EXPECT_EQ(64 * 1024, settings->get(SettingsManager::RICH_TEXT_MAX_SIZE));
	EXPECT_EQ(32767, settings->get(SettingsManager::MAX_SUDP_PACKET));

	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, bounds_system_log_history_setting)
{
	auto settings = SettingsManager::getInstance();
	EXPECT_EQ(size_t(100), LogManager::getHistoryLimit());

	settings->set(SettingsManager::MAX_SYSTEM_LOG_ITEMS, 0);
	EXPECT_EQ(size_t(LogManager::MIN_HISTORY_ITEMS), LogManager::getHistoryLimit());

	settings->set(SettingsManager::MAX_SYSTEM_LOG_ITEMS, LogManager::MAX_HISTORY_ITEMS + 1);
	EXPECT_EQ(size_t(LogManager::MAX_HISTORY_ITEMS), LogManager::getHistoryLimit());

	settings->set(SettingsManager::MAX_SYSTEM_LOG_ITEMS, 250);
	EXPECT_EQ(size_t(250), LogManager::getHistoryLimit());
}

TEST_F(SettingsMigrationTest, persists_ccpm_reconnect_policy)
{
	const auto path = Util::getTempPath() + "dcpp-test-ccpm-reconnect-settings.xml";
	File::deleteFile(path);

	auto settings = SettingsManager::getInstance();
	EXPECT_EQ(5, settings->get(SettingsManager::CCPM_RECONNECT_BASE_DELAY));
	EXPECT_EQ(60, settings->get(SettingsManager::CCPM_RECONNECT_MAX_DELAY));
	EXPECT_EQ(60, settings->get(SettingsManager::CCPM_STABLE_CONNECTION_TIME));
	EXPECT_EQ(5, settings->get(SettingsManager::CCPM_MAX_AUTOMATIC_ATTEMPTS));

	settings->set(SettingsManager::CCPM_RECONNECT_BASE_DELAY, 7);
	settings->set(SettingsManager::CCPM_RECONNECT_MAX_DELAY, 90);
	settings->set(SettingsManager::CCPM_STABLE_CONNECTION_TIME, 120);
	settings->set(SettingsManager::CCPM_MAX_AUTOMATIC_ATTEMPTS, 8);
	settings->save(path);

	SettingsManager::deleteInstance();
	SettingsManager::newInstance();
	settings = SettingsManager::getInstance();
	settings->load(path);

	EXPECT_EQ(7, settings->get(SettingsManager::CCPM_RECONNECT_BASE_DELAY));
	EXPECT_EQ(90, settings->get(SettingsManager::CCPM_RECONNECT_MAX_DELAY));
	EXPECT_EQ(120, settings->get(SettingsManager::CCPM_STABLE_CONNECTION_TIME));
	EXPECT_EQ(8, settings->get(SettingsManager::CCPM_MAX_AUTOMATIC_ATTEMPTS));

	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, persists_multithreaded_hashing_limit)
{
	const auto path = Util::getTempPath() + "dcpp-test-hashing-thread-settings.xml";
	File::deleteFile(path);

	auto settings = SettingsManager::getInstance();
	EXPECT_EQ(2, settings->get(SettingsManager::HASHING_THREADS));
	settings->set(SettingsManager::HASHING_THREADS, 6);
	settings->save(path);

	SettingsManager::deleteInstance();
	SettingsManager::newInstance();
	settings = SettingsManager::getInstance();
	settings->load(path);

	EXPECT_EQ(6, settings->get(SettingsManager::HASHING_THREADS));
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, persists_private_send_opt_in_expiry_and_approved_contacts) {
	const auto path = Util::getTempPath() + "dcpp-private-settings-" + pft::randomHex(16) + ".xml";
	auto settings = SettingsManager::getInstance();
	EXPECT_FALSE(settings->get(SettingsManager::ENABLE_PRIVATE_SEND));
	EXPECT_FALSE(settings->get(SettingsManager::PFT_REQUIRE_VERIFICATION));
	EXPECT_EQ(15, settings->get(SettingsManager::PFT_OFFER_MINUTES));
	EXPECT_EQ(1440, settings->get(SettingsManager::PFT_TRANSFER_MINUTES));
	const auto pins = std::string(39, 'A') + " " + std::string(64, '1') + "\n";
	settings->set(SettingsManager::ENABLE_PRIVATE_SEND, true);
	settings->set(SettingsManager::PFT_REQUIRE_VERIFICATION, true);
	settings->set(SettingsManager::PFT_OFFER_MINUTES, 7);
	settings->set(SettingsManager::PFT_TRANSFER_MINUTES, 23);
	settings->set(SettingsManager::PFT_CONTACT_PINS, pins);
	settings->save(path);
	SettingsManager::deleteInstance();
	SettingsManager::newInstance();
	settings = SettingsManager::getInstance();
	settings->load(path);
	EXPECT_TRUE(settings->get(SettingsManager::ENABLE_PRIVATE_SEND));
	EXPECT_TRUE(settings->get(SettingsManager::PFT_REQUIRE_VERIFICATION));
	EXPECT_EQ(7, settings->get(SettingsManager::PFT_OFFER_MINUTES));
	EXPECT_EQ(23, settings->get(SettingsManager::PFT_TRANSFER_MINUTES));
	EXPECT_EQ(pins, settings->get(SettingsManager::PFT_CONTACT_PINS));
	File::deleteFile(path);
}

namespace {

string writeSettings(const string& root, const string& cid) {
	const auto path = Util::getTempPath() + "dcpp-test-import-settings-" + root + ".xml";
	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(
		"<" + root + "><Settings><ConfigVersion type=\"string\">0.01</ConfigVersion>"
		"<CID type=\"string\">" + cid + "</CID>"
		"<RequireTLS type=\"int\">0</RequireTLS></Settings></" + root + ">");
	return path;
}

} // namespace

TEST_F(SettingsMigrationTest, brings_a_file_of_dcpp_up_to_date_and_keeps_its_identity)
{
	const auto cid = CID::generate().toBase32();
	// DC++ 0.01 is older than every version that changed a setting.
	const auto path = writeSettings("DCPlusPlus", cid);
	auto settings = SettingsManager::getInstance();
	settings->load(path);
	EXPECT_EQ(cid, settings->get(SettingsManager::PRIVATE_ID));
	EXPECT_TRUE(settings->get(SettingsManager::REQUIRE_TLS));

	settings->save(path);
	const auto saved = File(path, File::READ, File::OPEN).read();
	EXPECT_NE(string::npos, saved.find("<NoxDCPlusPlus>"));
	EXPECT_EQ(string::npos, saved.find("<DCPlusPlus>"));
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, gives_the_user_styles_of_dcpp_the_names_the_themes_use)
{
	const auto path = Util::getTempPath() + "dcpp-test-import-user-styles.xml";
	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(
		"<DCPlusPlus><Settings/><UserMatches>"
		"<UserMatch Name=\"Operators (added by DC++)\" Predefined=\"1\" Ops=\"1\"/>"
		"<UserMatch Name=\"Friends (added by DC++)\"/>"
		"</UserMatches></DCPlusPlus>");
	// Setting the list of user styles refreshes the users of the hubs.
	TimerManager::newInstance();
	ClientManager::newInstance();
	UserMatchManager::newInstance();
	SettingsManager::getInstance()->load(path);
	const auto list = UserMatchManager::getInstance()->getList();
	UserMatchManager::deleteInstance();
	ClientManager::deleteInstance();
	TimerManager::deleteInstance();

	ASSERT_EQ(2u, list.size());
	EXPECT_EQ("Operators (added by NoxDC++)", list[0].name);
	// Only the styles the program added itself are renamed.
	EXPECT_EQ("Friends (added by DC++)", list[1].name);
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, leaves_the_changes_of_dcpp_out_of_its_own_files)
{
	const auto path = writeSettings("NoxDCPlusPlus", CID::generate().toBase32());
	auto settings = SettingsManager::getInstance();
	settings->load(path);
	EXPECT_FALSE(settings->get(SettingsManager::REQUIRE_TLS));
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, starts_the_splitters_again_that_older_versions_moved)
{
	const auto path = Util::getTempPath() + "dcpp-test-splitters.xml";
	const auto positions = [&](const string& version) {
		File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(
			"<NoxDCPlusPlus><Settings><ConfigVersion type=\"string\">" + version + "</ConfigVersion>"
			"<FileListPanedPos type=\"int\">81</FileListPanedPos><HubPanedPos type=\"int\">689</HubPanedPos></Settings></NoxDCPlusPlus>");
		SettingsManager::deleteInstance();
		SettingsManager::newInstance();
		auto settings = SettingsManager::getInstance();
		settings->load(path);
		return std::make_pair(settings->get(SettingsManager::FILE_LIST_PANED_POS), settings->get(SettingsManager::HUB_PANED_POS));
	};
	for(const auto version: { "0.1.45", "0.1.1132" }) {
		const auto [list, hub] = positions(version);
		EXPECT_FLOAT_EQ(.3f, list) << version;
		EXPECT_FLOAT_EQ(.689f, hub) << version;
	}
	for(const auto version: { "0.1.1133", "0.2.1" }) {
		EXPECT_FLOAT_EQ(.081f, positions(version).first) << version;
	}
	File::deleteFile(path);
}

TEST_F(SettingsMigrationTest, keeps_every_position_of_a_splitter)
{
	const auto path = Util::getTempPath() + "dcpp-test-positions.xml";
	auto settings = SettingsManager::getInstance();
	// (Of any few of them about half got smaller when they were cut off instead of rounded.)
	for(int thousandths = 1; thousandths < 1000; thousandths += 37) {
		settings->set(SettingsManager::FILE_LIST_PANED_POS, thousandths / 1000.f);
		settings->save(path);
		const auto saved = File(path, File::READ, File::OPEN).read();
		ASSERT_NE(string::npos, saved.find(">" + Util::toString(thousandths) + "</FileListPanedPos>")) << thousandths;
	}
	File::deleteFile(path);
}
