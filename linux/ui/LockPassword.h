/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

// The password that locks the client (win32/MainWindow's hasLockPassword and checkLockPassword, and the Password lock
// group of the Experimental window's Other tab). Only a salted hash is stored (dcpp/core/crypto/PasswordHash); the
// passwords given here are wiped from memory when the call ends.

#pragma once

#include <QString>

namespace nox {

namespace lockpassword {

/** Whether a lock password is set (a hash that can be checked is stored). */
bool isSet();

/** Whether the text is the lock password. Never true for an empty text or when none is set. */
bool matches(const QString& password);

/** Stores a new lock password. False when it could not be hashed. */
bool set(const QString& password);

/** Removes the lock password. */
void clear();

} // namespace lockpassword

} // namespace nox
