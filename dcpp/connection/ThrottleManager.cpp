/* 
 * Copyright (C) 2009-2025 Jacek Sieka, arnetheduck on gmail point com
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

#include "stdinc.h"
#include <dcpp/connection/ThrottleManager.h>

#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/core/Singleton.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/core/thread/Thread.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/util/Util.h>

namespace dcpp {
/**
 * Manager for throttling traffic flow.
 * Inspired by Token Bucket algorithm: https://en.wikipedia.org/wiki/Token_bucket
 */

/*
 * Throttles traffic and reads a packet from the network
 */
int ThrottleManager::read(Socket* sock, void* buffer, size_t len, bool privateTransfer) {
	len = TransferRate::socketChunkSize(len);
	int64_t readSize = -1;
	size_t downs = DownloadManager::getInstance()->getDownloadCount();
	if(privateTransfer)
		downs = std::max<size_t>(1, downs);
	auto downLimit = getDownLimitBytes(); // avoid even intra-function races
	uint64_t seen = 0;
	if(!getCurThrottling(seen) || downLimit == 0 || downs == 0)
		return sock->read(buffer, len);

	{
		Lock l(downCS);

		if(downTokens > 0)
		{
			int64_t slice = downLimit / downs;
			readSize = min(slice, min(static_cast<int64_t>(len), downTokens));

			// read from socket
			readSize = sock->read(buffer, static_cast<size_t>(readSize));

			if(readSize > 0)
				downTokens -= readSize;
		}
	}

	if(readSize != -1)
	{
		Thread::yield(); // give a chance to other transfers to get a token
		return readSize;
	}

	waitToken(seen);
	return -1;	// from BufferedSocket: -1 = retry, 0 = connection close
}

/*
 * Throttles traffic and writes a packet to the network
 * Handle this a little bit differently than downloads due to OpenSSL stupidity 
 */
int ThrottleManager::write(Socket* sock, void* buffer, size_t& len, bool privateTransfer) {
	len = TransferRate::socketChunkSize(len);
	bool gotToken = false;
	size_t ups = UploadManager::getInstance()->getUploadCount();
	if(privateTransfer)
		ups = std::max<size_t>(1, ups);
	auto upLimit = getUpLimitBytes(); // avoid even intra-function races
	uint64_t seen = 0;
	if(!getCurThrottling(seen) || upLimit == 0 || ups == 0)
		return sock->write(buffer, len);

	{
		Lock l(upCS);

		if(upTokens > 0)
		{
			auto slice = static_cast<uint64_t>(upLimit) / ups;
			len = static_cast<size_t>(std::min<uint64_t>(slice, std::min<uint64_t>(len, upTokens)));
			upTokens -= len;

			gotToken = true; // token successfuly assigned
		}
	}

	if(gotToken)
	{
		// write to socket			
		int sent = sock->write(buffer, len);

		Thread::yield(); // give a chance to other transfers get a token
		return sent;
	}

	waitToken(seen);
	return 0;	// from BufferedSocket: -1 = failed, 0 = retry
}

SettingsManager::IntSetting ThrottleManager::getCurSetting(SettingsManager::IntSetting setting) {
	SettingsManager::IntSetting upLimit   = SettingsManager::MAX_UPLOAD_SPEED_MAIN;
	SettingsManager::IntSetting downLimit = SettingsManager::MAX_DOWNLOAD_SPEED_MAIN;
	SettingsManager::IntSetting slots     = SettingsManager::SLOTS_PRIMARY;

	if(SETTING(TIME_DEPENDENT_THROTTLE)) {
		tm local {};
		Util::localTime(time(nullptr), local);
		int currentHour = local.tm_hour;
		if((SETTING(BANDWIDTH_LIMIT_START) < SETTING(BANDWIDTH_LIMIT_END) &&
			currentHour >= SETTING(BANDWIDTH_LIMIT_START) && currentHour < SETTING(BANDWIDTH_LIMIT_END)) ||
			(SETTING(BANDWIDTH_LIMIT_START) > SETTING(BANDWIDTH_LIMIT_END) &&
			(currentHour >= SETTING(BANDWIDTH_LIMIT_START) || currentHour < SETTING(BANDWIDTH_LIMIT_END))))
		{
			upLimit   = SettingsManager::MAX_UPLOAD_SPEED_ALTERNATE;
			downLimit = SettingsManager::MAX_DOWNLOAD_SPEED_ALTERNATE;
			slots     = SettingsManager::SLOTS_ALTERNATE_LIMITING;
		}
	}

	switch (setting) {
		case SettingsManager::MAX_UPLOAD_SPEED_MAIN:
			return upLimit;
		case SettingsManager::MAX_DOWNLOAD_SPEED_MAIN:
			return downLimit;
		case SettingsManager::SLOTS:
			return slots;
		default:
			return setting;
	}
}

int ThrottleManager::getUpLimit() {
	return SettingsManager::getInstance()->get(getCurSetting(SettingsManager::MAX_UPLOAD_SPEED_MAIN));
}

int ThrottleManager::getDownLimit() {
	return SettingsManager::getInstance()->get(getCurSetting(SettingsManager::MAX_DOWNLOAD_SPEED_MAIN));
}

void ThrottleManager::setSetting(SettingsManager::IntSetting setting, int value) {
	SettingsManager::getInstance()->set(setting, value);
	ClientManager::getInstance()->infoUpdated();
}

bool ThrottleManager::getCurThrottling(uint64_t& seen) {
	std::lock_guard<std::mutex> l(refillMutex);
	seen = refills;
	return throttling;
}

void ThrottleManager::waitToken(uint64_t seen) {
	// The budgets may have been filled up since the caller looked at them: then it tries again at once.
	std::unique_lock<std::mutex> l(refillMutex);
	refillCond.wait(l, [&] { return !throttling || refills != seen; });
}

ThrottleManager::~ThrottleManager(void)
{
	TimerManager::getInstance()->removeListener(this);
	shutdown();
}

void ThrottleManager::shutdown() {
	{
		std::lock_guard<std::mutex> l(refillMutex);
		throttling = false;
	}
	refillCond.notify_all();
}

// TimerManagerListener
void ThrottleManager::on(TimerManagerListener::Second, uint64_t /* aTick */) noexcept
{
	int newSlots = SettingsManager::getInstance()->get(getCurSetting(SettingsManager::SLOTS));
	if(newSlots != SETTING(SLOTS)) {
		setSetting(SettingsManager::SLOTS, newSlots);
	}

	// readd tokens
	{
		Lock l(downCS);
		downTokens = getDownLimitBytes();
	}

	{
		Lock l(upCS);
		upTokens = getUpLimitBytes();
	}

	{
		std::lock_guard<std::mutex> l(refillMutex);
		++refills;
		throttling = true;
	}
	refillCond.notify_all();
}

}	// namespace dcpp
