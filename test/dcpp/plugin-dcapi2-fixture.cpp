// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
//
// A DCAPI2 plugin for the lifecycle tests. It is a real shared library that the program loads like any other plugin.
// It subscribes to a few events, registers a command, and writes what it sees to events.log in its data folder, so a
// test can read what happened on the dispatcher thread. Environment variables make it misbehave on purpose:
//
//   DCAPI2_FIXTURE_FAIL=1      start() returns an error after it has subscribed to events
//   DCAPI2_FIXTURE_FAIL_VERSION=1.0.1  the same, but only for the build that reports this version
//   DCAPI2_FIXTURE_MORE_CAPS=1 describe() asks for more than the manifest declares
//   DCAPI2_FIXTURE_UUID=...    describe() names another UUID than the manifest
//   DCAPI2_FIXTURE_UNSAFE=1    the plugin is not marked as safe to unload
//   DCAPI2_FIXTURE_OLDAPI=1    describe() reports API 1.0
//
// It uses nothing but the C library (and the operating system for the environment), so it needs no C++ runtime.
//
// The UUID and the version are markers followed by the text, so that a test can make another plugin or another
// version out of the same binary by changing those bytes (the binary then has another hash). The markers are
// exported: the compiler cannot assume that nobody changes them.

#include <dcpp/plugins/dcapi2.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
# define WIN32_LEAN_AND_MEAN
# include <windows.h>
#endif

extern "C" {
DCAPI2_EXPORT char dcapi2_fixture_version[] = "@@FIXTURE-VERSION@@1.0.0";
DCAPI2_EXPORT char dcapi2_fixture_uuid[] = "@@FIXTURE-UUID@@{15503cbe-b840-4ab8-bc95-2ebf2646afe7}";
}

namespace {

const size_t versionOffset = sizeof("@@FIXTURE-VERSION@@") - 1;
const size_t uuidOffset = sizeof("@@FIXTURE-UUID@@") - 1;

const dcapi2_host* host = nullptr;
dcapi2_session* session = nullptr;
char logPath[2048];

/** The environment as the operating system has it now (the C library keeps a copy that a test cannot change). */
const char* environment(const char* name) {
#ifdef _WIN32
	static char buffers[4][256];
	static unsigned next = 0;
	char* buffer = buffers[next++ % 4];
	const DWORD length = GetEnvironmentVariableA(name, buffer, sizeof(buffers[0]));
	return length > 0 && length < sizeof(buffers[0]) ? buffer : nullptr;
#else
	return getenv(name);
#endif
}

bool flag(const char* name) {
	const char* value = environment(name);
	return value && value[0] == '1';
}

void note(const char* format, ...) {
	if(!logPath[0]) return;
	FILE* file = fopen(logPath, "ab");
	if(!file) return;
	va_list arguments;
	va_start(arguments, format);
	vfprintf(file, format, arguments);
	va_end(arguments);
	fputc('\n', file);
	fclose(file);
}

dcapi2_str str(const char* text) {
	dcapi2_str out = { text, strlen(text) };
	return out;
}

void onChatIn(dcapi2_session*, void*, int32_t, const void* payload) {
	const dcapi2_chat_event* event = static_cast<const dcapi2_chat_event*>(payload);
	note("chat_in:%.*s", static_cast<int>(event->text.len), event->text.data);
}

int32_t interceptChatIn(dcapi2_session*, void*, int32_t, const void* payload, dcapi2_intercept_ctx* ctx) {
	const dcapi2_chat_event* event = static_cast<const dcapi2_chat_event*>(payload);
	const char* consume = "fixture-consume";
	const char* replace = "fixture-replace";
	if(event->text.len == strlen(consume) && memcmp(event->text.data, consume, event->text.len) == 0) return DCAPI2_CONSUME;
	if(event->text.len == strlen(replace) && memcmp(event->text.data, replace, event->text.len) == 0) {
		if(ctx->set_text(ctx, str("replaced by fixture")) == DCAPI2_OK) return DCAPI2_REPLACE;
	}
	return DCAPI2_PASS;
}

void onConfigChanged(dcapi2_session*, void*, int32_t, const void* payload) {
	const dcapi2_config_event* event = static_cast<const dcapi2_config_event*>(payload);
	note("config:%.*s", static_cast<int>(event->key.len), event->key.data);
}

void onCommand(dcapi2_session*, void*, const dcapi2_command_ctx* context) {
	note("command:%.*s|%.*s", static_cast<int>(context->name.len), context->name.data,
		static_cast<int>(context->args.len), context->args.data);
}

} // namespace

extern "C" {

DCAPI2_EXPORT dcapi2_status dcapi2_plugin_describe(dcapi2_plugin_desc* out) {
	if(!out || out->size < sizeof(*out)) return DCAPI2_E_ARG;
	out->flags = flag("DCAPI2_FIXTURE_UNSAFE") ? 0u : DCAPI2_PLUGIN_UNLOAD_SAFE;
	out->api_major = flag("DCAPI2_FIXTURE_OLDAPI") ? 1u : DCAPI2_MAJOR;
	out->api_minor = 0;
	out->capabilities = DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_INTERCEPT;
	if(flag("DCAPI2_FIXTURE_MORE_CAPS")) out->capabilities |= DCAPI2_CAP_NET_TAP | DCAPI2_CAP_QUEUE_WRITE;
	const char* uuid = environment("DCAPI2_FIXTURE_UUID");
	out->uuid = uuid && uuid[0] ? uuid : dcapi2_fixture_uuid + uuidOffset;
	out->name = "DCAPI2 regression fixture";
	out->version = dcapi2_fixture_version + versionOffset;
	return DCAPI2_OK;
}

DCAPI2_EXPORT dcapi2_status dcapi2_plugin_start(dcapi2_session* s, const dcapi2_host* h) {
	session = s;
	host = h;
	if(!h || h->size < sizeof(dcapi2_host)) return DCAPI2_E_ARG;

	dcapi2_host_info info;
	memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	if(host->host_info(session, &info) != DCAPI2_OK) return DCAPI2_E_FAIL;
	snprintf(logPath, sizeof(logPath), "%.*sevents.log", static_cast<int>(info.data_dir.len), info.data_dir.data);
	note("start %s", dcapi2_fixture_version + versionOffset);
	note("host:%.*s %.*s", static_cast<int>(info.host_name.len), info.host_name.data,
		static_cast<int>(info.platform.len), info.platform.data);

	dcapi2_id id = 0;
	dcapi2_status status = host->observe(session, DCAPI2_EV_CHAT_IN, nullptr, onChatIn, nullptr, &id);
	note("observe chat_in:%d", static_cast<int>(status));
	status = host->intercept(session, DCAPI2_EV_CHAT_IN, interceptChatIn, nullptr, &id);
	note("intercept chat_in:%d", static_cast<int>(status));
	status = host->observe(session, DCAPI2_EV_CONFIG_CHANGED, nullptr, onConfigChanged, nullptr, &id);
	note("observe config:%d", static_cast<int>(status));
	status = host->register_command(session, str("fixture"), str("A command of the fixture"), onCommand, nullptr, &id);
	note("command:%d", static_cast<int>(status));

	char greeting[128];
	size_t needed = 0;
	status = host->cfg_get_str(session, str("greeting"), greeting, sizeof(greeting), &needed);
	if(status == DCAPI2_OK) note("greeting=%s", greeting);
	else note("greeting:%d", static_cast<int>(status));

	if(flag("DCAPI2_FIXTURE_FAIL")) return DCAPI2_E_FAIL;
	const char* failVersion = environment("DCAPI2_FIXTURE_FAIL_VERSION");
	if(failVersion && strcmp(failVersion, dcapi2_fixture_version + versionOffset) == 0) return DCAPI2_E_FAIL;
	return DCAPI2_OK;
}

DCAPI2_EXPORT void dcapi2_plugin_stop(dcapi2_session*) {
	note("stop");
}

} // extern "C"
