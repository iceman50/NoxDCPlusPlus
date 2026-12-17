/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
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

#if !defined(DCPLUSPLUS_WIN32_SINGLE_INSTANCE_H)
#define DCPLUSPLUS_WIN32_SINGLE_INSTANCE_H

class SingleInstance
{
	DWORD  LastError;
	HANDLE hMutex;

public:
	static const UINT WMU_WHERE_ARE_YOU;

	/** Identifies the settings folder of this program. It is sent with WMU_WHERE_ARE_YOU, because copies with
	other settings folders may be running and a link is only for the copy that uses this one. */
	inline static DWORD profile = 0;

	/** The answer of the copy that uses the settings folder that was asked for. Versions that don't know about
	settings folders answer WMU_WHERE_ARE_YOU. */
	static LRESULT sameProfile() { return WMU_WHERE_ARE_YOU + 0x10000; }

	SingleInstance(const TCHAR* strMutexName)
	{
		// strMutexName must be unique
		hMutex = ::CreateMutex(NULL, FALSE, strMutexName);
		LastError = ::GetLastError();
	}

	~SingleInstance()
	{
		release();
	}

	/** Give up the name before this process ends, for a process that is started in its place. */
	void release()
	{
		if(hMutex) {
			CloseHandle(hMutex);
			hMutex = NULL;
		}
	}

	bool isRunning() { return (ERROR_ALREADY_EXISTS == LastError); }
};

#endif // !defined(SINGLE_INSTANCE_H)
