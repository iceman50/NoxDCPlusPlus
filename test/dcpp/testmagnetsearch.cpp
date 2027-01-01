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

#include "testbase.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <vector>

#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/connection/http/HttpManager.h>
// This follows the private-access pattern used by the connection tests: a hub without a network.
#define private public
#include <dcpp/hub/ClientManager.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/search/SearchManager.h>
#undef private
#include <dcpp/queue/QueueManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/core/timer/TimerManager.h>

using namespace dcpp;

namespace {

/** A hub that counts as connected and only notes what it is asked to search for. */
class SearchedHub : public NmdcHub {
public:
	explicit SearchedHub(const string& url) : NmdcHub(url) { state = STATE_NORMAL; }

	void search(int, int64_t, int aFileType, const string& aString, const string&, const StringList&, const string&) override {
		EXPECT_EQ(SearchManager::TYPE_TTH, aFileType);
		searches.push_back(aString);
	}

	StringList searches;
};

class MagnetSearchTest : public ::testing::Test {
public:
	void SetUp() override {
		const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
		configPath = (std::filesystem::temp_directory_path() / ("dcpp-magnet-search-test-" + std::to_string(ticks))).string() + PATH_SEPARATOR;

		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path) {
			paths[static_cast<Util::Paths>(path)] = configPath;
		}
		paths[Util::PATH_NOTEPAD] = configPath + "Notepad.txt";
		Util::initialize(paths);

		SettingsManager::newInstance();
		LogManager::newInstance();
		TimerManager::newInstance();
		SearchManager::newInstance();
		ClientManager::newInstance();
		HttpManager::newInstance();
		FavoriteManager::newInstance();
		QueueManager::newInstance();

		// no search has been sent for a while, so the next one isn't held back
		SearchManager::getInstance()->lastSearch = GET_TICK() - 60 * 1000;

		for(auto url: { "dchub://one.example", "dchub://two.example" }) {
			hubs.emplace_back(new SearchedHub(url));
			ClientManager::getInstance()->clients.insert(hubs.back().get());
		}
	}

	void TearDown() override {
		QueueManager::deleteInstance();
		ClientManager::getInstance()->clients.clear();
		hubs.clear();
		FavoriteManager::getInstance()->shutdown();
		FavoriteManager::deleteInstance();
		HttpManager::getInstance()->shutdown();
		HttpManager::deleteInstance();
		ClientManager::deleteInstance();
		SearchManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		std::filesystem::remove_all(configPath);
	}

	void addMagnet(const string& hubUrl, const HintedUser& from = HintedUser()) {
		uint8_t data[TTHValue::BYTES] = { 42 };
		root = TTHValue(data);
		QueueManager::getInstance()->addMagnet(configPath + "magnet.bin", 4096, root, hubUrl, from);
	}

	StringList searched() const { return { root.toBase32() }; }

	string configPath;
	TTHValue root;
	std::vector<std::unique_ptr<SearchedHub>> hubs;
};

}

TEST_F(MagnetSearchTest, a_magnet_from_a_hub_is_searched_for_in_that_hub_only)
{
	addMagnet("dchub://two.example");
	EXPECT_TRUE(hubs[0]->searches.empty());
	EXPECT_EQ(searched(), hubs[1]->searches);
}

TEST_F(MagnetSearchTest, a_magnet_from_no_hub_is_searched_for_in_every_hub)
{
	addMagnet(Util::emptyString);
	EXPECT_EQ(searched(), hubs[0]->searches);
	EXPECT_EQ(searched(), hubs[1]->searches);
}

// What a user shares with us alone answers no search: only that user can be asked for it.
TEST_F(MagnetSearchTest, a_magnet_from_a_user_has_that_user_as_its_first_source)
{
	const auto user = ClientManager::getInstance()->getUser(CID::generate());
	addMagnet("dchub://two.example", HintedUser(user, "dchub://two.example"));
	EXPECT_EQ(searched(), hubs[1]->searches);
	bool found = false;
	QueueManager::getInstance()->lockedOperation([&](const QueueItem::StringMap& queue) {
		for(const auto& entry: queue) {
			found = found || (entry.second->getTTH() == root && entry.second->isSource(user));
		}
	});
	EXPECT_TRUE(found);
}

TEST_F(MagnetSearchTest, a_magnet_from_a_hub_that_is_gone_is_queued_but_not_searched_for_elsewhere)
{
	addMagnet("dchub://gone.example");
	EXPECT_TRUE(hubs[0]->searches.empty());
	EXPECT_TRUE(hubs[1]->searches.empty());
	EXPECT_EQ(4096, QueueManager::getInstance()->getSize(configPath + "magnet.bin"));
}
