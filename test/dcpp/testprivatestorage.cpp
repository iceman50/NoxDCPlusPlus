/* Copyright (C) 2026 iceman50
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "testbase.h"

#include <dcpp/transfer/private/PrivateTransferStorage.h>
#include <dcpp/core/io/File.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/settings/SettingsManager.h>
#include <cstdlib>
#include <filesystem>
#include <vector>
#ifndef _WIN32
#include <sys/stat.h>
#include <sys/xattr.h>
#endif

using namespace dcpp;
#if defined(_WIN32) || defined(__linux__)
namespace {

// The marker and the provenance of a received file are alternate NTFS streams on Windows and extended
// attributes on Linux.
bool writeMarker(const std::string& path) {
#ifdef _WIN32
	try {
		File(path + ":DCPlusPlus.PrivateSend", File::WRITE, File::CREATE | File::TRUNCATE).write("PFT1");
		return true;
	} catch(const FileException&) {
		return false;
	}
#else
	return ::setxattr(path.c_str(), "user.DCPlusPlus.PrivateSend", "PFT1", 4, 0) == 0;
#endif
}

#ifdef _WIN32
const char* const provenanceText = "ZoneId=3";
#else
const char* const provenanceText = "https://private-send.invalid/";
#endif

/** What says a file came from the Internet; empty when nothing does. */
std::string provenance(const std::string& path) {
#ifdef _WIN32
	try {
		return File(path + ":Zone.Identifier", File::READ, File::OPEN).read();
	} catch(const FileException&) {
		return {};
	}
#else
	char buffer[256];
	const auto n = ::getxattr(path.c_str(), "user.xdg.origin.url", buffer, sizeof(buffer));
	return n > 0 ? std::string(buffer, static_cast<size_t>(n)) : std::string();
#endif
}

bool sameVolume(const std::filesystem::path& a, const std::filesystem::path& b) {
#ifdef _WIN32
	return Util::stricmp(a.root_name().u8string(), b.root_name().u8string()) == 0;
#else
	struct stat x {}, y {};
	return ::stat(a.c_str(), &x) == 0 && ::stat(b.c_str(), &y) == 0 && x.st_dev == y.st_dev;
#endif
}

class PrivateStorage :
	public ::testing::Test
{
protected:
	std::filesystem::path base;
	std::filesystem::path otherVolume;
	std::string source;
	pft::Metadata metadata;

	void SetUp() override {
		base = std::filesystem::current_path() / "build" / std::filesystem::u8path("dcpp-private-test-" + pft::randomHex(16));
		std::filesystem::create_directory(base);
		Util::PathsMap paths;
		for(auto key : { Util::PATH_USER_CONFIG, Util::PATH_USER_LOCAL, Util::PATH_GLOBAL_CONFIG, Util::PATH_RESOURCES, Util::PATH_LOCALE,
				Util::PATH_DOWNLOADS, Util::PATH_FILE_LISTS, Util::PATH_HUB_LISTS })
			paths[key] = base.u8string() + PATH_SEPARATOR;
		Util::initialize(paths);
		SettingsManager::newInstance();
		source = (base / "source.txt").u8string();
		File(source, File::WRITE, File::CREATE | File::TRUNCATE).write("private bytes");
		auto file = pft::PrivateFile::openSource(source);
		auto h = file->hashes(file->size(), [] { return false; });
		metadata.id = pft::randomHex(16);
		metadata.name = "received.txt";
		metadata.size = file->size();
		metadata.sha256 = h.sha256;
		metadata.tth = h.tth;
	}

	void TearDown() override {
		SettingsManager::deleteInstance();
		// This fixture created base itself with an unpredictable basename.
		ASSERT_EQ(std::filesystem::current_path() / "build", base.parent_path());
		ASSERT_EQ(0u, base.filename().string().find("dcpp-private-test-"));
		std::error_code ec;
		std::filesystem::remove_all(base, ec);
		EXPECT_FALSE(ec) << ec.message();
		if(!otherVolume.empty()) {
			ASSERT_TRUE(std::filesystem::equivalent(std::filesystem::temp_directory_path(), otherVolume.parent_path()));
			ASSERT_EQ(0u, otherVolume.filename().string().find("dcpp-private-test-"));
			std::filesystem::remove_all(otherVolume, ec);
			EXPECT_FALSE(ec) << ec.message();
		}
	}

	size_t stagedFiles() {
		size_t n = 0;
		auto root = base / "PrivateSend" / "Pending";
		if(std::filesystem::exists(root))
			for(const auto& entry : std::filesystem::recursive_directory_iterator(root))
				if(entry.is_regular_file())
					++n;
		return n;
	}
};
}

TEST_F(PrivateStorage, stable_source_denies_mutation_and_bounds_reads) {
	auto file = pft::PrivateFile::openSource(source);
	char bytes[32] {};
	EXPECT_EQ(13u, file->read(0, bytes, 13));
	EXPECT_EQ("private bytes", std::string(bytes, 13));
	EXPECT_THROW(file->read(1, bytes, 13), FileException);
	EXPECT_THROW(file->hashes(13, [] { return true; }), FileException);
#ifdef _WIN32
	EXPECT_THROW(File(source, File::WRITE, File::OPEN), FileException);
	EXPECT_FALSE(DeleteFileW(Text::toT(source).c_str()));
	EXPECT_THROW(pft::PrivateFile::openSource(source + ":Zone.Identifier"), FileException);
#else
	// Linux can't deny a write to an open file; a source that changes is noticed on the next read.
	File(source, File::WRITE, File::OPEN).write("private bytes, and more");
	EXPECT_THROW(file->read(0, bytes, 13), FileException);
	EXPECT_THROW(file->hashes(13, [] { return false; }), FileException);
#endif
}

#ifndef _WIN32
TEST_F(PrivateStorage, source_must_be_a_regular_file_in_a_real_place) {
	const auto link = (base / "link.txt").u8string();
	std::filesystem::create_symlink(source, link);
	EXPECT_THROW(pft::PrivateFile::openSource(link), FileException);
	EXPECT_THROW(pft::PrivateFile::openSource(base.u8string()), FileException);
	EXPECT_THROW(pft::PrivateFile::openSource("source.txt"), FileException);
	EXPECT_THROW(pft::PrivateFile::openSource(""), FileException);
	EXPECT_THROW(pft::PrivateFile::openSource((base / "missing.txt").u8string()), FileException);
	// A folder on the way may be a link: it is the user's own choice and is followed once.
	const auto folder = base / "folder";
	std::filesystem::create_directory(folder);
	std::filesystem::create_directory_symlink(folder, base / "folder-link");
	std::filesystem::copy_file(source, folder / "inside.txt");
	EXPECT_NO_THROW(pft::PrivateFile::openSource((base / "folder-link" / "inside.txt").u8string()));
}
#endif

TEST_F(PrivateStorage, destination_is_sequential_and_cannot_publish_unverified_data) {
	{
		auto file = pft::PrivateFile::createDestination(metadata);
		EXPECT_THROW(file->publish(), FileException);
		EXPECT_THROW(file->write(1, "x", 1), FileException);
		file->write(0, "private bytes", 13);
		EXPECT_THROW(file->write(0, "x", 1), FileException);
		EXPECT_THROW(file->write(13, "x", 1), FileException);
		EXPECT_THROW(file->publish(), FileException);
		EXPECT_EQ(1u, stagedFiles());
	}

	EXPECT_EQ(0u, stagedFiles());
	EXPECT_FALSE(std::filesystem::exists(base / "PrivateSend" / "Received" / metadata.id));
	EXPECT_EQ("private bytes", File(source, File::READ, File::OPEN).read());
}

TEST_F(PrivateStorage, bad_hash_and_cancel_never_publish) {
	for(bool cancel : { false, true }) {
		auto file = pft::PrivateFile::createDestination(metadata);
		file->write(0, "private bytes", 13);
		auto m = metadata;
		if(!cancel)
			m.sha256 = std::string(64, '0');
		EXPECT_THROW(file->verifyAndScan(m, [cancel] { return cancel; }), FileException);
		EXPECT_THROW(file->publish(), FileException);
	}

	EXPECT_EQ(0u, stagedFiles());
}

TEST_F(PrivateStorage, real_attachment_policy_provenance_and_no_overwrite) {
	auto file = pft::PrivateFile::createDestination(metadata);
	file->write(0, "private bytes", 13);
	ASSERT_NO_THROW(file->verifyAndScan(metadata, [] { return false; }));
	EXPECT_THROW(file->write(13, "", 0), FileException);
	auto saved = file->publish();
	EXPECT_EQ((base / metadata.name).u8string(), saved);
	EXPECT_EQ("private bytes", File(saved, File::READ, File::OPEN).read());
	EXPECT_NE(std::string::npos, provenance(saved).find(provenanceText));
	EXPECT_TRUE(pft::isPrivatePath(saved));
#ifndef _WIN32
	// Received data is never made executable.
	struct stat info {};
	ASSERT_EQ(0, ::stat(saved.c_str(), &info));
	EXPECT_EQ(0u, info.st_mode & 0111);
#endif
	auto alias = (base / "hardlink.txt").u8string();
	std::filesystem::create_hard_link(saved, alias);
	EXPECT_TRUE(pft::isPrivatePath(alias));
	EXPECT_THROW(pft::PrivateFile::createDestination(metadata), FileException);
	EXPECT_EQ("private bytes", File(saved, File::READ, File::OPEN).read());
	EXPECT_EQ(0u, stagedFiles());
}

TEST_F(PrivateStorage, configured_download_directory_and_custom_filename) {
	const auto downloads = base / "downloads";
	const auto chosen = base / "chosen";
	std::filesystem::create_directory(downloads);
	std::filesystem::create_directory(chosen);
	// The setting need not end with a separator.
	SettingsManager::getInstance()->set(SettingsManager::DOWNLOAD_DIRECTORY, downloads.u8string());
	EXPECT_EQ((downloads / metadata.name).u8string(), pft::defaultDownloadPath(metadata.name));
	{
		auto file = pft::PrivateFile::createDestination(metadata);
		EXPECT_EQ((downloads / metadata.name).u8string(), file->targetPath());
	}
	EXPECT_TRUE(std::filesystem::is_directory(downloads));
	const auto target = (chosen / "renamed file.txt").u8string();
	auto file = pft::PrivateFile::createDestination(metadata, target);
	file->write(0, "private bytes", 13);
	file->verifyAndScan(metadata, [] { return false; });
	EXPECT_FALSE(std::filesystem::exists(target));
	EXPECT_EQ(target, file->publish());
	EXPECT_TRUE(pft::isPrivatePath(target));
	EXPECT_EQ("private bytes", File(target, File::READ, File::OPEN).read());
	EXPECT_FALSE(std::filesystem::exists(downloads / metadata.name));
}

TEST_F(PrivateStorage, destination_collision_after_accept_preserves_existing_file) {
	const auto chosen = base / "chosen";
	std::filesystem::create_directory(chosen);
	const auto target = (chosen / "existing.txt").u8string();
	{
		auto file = pft::PrivateFile::createDestination(metadata, target);
		file->write(0, "private bytes", 13);
		file->verifyAndScan(metadata, [] { return false; });
		File(target, File::WRITE, File::CREATE | File::TRUNCATE).write("keep me");
		EXPECT_THROW(file->publish(), FileException);
	}
	EXPECT_EQ("keep me", File(target, File::READ, File::OPEN).read());
	EXPECT_TRUE(std::filesystem::is_directory(chosen));
	EXPECT_EQ(0u, stagedFiles());
}

TEST_F(PrivateStorage, selected_paths_reject_streams_reserved_names_and_staging) {
	for(const auto& name : { "NUL.txt", "file:stream", "trailing.", "trailing " })
		EXPECT_THROW(pft::PrivateFile::createDestination(metadata, (base / name).u8string()), FileException);
	EXPECT_THROW(pft::PrivateFile::createDestination(metadata, source), FileException);
	const auto staging = base / (".DCPlusPlus-PrivateSend-" + pft::randomHex(16));
	std::filesystem::create_directory(staging);
	EXPECT_TRUE(pft::isPrivatePath(staging.u8string()));
	EXPECT_TRUE(pft::isPrivatePath((staging / "unfinished.txt").u8string()));
	EXPECT_THROW(pft::PrivateFile::createDestination(metadata, (staging / "bad.txt").u8string()), FileException);
}

TEST_F(PrivateStorage, save_to_another_volume_preserves_provenance_and_cleans_staging) {
	const auto temporary = std::filesystem::temp_directory_path();
	if(sameVolume(temporary, base))
		GTEST_SKIP() << "A second local volume is not available through the temporary directory";
	otherVolume = temporary / ("dcpp-private-test-" + pft::randomHex(16));
	ASSERT_TRUE(std::filesystem::create_directory(otherVolume));
	{
		auto file = pft::PrivateFile::createDestination(metadata, (otherVolume / "interrupted.txt").u8string());
		file->write(0, "private bytes", 13);
		EXPECT_THROW(file->verifyAndScan(metadata, [&] {
			for(const auto& entry : std::filesystem::directory_iterator(otherVolume))
				if(entry.is_directory()) return true; // Cancel in CopyFileEx's progress callback.
			return false;
		}), FileException);
		EXPECT_THROW(file->publish(), FileException);
	}
	EXPECT_TRUE(std::filesystem::is_empty(otherVolume));
	EXPECT_EQ(0u, stagedFiles());
	for(bool cancel : { true, false }) {
		const auto target = (otherVolume / (cancel ? "cancelled.txt" : "saved.txt")).u8string();
		{
			std::shared_ptr<pft::PrivateFile> file;
			ASSERT_NO_THROW(file = pft::PrivateFile::createDestination(metadata, target));
			file->write(0, "private bytes", 13);
			// Complete preparation on the other drive, then exercise cancellation
			// cleanup as well as the final rename.
			ASSERT_NO_THROW(file->verifyAndScan(metadata, [] { return false; }));
			EXPECT_FALSE(std::filesystem::exists(target));
			if(!cancel) {
				EXPECT_EQ(target, file->publish());
				EXPECT_EQ("private bytes", File(target, File::READ, File::OPEN).read());
				EXPECT_TRUE(pft::isPrivatePath(target));
				EXPECT_NE(std::string::npos, provenance(target).find(provenanceText));
			}
		}
		EXPECT_EQ(!cancel, std::filesystem::exists(target));
		EXPECT_EQ(0u, stagedFiles());
		for(const auto& entry : std::filesystem::directory_iterator(otherVolume))
			EXPECT_FALSE(entry.is_directory());
	}
}

TEST_F(PrivateStorage, private_tree_aliases_and_names_fail_closed) {
	EXPECT_TRUE(pft::isPrivatePath((base / "PrivateSend" / "Received" / "x").u8string()));
	EXPECT_TRUE(pft::isPrivatePath((base / "other" / ".." / "PrivateSend" / "x").u8string()));
	EXPECT_FALSE(pft::isPrivatePath(source));
	for(const auto& name : { "../escape", "NUL.txt", "file:stream" }) {
		auto m = metadata;
		m.name = name;
		EXPECT_THROW(pft::PrivateFile::createDestination(m), FileException);
	}
}

TEST_F(PrivateStorage, scanner_and_full_check_resolve_names_junctions_and_markers) {
	const auto shared = base / "shared";
	const auto received = base / "PrivateSend" / "Received";
	const auto staging = base / (".DCPlusPlus-PrivateSend-" + pft::randomHex(16));
	const auto lookalike = shared / "PrivateSend";
	for(const auto& dir : { shared, received, staging, lookalike })
		std::filesystem::create_directories(dir);
	File((shared / "public.txt").u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("public");
	File((shared / "marked.txt").u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("marked");
	if(!writeMarker((shared / "marked.txt").u8string()))
		GTEST_SKIP() << "The file system can't carry the marker";
	File((received / "inside.txt").u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("private");
	File((staging / "unfinished.txt").u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("partial");
	File((base / "PrivateSend").u8string() + "File", File::WRITE, File::CREATE | File::TRUNCATE).write("sibling");
	const auto staged = ".DCPlusPlus-PrivateSend-" + pft::randomHex(16);
	File((shared / staged).u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("staged name");

	const auto junction = shared / "junction";
#ifdef _WIN32
	const auto command = "mklink /J \"" + junction.u8string() + "\" \"" + received.u8string() + "\" >NUL 2>&1";
	ASSERT_EQ(0, std::system(command.c_str()));
#else
	std::filesystem::create_directory_symlink(received, junction);
#endif
	ASSERT_TRUE(std::filesystem::exists(junction));
	const auto dir = [](const std::filesystem::path& p) { return p.u8string() + PATH_SEPARATOR_STR; };

	// The full check, for single paths.
	EXPECT_FALSE(pft::isPrivatePath((shared / "public.txt").u8string()));
	EXPECT_TRUE(pft::isPrivatePath((shared / "marked.txt").u8string()));
	EXPECT_TRUE(pft::isPrivatePath((shared / staged).u8string()));
	EXPECT_TRUE(pft::isPrivatePath((received / "inside.txt").u8string()));
	EXPECT_TRUE(pft::isPrivatePath((staging / "unfinished.txt").u8string()));
	EXPECT_FALSE(pft::isPrivatePath((base / "PrivateSendFile").u8string()));
	EXPECT_FALSE(pft::isPrivatePath(source));
	EXPECT_FALSE(pft::isPrivatePath((shared / "missing.txt").u8string()));
	EXPECT_FALSE(pft::isPrivatePath(dir(lookalike)));
	// Junctions into private storage are resolved, not compared by name.
	EXPECT_TRUE(pft::isPrivatePath((junction / "inside.txt").u8string()));
	EXPECT_TRUE(pft::isPrivatePath(dir(junction)));

	// Names only, no file system access.
	EXPECT_TRUE(pft::isPrivateLocation((received / "inside.txt").u8string()));
	EXPECT_TRUE(pft::isPrivateLocation((staging / "unfinished.txt").u8string()));
	EXPECT_FALSE(pft::isPrivateLocation((shared / "marked.txt").u8string()));
	EXPECT_FALSE(pft::isPrivateLocation((base / "PrivateSendFile").u8string()));
	EXPECT_TRUE(pft::hasPrivateMarker((shared / "marked.txt").u8string()));
	EXPECT_FALSE(pft::hasPrivateMarker((shared / "public.txt").u8string()));
	// The marker belongs to the file, so another name for it carries it too.
	std::filesystem::create_hard_link(shared / "marked.txt", base / "marked-alias.txt");
	EXPECT_TRUE(pft::hasPrivateMarker((base / "marked-alias.txt").u8string()));
	EXPECT_TRUE(pft::isPrivatePath((base / "marked-alias.txt").u8string()));

	const pft::PrivatePathScanner scanner;
	EXPECT_FALSE(scanner.isPrivateRoot(dir(shared)));
	EXPECT_TRUE(scanner.isPrivateRoot(dir(received)));
	EXPECT_TRUE(scanner.isPrivateRoot(dir(junction)));
	EXPECT_TRUE(scanner.isPrivateRoot(dir(base / "PrivateSend")));
	EXPECT_TRUE(scanner.isPrivateRoot(dir(staging)));

	EXPECT_TRUE(scanner.isPrivateDirectory(dir(received), "Received", false));
	EXPECT_TRUE(scanner.isPrivateDirectory(dir(staging), staging.filename().u8string(), false));
	EXPECT_TRUE(scanner.isPrivateDirectory(dir(junction), "junction", true));
	EXPECT_FALSE(scanner.isPrivateDirectory(dir(lookalike), "PrivateSend", false));
	EXPECT_FALSE(scanner.isPrivateDirectory(dir(shared / "plain"), "plain", false));

	EXPECT_FALSE(scanner.isPrivateFile((shared / "public.txt").u8string(), "public.txt", false));
	// A regular file's marker is checked when it is hashed, not by the scan.
	EXPECT_FALSE(scanner.isPrivateFile((shared / "marked.txt").u8string(), "marked.txt", false));
	EXPECT_TRUE(scanner.isPrivateFile((shared / staged).u8string(), staged, false));
	EXPECT_TRUE(scanner.isPrivateFile((received / "inside.txt").u8string(), "inside.txt", false));

	std::filesystem::remove(junction);
}

TEST_F(PrivateStorage, startup_removes_only_partial_files) {
	auto old = base / "PrivateSend" / "Pending" / pft::randomHex(16);
	auto saved = base / "PrivateSend" / "Received";
	std::filesystem::create_directories(old);
	std::filesystem::create_directories(saved);
	File((old / "old.txt").u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("partial");
	File((saved / "keep.txt").u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("complete");
	EXPECT_TRUE(pft::purgeUnfinished());
	EXPECT_FALSE(std::filesystem::exists(old));
	EXPECT_EQ("complete", File((saved / "keep.txt").u8string(), File::READ, File::OPEN).read());
	// Something that isn't one of ours is left alone, and reported.
	const auto stranger = base / "PrivateSend" / "Pending" / "not-ours";
	std::filesystem::create_directories(stranger);
	File((stranger / "keep.txt").u8string(), File::WRITE, File::CREATE | File::TRUNCATE).write("not ours");
	EXPECT_FALSE(pft::purgeUnfinished());
	EXPECT_EQ("not ours", File((stranger / "keep.txt").u8string(), File::READ, File::OPEN).read());
}

#ifndef _WIN32
TEST_F(PrivateStorage, receive_tree_is_owner_only_and_loose_permissions_are_reset) {
	const auto pending = base / "PrivateSend" / "Pending";
	std::filesystem::create_directories(pending);
	ASSERT_EQ(0, ::chmod((base / "PrivateSend").c_str(), 0777));
	ASSERT_EQ(0, ::chmod(pending.c_str(), 0755));
	auto file = pft::PrivateFile::createDestination(metadata);
	struct stat info {};
	for(const auto& directory : { base / "PrivateSend", pending }) {
		ASSERT_EQ(0, ::stat(directory.c_str(), &info)) << directory;
		EXPECT_EQ(0700u, info.st_mode & 07777) << directory;
	}
	size_t staging = 0;
	for(const auto& entry : std::filesystem::directory_iterator(pending)) {
		ASSERT_EQ(0, ::stat(entry.path().c_str(), &info));
		EXPECT_EQ(0700u, info.st_mode & 07777);
		++staging;
	}
	EXPECT_EQ(1u, staging);
}

TEST_F(PrivateStorage, descriptors_are_released_on_every_path) {
	const auto open = [] {
		size_t n = 0;
		for(const auto& entry : std::filesystem::directory_iterator("/proc/self/fd")) {
			(void)entry;
			++n;
		}
		return n;
	};
	const auto before = open();
	for(int round = 0; round < 3; ++round) {
		const auto name = std::to_string(round);
		{
			// Received and saved, then the other side of the copy to another file system.
			auto file = pft::PrivateFile::createDestination(metadata, (base / ("saved" + name)).u8string());
			file->write(0, "private bytes", 13);
			ASSERT_NO_THROW(file->verifyAndScan(metadata, [] { return false; }));
			file->publish();
		}
		{
			// Abandoned before and after the data arrived, and after a failed check.
			auto file = pft::PrivateFile::createDestination(metadata, (base / ("abandoned" + name)).u8string());
			file->write(0, "private bytes", 13);
		}
		{
			auto file = pft::PrivateFile::createDestination(metadata, (base / ("failed" + name)).u8string());
			file->write(0, "private bytes", 13);
			auto m = metadata;
			m.tth = std::string(39, 'A');
			EXPECT_THROW(file->verifyAndScan(m, [] { return false; }), FileException);
		}
		EXPECT_THROW(pft::PrivateFile::createDestination(metadata, (base / "saved0").u8string()), FileException);
		{
			auto file = pft::PrivateFile::openSource(source);
			file->hashes(file->size(), [] { return false; });
		}
		EXPECT_THROW(pft::PrivateFile::openSource((base / "missing").u8string()), FileException);
		EXPECT_TRUE(pft::purgeUnfinished());
	}
	EXPECT_EQ(before, open());
	EXPECT_EQ(0u, stagedFiles());
}

TEST_F(PrivateStorage, links_in_the_destination_folder_are_resolved_once) {
	const auto real = base / "real";
	std::filesystem::create_directory(real);
	std::filesystem::create_directory_symlink(real, base / "alias");
	const auto target = (base / "alias" / "saved.txt").u8string();
	auto file = pft::PrivateFile::createDestination(metadata, target);
	file->write(0, "private bytes", 13);
	ASSERT_NO_THROW(file->verifyAndScan(metadata, [] { return false; }));
	EXPECT_EQ(target, file->publish());
	EXPECT_EQ("private bytes", File((real / "saved.txt").u8string(), File::READ, File::OPEN).read());
	// A link where the file itself should go counts as taken, even when it leads nowhere.
	std::filesystem::create_symlink(base / "nowhere", base / "taken.txt");
	EXPECT_THROW(pft::PrivateFile::createDestination(metadata, (base / "taken.txt").u8string()), FileException);
	EXPECT_THROW(pft::PrivateFile::createDestination(metadata, "saved.txt"), FileException);
	EXPECT_THROW(pft::PrivateFile::createDestination(metadata, (base / "missing" / "saved.txt").u8string()), FileException);
}
#endif
#endif
