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

#ifndef DCPLUSPLUS_DCPP_THREAD_ID_H
#define DCPLUSPLUS_DCPP_THREAD_ID_H

#ifdef _WIN32
#include <dcpp/core/header/w.h>
#else
#include <thread>
#endif

namespace dcpp {

/**
 * Tells the threads that run apart; ThreadId() is none of them.
 *
 * On Windows it isn't std::thread::id. Where GCC uses the threads of Windows, std::this_thread::get_id()
 * duplicates the handle of a thread that std::thread didn't start (ours are started by Thread), once for
 * each such thread, and never closes it: a program that has a thread for every connection keeps a handle,
 * and what is left of the ended thread, for every connection it has had.
 */
#ifdef _WIN32
using ThreadId = DWORD;
inline ThreadId currentThreadId() noexcept { return ::GetCurrentThreadId(); }
#else
using ThreadId = std::thread::id;
inline ThreadId currentThreadId() noexcept { return std::this_thread::get_id(); }
#endif

} // namespace dcpp

#endif // DCPLUSPLUS_DCPP_THREAD_ID_H
