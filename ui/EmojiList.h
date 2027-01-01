/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The emoji there are, in the order Unicode shows them in. EmojiList.cpp is made by scripts/make-emoji-list.py.

#pragma once

#include <cstdint>
#include <span>

namespace nox {

enum class EmojiGroup : uint8_t { Smileys, People, Nature, Food, Travel, Activities, Objects, Symbols, Flags };

/** All of it is UTF-8. */
struct Emoji {
	EmojiGroup group;
	/** The characters of it: one or more. */
	const char* text;
	/** What it is called, in English. */
	const char* name;
	/** More words it is found by, in lower case and with blanks between them. */
	const char* words;
};

/** One group after the other; those that differ only in the color of the skin are left out. */
std::span<const Emoji> emojiList();

} // namespace nox
