/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The data of the help pages, made by linux/tools/gen-help-pages.py when the program is built.

#pragma once

namespace nox {

/** A file of the help: a page (with its includes done), a style sheet or an image. */
struct HelpFile {
	const char* name;
	int size;
	const char* data;
};

/** An id of help/resource.h and the page that goes with it. */
struct HelpTopic {
	const char* id;
	const char* file;
};

extern const HelpFile helpFiles[];
extern const int helpFileCount;
extern const HelpTopic helpTopics[];
extern const int helpTopicCount;

}
