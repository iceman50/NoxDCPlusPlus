// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
//
// The .dcext2 package format and the life of a real plugin library: reading, installing, updating, starting,
// stopping and removing. The host API tests (testdcapi2api.cpp) use plugins that live inside the test program; these
// load a real shared library (plugin-dcapi2-fixture) the way the program loads any plugin, and make it misbehave.
#include "testbase.h"

#include <algorithm>
#include <chrono>
#include <climits>
#include <clocale>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <thread>

// A connection of a peer is made the way the connection tests make one: the functions of the manager and of the connection that
// the program itself calls are reached.
#define private public
#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/UserConnection.h>
#include <dcpp/connection/socket/BufferedSocket.h>
#undef private

#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/compress/Archive.h>
#include <dcpp/core/io/FsPath.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/version.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientListener.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/plugins/PluginHttp.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/PluginPackage.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

#include <dcapi2.hpp>

#include "pluginprobe.h"
#include "pluginui.h"
#include "pluginzip.h"

using namespace dcpp;
namespace fs = std::filesystem;

namespace {

const string fixtureId = "{15503cbe-b840-4ab8-bc95-2ebf2646afe7}";
const string otherId = "{0f1e2d3c-4b5a-4968-8776-655443322110}";

// ---- the fixture library and what can be done to its bytes ---------------------------------------------------------

fs::path executableDirectory() {
#ifdef _WIN32
	std::wstring path(32768, 0);
	path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
	return fs::path(path).parent_path();
#else
	return fs::canonical("/proc/self/exe").parent_path();
#endif
}

fs::path fixtureLibrary() {
#ifdef _WIN32
	return executableDirectory() / "plugin-dcapi2-fixture.dll";
#else
	return executableDirectory() / "plugin-dcapi2-fixture.so";
#endif
}

const char* binaryName() {
#ifdef _WIN32
	return "plugin.dll";
#else
	return "plugin.so";
#endif
}

const string& fixtureBinary() {
	static const string bytes = [] {
		const auto path = fixtureLibrary();
		if(!fs::exists(path)) throw std::runtime_error("the fixture library is missing: " + fromFsPath(path));
		return File(fromFsPath(path), File::READ, File::OPEN).read();
	}();
	return bytes;
}

/** The fixture with another UUID and another version in it (the same size, so nothing else moves). */
string patched(string binary, const string& uuid, const string& version) {
	const auto replaceAll = [&](const string& marker, const string& from, const string& to) {
		if(from.size() != to.size()) throw std::runtime_error("a patch must keep the size: " + to);
		size_t count = 0;
		for(auto at = binary.find(marker + from); at != string::npos; at = binary.find(marker + from, at + 1)) {
			binary.replace(at + marker.size(), to.size(), to);
			++count;
		}
		if(!count) throw std::runtime_error("the fixture has no marker " + marker);
	};
	replaceAll("@@FIXTURE-UUID@@", fixtureId, uuid);
	replaceAll("@@FIXTURE-VERSION@@", "1.0.0", version);
	return binary;
}

void setEnvironment(const char* name, const char* value) {
#ifdef _WIN32
	SetEnvironmentVariableA(name, value);
#else
	if(value) setenv(name, value, 1);
	else unsetenv(name);
#endif
}

/** Variables for the fixture that last as long as this object. */
struct Environment {
	vector<string> names;
	void set(const char* name, const char* value) { setEnvironment(name, value); names.push_back(name); }
	~Environment() { for(const auto& name: names) setEnvironment(name.c_str(), nullptr); }
};

const char* otherPlatform() {
	return string(PluginPackage::hostPlatform()) == "pe-arm64" ? "pe-x64" : "pe-arm64";
}

// ---- manifests and packages -------------------------------------------------------------------------------------

struct Options {
	string uuid = fixtureId;                    // what the manifest says
	string version = "1.0.0";
	string name = "Fixture";
	string capabilities = "chat.read chat.intercept";
	string extra;                               // other elements: Ui, Settings, Dependencies, Files ...
	string root = "dcext2";
	string apiVersion = "2.0";
	string binary = binaryName();               // the path of the binary in the package
	string platform = PluginPackage::hostPlatform();
	string binaryUuid, binaryVersion;           // what the binary reports, when that is not what the manifest says
};

string manifestText(const Options& o) {
	string capabilities;
	{
		std::istringstream names(o.capabilities);
		for(string name; names >> name; ) capabilities += "<Capability>" + name + "</Capability>";
	}
	return "<" + o.root + "><ApiVersion>" + o.apiVersion + "</ApiVersion><UUID>" + o.uuid + "</UUID><Name>" + o.name +
		"</Name><Version>" + o.version + "</Version><Author>The tests</Author><Description>A plugin of the tests.</Description>" +
		(capabilities.empty() ? string() : "<Capabilities>" + capabilities + "</Capabilities>") + o.extra +
		"<Plugin Platform=\"" + o.platform + "\">" + o.binary + "</Plugin></" + o.root + ">";
}

const char* const greetingSettings =
	"<Settings><Setting Key=\"greeting\" Type=\"string\" Label=\"Greeting\" Default=\"hello\"/></Settings>";

class StubUi : public PluginUiHost {
public:
	void pluginsChanged() override { }
	void notify(const string&, const string&) override { }
	void playSound(const string&) override { }
	void openLog(uint64_t, const string&, const string&, const string&) override { }
	void appendLog(uint64_t, int, const string&) override { }
	void closeLog(uint64_t) override { }
	bool post(std::function<void()>) override { return false; }
};

class Dcapi2Package : public testing::Test {
protected:
	void SetUp() override {
		// The libraries that failed to start or cannot be unloaded stay loaded, so their files cannot be deleted
		// while the program runs: what an earlier run left is removed here.
		static bool cleaned = false;
		const auto root = executableDirectory() / "dcapi2-package-tests";
		if(!cleaned) {
			cleaned = true;
			std::error_code ignored;
			fs::remove_all(root, ignored);
		}
		directory = root / std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
		fs::create_directories(directory);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = fromFsPath(directory) + "/";
		paths[Util::PATH_NOTEPAD] = fromFsPath(directory) + "/Notepad.txt";
		Util::initialize(paths);
		SettingsManager::newInstance();
		LogManager::newInstance();
		TimerManager::newInstance();
		SearchManager::newInstance();
		ClientManager::newInstance();
		QueueManager::newInstance();
		PluginManager::newInstance();
		manager = PluginManager::getInstance();
	}

	void TearDown() override {
		stopManager();
		QueueManager::deleteInstance();
		ClientManager::deleteInstance();
		SearchManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		std::error_code ignored;
		fs::remove_all(directory, ignored);
	}

	void stopManager() {
		if(PluginManager::getInstance()) PluginManager::deleteInstance();
		manager = nullptr;
	}

	/** Quit and start the program again: the plugins start from the registry. */
	void restart() {
		stopManager();
		PluginManager::newInstance();
		manager = PluginManager::getInstance();
		manager->loadPlugins(nullptr);
	}

	/** Quit, put `text` in the place of the registry (the program writes its own on the way out, so this is done after
	it quit), and start the program again. */
	void restartWithRegistry(const string& text) {
		stopManager();
		File(fromFsPath(directory / "Plugins2.xml"), File::WRITE, File::CREATE | File::TRUNCATE).write(text);
		PluginManager::newInstance();
		manager = PluginManager::getInstance();
		manager->loadPlugins(nullptr);
	}

	string write(const string& name, const vector<std::pair<string, string>>& files, uint32_t attributes = 0) {
		return writeTestZip(fromFsPath(directory / name), files, attributes);
	}

	/** A package of the fixture library. */
	string fixturePackage(const Options& o = Options(), const string& name = "fixture.dcext2",
		const vector<std::pair<string, string>>& more = {})
	{
		vector<std::pair<string, string>> files { { "info.xml", manifestText(o) },
			{ o.binary, patched(fixtureBinary(), o.binaryUuid.empty() ? o.uuid : o.binaryUuid,
				o.binaryVersion.empty() ? o.version : o.binaryVersion) } };
		files.insert(files.end(), more.begin(), more.end());
		return write(name, files);
	}

	/** Read a package and install it with everything it asks for. */
	void install(const string& package) {
		const auto info = manager->inspect(package);
		manager->install(info, info.requested);
	}

	fs::path dataDirectory(const string& uuid) const { return directory / "Plugins2" / uuid / "data"; }

	vector<string> logLines(const string& uuid) const {
		vector<string> lines;
		std::ifstream input(dataDirectory(uuid) / "events.log", std::ios::binary);
		for(string line; std::getline(input, line); ) {
			if(!line.empty() && line.back() == '\r') line.pop_back();
			lines.push_back(line);
		}
		return lines;
	}

	static size_t count(const vector<string>& lines, const string& line) {
		return static_cast<size_t>(std::count(lines.begin(), lines.end(), line));
	}

	static bool has(const vector<string>& lines, const string& line) { return count(lines, line) != 0; }

	/** What a plugin does on its dispatcher thread shows up in its log a moment later. */
	bool waitForLine(const string& uuid, const string& line, int milliseconds = 5000) const {
		for(int waited = 0; waited <= milliseconds; waited += 5) {
			if(has(logLines(uuid), line)) return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return false;
	}

	string registryText() const {
		const auto file = fromFsPath(directory / "Plugins2.xml");
		return File::getSize(file) < 0 ? string() : File(file, File::READ, File::OPEN).read();
	}

	fs::path directory;
	PluginManager* manager = nullptr;
	StubUi stubUi;
};

class Dcapi2Lifecycle : public Dcapi2Package { };

} // namespace

// ---- names and archives ------------------------------------------------------------------------------------------

TEST_F(Dcapi2Package, PackageNamesRejectWindowsAliasesAndTraversal) {
	for(const string path: { "../x", "/x", "C:/x", "a//b", "a/./b", "a\\b", "a:stream", "CON.txt", "a/NUL", "a.", "a ", "a/LPT1.txt" })
		EXPECT_FALSE(Archive::isPackagePath(path)) << path;
	EXPECT_FALSE(Archive::isPackagePath(string("a\0b", 3)));
	EXPECT_TRUE(Archive::isPackagePath("assets/icon.ico"));
}

TEST_F(Dcapi2Package, ArchiveInventoryRejectsDuplicatesSymlinksAndLimits) {
	const auto duplicate = write("duplicate.zip", { { "a", "1" }, { "A", "2" } });
	EXPECT_THROW(Archive(duplicate).packageEntries(10, 100, 100), Exception);
	const auto symlink = write("symlink.zip", { { "link", "target" } }, 0120777u << 16);
	EXPECT_THROW(Archive(symlink).packageEntries(10, 100, 100), Exception);
	const auto conflict = write("conflict.zip", { { "a", "1" }, { "a/b", "2" } });
	EXPECT_THROW(Archive(conflict).packageEntries(10, 100, 100), Exception);
	const auto normal = write("normal.zip", { { "a", "123" }, { "b", "456" } });
	EXPECT_THROW(Archive(normal).packageEntries(1, 100, 100), Exception);
	EXPECT_THROW(Archive(normal).packageEntries(10, 2, 100), Exception);
	EXPECT_THROW(Archive(normal).packageEntries(10, 100, 5), Exception);
	EXPECT_EQ(2u, Archive(normal).packageEntries(10, 100, 100).size());
}

TEST_F(Dcapi2Package, TheTaggerRejectsOutOfBoundsAndReversedRanges) {
	Tagger tagger(string("abc"));
	tagger.addTag(4, 5, "b", "");
	tagger.addTag(2, 1, "b", "");
	tagger.replaceText(8, 9, "x");
	tagger.replaceText(2, 1, "x");
	string temporary;
	EXPECT_EQ("abc", tagger.merge(temporary));
}

// ---- the manifest -----------------------------------------------------------------------------------------------

TEST_F(Dcapi2Package, AManifestIsReadIntoWhatTheUserIsAskedToApprove) {
	const auto platform = string(PluginPackage::hostPlatform());
	const string text =
		"<dcext2>"
		"<ApiVersion>2.0</ApiVersion><UUID>{15503CBE-B840-4AB8-BC95-2EBF2646AFE7}</UUID>"
		"<Name>Everything</Name><Version>1.2.3.4</Version><Author>A. Author</Author>"
		"<Description>Does things.</Description><Website>https://example.com/plugin</Website><Ui>required</Ui>"
		"<Capabilities><Capability>chat.read</Capability><Capability>http</Capability><Capability>queue.read</Capability>"
		"<Capability>chat.read</Capability></Capabilities>"
		"<HttpHosts><Host>API.Example.COM</Host><Host>api.example.com</Host><Host>cdn.example.com</Host></HttpHosts>"
		"<Dependencies><Plugin>{AAAAAAAA-BBBB-4CCC-8DDD-EEEEEEEEEEEE}</Plugin><Plugin>{15503cbe-b840-4ab8-bc95-2ebf2646afe7}</Plugin></Dependencies>"
		"<Settings>"
		"<Setting Key=\"enabled\" Type=\"bool\" Label=\"Enabled\" Default=\"1\"/>"
		"<Setting Key=\"limit\" Type=\"int\" Label=\"Limit\" Help=\"How many\" Default=\"10\" Min=\"1\" Max=\"100\"/>"
		"<Setting Key=\"mode\" Type=\"choice\" Label=\"Mode\" Default=\"b\"><Choice Value=\"a\" Label=\"First\"/><Choice Value=\"b\"/></Setting>"
		"<Setting Key=\"name\" Type=\"string\"/>"
		"<Setting Key=\"folder\" Type=\"path\"/>"
		"<Setting Key=\"secret\" Type=\"password\"/>"
		"</Settings>"
		"<Plugin Platform=\"pe-x64\">x64/plugin.dll</Plugin><Plugin Platform=\"pe-arm64\">arm64/plugin.dll</Plugin>"
		"<Plugin Platform=\"elf-x64\">x64/plugin.so</Plugin><Plugin Platform=\"elf-arm64\">arm64/plugin.so</Plugin>"
		"<Files><File>assets/a.txt</File><File Platform=\"pe-x64\">pe/b.txt</File><File Platform=\"elf-x64\">elf/b.txt</File>"
		"<File Platform=\"pe-arm64\">pe-arm/b.txt</File><File Platform=\"elf-arm64\">elf-arm/b.txt</File></Files>"
		"</dcext2>";
	const auto info = PluginPackage::parseManifest(text, "everything.dcext2");
	EXPECT_EQ("{15503cbe-b840-4ab8-bc95-2ebf2646afe7}", info.uuid) << "the UUID is kept in lower case";
	EXPECT_EQ("Everything", info.name);
	EXPECT_EQ("1.2.3.4", info.version);
	EXPECT_EQ("A. Author", info.author);
	EXPECT_EQ("Does things.", info.description);
	EXPECT_EQ("https://example.com/plugin", info.website);
	EXPECT_EQ("required", info.ui);
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_HTTP | DCAPI2_CAP_QUEUE_READ, info.requested);
	EXPECT_EQ((vector<string> { "api.example.com", "cdn.example.com" }), info.httpHosts) << "lower case, each once";
	EXPECT_EQ((vector<string> { "{aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee}" }), info.dependencies) << "a plugin does not depend on itself";

	ASSERT_EQ(6u, info.settings.size());
	EXPECT_EQ("enabled", info.settings[0].key);
	EXPECT_EQ("bool", info.settings[0].type);
	EXPECT_TRUE(info.settings[0].hasDefault);
	EXPECT_EQ("1", info.settings[0].defaultValue);
	EXPECT_TRUE(info.settings[1].hasRange);
	EXPECT_EQ(1, info.settings[1].min);
	EXPECT_EQ(100, info.settings[1].max);
	EXPECT_EQ("How many", info.settings[1].help);
	ASSERT_EQ(2u, info.settings[2].choices.size());
	EXPECT_EQ("First", info.settings[2].choices[0].second);
	EXPECT_EQ("b", info.settings[2].choices[1].second) << "a choice without a label shows its value";
	EXPECT_EQ("name", info.settings[3].label) << "a setting without a label shows its key";
	EXPECT_TRUE(info.settings[3].hasDefault) << "an empty default is a default for text";
	EXPECT_EQ("path", info.settings[4].type);
	EXPECT_EQ("password", info.settings[5].type);

	const string binaryHere = platform == "pe-x64" ? "x64/plugin.dll" : platform == "pe-arm64" ? "arm64/plugin.dll" :
		platform == "elf-x64" ? "x64/plugin.so" : "arm64/plugin.so";
	EXPECT_EQ(binaryHere, info.binary) << "the binary of this platform";
	ASSERT_EQ(2u, info.files.size()) << "the files of this platform and the files of all";
	EXPECT_EQ("assets/a.txt", info.files[0]);
	EXPECT_EQ(platform == "pe-x64" ? "pe/b.txt" : platform == "pe-arm64" ? "pe-arm/b.txt" :
		platform == "elf-x64" ? "elf/b.txt" : "elf-arm/b.txt", info.files[1]);

	// What is left out gets its default.
	Options minimal;
	minimal.capabilities.clear();
	const auto plain = PluginPackage::parseManifest(manifestText(minimal), "plain.dcext2");
	EXPECT_EQ("optional", plain.ui);
	EXPECT_EQ(0u, plain.requested);
	EXPECT_TRUE(plain.httpHosts.empty());
	EXPECT_TRUE(plain.settings.empty());
	EXPECT_TRUE(plain.files.empty());
}

TEST_F(Dcapi2Package, ManifestsThatBreakTheRulesAreRefused) {
	struct Broken { const char* what; std::function<void(Options&)> change; };
	const auto setting = [](const string& attributes, const string& inside = string()) {
		return "<Settings><Setting " + attributes + ">" + inside + "</Setting></Settings>";
	};
	const auto hosts = [](const string& host) { return "<HttpHosts><Host>" + host + "</Host></HttpHosts>"; };
	string tooManyHosts = "<HttpHosts>", tooManyDependencies = "<Dependencies>", tooManySettings = "<Settings>";
	for(int i = 0; i < 33; ++i) {
		tooManyHosts += "<Host>host" + std::to_string(i) + ".example.com</Host>";
		char id[64];
		snprintf(id, sizeof(id), "<Plugin>{00000000-0000-4000-8000-%012d}</Plugin>", i + 1);
		tooManyDependencies += id;
	}
	for(int i = 0; i < 65; ++i) tooManySettings += "<Setting Key=\"key" + std::to_string(i) + "\" Type=\"bool\"/>";
	tooManyHosts += "</HttpHosts>";
	tooManyDependencies += "</Dependencies>";
	tooManySettings += "</Settings>";

	const vector<Broken> broken {
		{ "the root of the old format", [](Options& o) { o.root = "dcext"; } },
		{ "an API of another major version", [](Options& o) { o.apiVersion = "1.0"; } },
		{ "an API that is not there yet", [](Options& o) { o.apiVersion = "3.0"; } },
		{ "a newer minor version of the API", [](Options& o) { o.apiVersion = "2.1"; } },
		{ "an API version without a dot", [](Options& o) { o.apiVersion = "2"; } },
		{ "an API version that is text", [](Options& o) { o.apiVersion = "two.zero"; } },
		{ "a negative minor version", [](Options& o) { o.apiVersion = "2.-1"; } },
		{ "an empty API version", [](Options& o) { o.apiVersion = ""; } },
		{ "a repeated element", [](Options& o) { o.extra = "<ApiVersion>2.0</ApiVersion>"; } },
		{ "a UUID without braces", [](Options& o) { o.uuid = "15503cbe-b840-4ab8-bc95-2ebf2646afe7"; } },
		{ "a UUID with a letter that is not a digit", [](Options& o) { o.uuid = "{g5503cbe-b840-4ab8-bc95-2ebf2646afe7}"; } },
		{ "a UUID that is too short", [](Options& o) { o.uuid = "{15503cbe-b840-4ab8-bc95-2ebf2646afe}"; } },
		{ "an empty name", [](Options& o) { o.name = ""; } },
		{ "a name that is too long", [](Options& o) { o.name = string(101, 'n'); } },
		{ "a version with letters", [](Options& o) { o.version = "1.0-beta"; } },
		{ "a version with five parts", [](Options& o) { o.version = "1.2.3.4.5"; } },
		{ "an empty version", [](Options& o) { o.version = ""; } },
		{ "a version with an empty part", [](Options& o) { o.version = "1..2"; } },
		{ "a version part that is too long", [](Options& o) { o.version = "1.0000000000"; } },
		{ "a version with a decimal comma", [](Options& o) { o.version = "1,5"; } },
		{ "a capability nobody knows", [](Options& o) { o.capabilities = "chat.read chat.everything"; } },
		{ "a capability in the wrong case", [](Options& o) { o.capabilities = "Chat.Read"; } },
		{ "the http capability without hosts", [](Options& o) { o.capabilities = "http"; } },
		{ "a Ui that is neither", [](Options& o) { o.extra = "<Ui>maybe</Ui>"; } },
		{ "a website that is not http", [](Options& o) { o.extra = "<Website>javascript:alert(1)</Website>"; } },
		{ "a website with another scheme", [](Options& o) { o.extra = "<Website>ftp://example.com/</Website>"; } },
		{ "a website with a user name", [](Options& o) { o.extra = "<Website>https://user@example.com/</Website>"; } },
		{ "a website that breaks out of an attribute", [](Options& o) { o.extra = "<Website>https://example.com/&quot;&gt;&lt;b&gt;</Website>"; } },
		{ "a website with a space", [](Options& o) { o.extra = "<Website>https://example.com/a b</Website>"; } },
		{ "a website that is too long", [](Options& o) { o.extra = "<Website>https://example.com/" + string(481, 'a') + "</Website>"; } },
		{ "a name with a line break", [](Options& o) { o.name = "two&#10;lines"; } },
		{ "a name with a tab", [](Options& o) { o.name = "a&#9;b"; } },
		{ "a name with a control character of the second block", [](Options& o) { o.name = "a&#x85;b"; } },
		{ "a name that turns the text around", [](Options& o) { o.name = "Plugin&#x202E;gnp.exe"; } },
		{ "a name of 101 characters that are not ASCII", [](Options& o) {
			o.name.clear();
			for(int i = 0; i < 101; ++i) o.name += "&#x20AC;"; } },
		{ "a setting label with a line break", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"bool\" Label=\"two&#10;lines\""); } },
		{ "a setting label that turns the text around", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"bool\" Label=\"&#x202E;x\""); } },
		{ "a choice label with a control character", [&](Options& o) {
			o.extra = setting("Key=\"a\" Type=\"choice\"", "<Choice Value=\"x\" Label=\"a&#x85;b\"/>"); } },
		{ "a host with a space", [&](Options& o) { o.capabilities = "http"; o.extra = hosts("a b.example.com"); } },
		{ "a host with a path", [&](Options& o) { o.capabilities = "http"; o.extra = hosts("example.com/path"); } },
		{ "a host with a port", [&](Options& o) { o.capabilities = "http"; o.extra = hosts("example.com:8443"); } },
		{ "a host that begins with a dot", [&](Options& o) { o.capabilities = "http"; o.extra = hosts(".example.com"); } },
		{ "a host that ends with a dot", [&](Options& o) { o.capabilities = "http"; o.extra = hosts("example.com."); } },
		{ "a host that begins with a hyphen", [&](Options& o) { o.capabilities = "http"; o.extra = hosts("-example.com"); } },
		{ "a host that is a user and a host", [&](Options& o) { o.capabilities = "http"; o.extra = hosts("user@example.com"); } },
		{ "an empty host", [&](Options& o) { o.capabilities = "http"; o.extra = hosts(""); } },
		{ "more than 32 hosts", [&](Options& o) { o.capabilities = "http"; o.extra = tooManyHosts; } },
		{ "a dependency that is not a UUID", [](Options& o) { o.extra = "<Dependencies><Plugin>nonsense</Plugin></Dependencies>"; } },
		{ "more than 32 dependencies", [&](Options& o) { o.extra = tooManyDependencies; } },
		{ "a setting with a key that is not allowed", [&](Options& o) { o.extra = setting("Key=\"Bad Key\" Type=\"bool\""); } },
		{ "a setting with an empty key", [&](Options& o) { o.extra = setting("Key=\"\" Type=\"bool\""); } },
		{ "a setting key that is too long", [&](Options& o) { o.extra = setting("Key=\"" + string(65, 'k') + "\" Type=\"bool\""); } },
		{ "a repeated setting key", [](Options& o) {
			o.extra = "<Settings><Setting Key=\"a\" Type=\"bool\"/><Setting Key=\"a\" Type=\"int\"/></Settings>"; } },
		{ "more than 64 settings", [&](Options& o) { o.extra = tooManySettings; } },
		{ "a setting of an unknown type", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"float\""); } },
		{ "a setting without a type", [&](Options& o) { o.extra = setting("Key=\"a\""); } },
		{ "an int with an inverted range", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"int\" Min=\"5\" Max=\"1\""); } },
		{ "an int with half a range", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"int\" Min=\"5\""); } },
		{ "an int default outside its range", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"int\" Min=\"1\" Max=\"10\" Default=\"500\""); } },
		{ "an int default that is text", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"int\" Default=\"many\""); } },
		{ "a bool default that is neither", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"bool\" Default=\"maybe\""); } },
		{ "a choice without choices", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"choice\""); } },
		{ "a choice that has no value", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"choice\"", "<Choice Label=\"x\"/>"); } },
		{ "choices on a text setting", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"string\"", "<Choice Value=\"x\"/>"); } },
		{ "a help text that is too long", [&](Options& o) { o.extra = setting("Key=\"a\" Type=\"bool\" Help=\"" + string(1001, 'h') + "\""); } },
		{ "a platform that does not exist", [](Options& o) { o.platform = "pe-x86"; } },
		{ "no binary for this platform", [](Options& o) { o.platform = otherPlatform(); } },
		{ "two binaries for this platform", [](Options& o) {
			o.extra = string("<Plugin Platform=\"") + PluginPackage::hostPlatform() + "\">other.bin</Plugin>"; } },
		{ "a file for a platform that does not exist", [](Options& o) { o.extra = "<Files><File Platform=\"beos\">a</File></Files>"; } },
	};
	for(const auto& item: broken) {
		SCOPED_TRACE(item.what);
		Options options;
		item.change(options);
		EXPECT_THROW(PluginPackage::parseManifest(manifestText(options), "broken.dcext2"), Exception) << item.what;
	}
	EXPECT_THROW(PluginPackage::parseManifest("", "empty.dcext2"), Exception);
	EXPECT_THROW(PluginPackage::parseManifest("this is not XML <<<", "text.dcext2"), Exception);
	EXPECT_THROW(PluginPackage::parseManifest("<dcext2><ApiVersion>2.0</ApiVersion>", "cut.dcext2"), Exception);

	// And each of them fixed is fine: the list above refuses for the reason it names and no other.
	Options fine;
	const auto whole = manifestText(fine);
	EXPECT_NO_THROW(PluginPackage::parseManifest(whole, "fine.dcext2"));
	EXPECT_THROW(PluginPackage::parseManifest(whole.substr(0, whole.rfind("</")), "cut.dcext2"), Exception);
}

TEST_F(Dcapi2Package, TextsOfTheManifestAreCountedInCharactersAndTheBlanksAroundThemAreNotPartOfThem) {
	const auto parse = [](const string& text) { return PluginPackage::parseManifest(text, "texts.dcext2"); };
	const auto with = [](string text, const string& from, const string& to) {
		const auto at = text.find(from);
		EXPECT_NE(string::npos, at) << from;
		if(at != string::npos) text.replace(at, from.size(), to);
		return text;
	};
	const auto plain = manifestText(Options());

	// An element written on several lines: what is around the text is not the text.
	auto info = parse(with(with(plain, "<Name>Fixture</Name>", "<Name>\n\t\tFixture\n\t</Name>"),
		"<Author>The tests</Author>", "<Author>  The tests\n</Author>"));
	EXPECT_EQ("Fixture", info.name);
	EXPECT_EQ("The tests", info.author);
	info = parse(with(plain, "<Description>A plugin of the tests.</Description>", "<Description>\n\tLine one.\n\tLine two.\n</Description>"));
	EXPECT_EQ("Line one.\n\tLine two.", info.description) << "a description keeps its own lines";
	EXPECT_THROW(parse(with(plain, "<Name>Fixture</Name>", "<Name>Fix\nture</Name>")), Exception) << "inside a name there is no line break";
	EXPECT_THROW(parse(with(plain, "<Name>Fixture</Name>", "<Name>   </Name>")), Exception) << "nothing but blanks is no name";

	// The limits are in characters, as the schema says: a name of 100 euro signs is 300 bytes.
	string euros;
	for(int i = 0; i < 100; ++i) euros += "&#x20AC;";
	info = parse(with(plain, "<Name>Fixture</Name>", "<Name>" + euros + "</Name>"));
	EXPECT_EQ(300u, info.name.size());
	EXPECT_THROW(parse(with(plain, "<Name>Fixture</Name>", "<Name>" + euros + "&#x20AC;</Name>")), Exception);
	EXPECT_NO_THROW(parse(with(plain, "<Author>The tests</Author>", "<Author>" + euros + euros + "</Author>")));
	EXPECT_THROW(parse(with(plain, "<Author>The tests</Author>", "<Author>" + euros + euros + "&#x20AC;</Author>")), Exception);

	// A description is for reading, so it cannot hide text or turn it around either.
	for(const string bad: { "a&#x85;b", "a&#x2028;b", "a&#x202E;b", "a&#x2066;b" }) {
		EXPECT_THROW(parse(with(plain, "<Description>A plugin of the tests.</Description>", "<Description>" + bad + "</Description>")), Exception) << bad;
		EXPECT_THROW(parse(with(plain, "<Author>The tests</Author>", "<Author>" + bad + "</Author>")), Exception) << bad;
	}

	// A website as it is written in a page, and one that has to be written with care.
	info = parse(with(plain, "<Description>", "<Website>HTTPS://Example.com:8443/a/b?c=d&amp;e=f#g</Website><Description>"));
	EXPECT_EQ("HTTPS://Example.com:8443/a/b?c=d&e=f#g", info.website);
	info = parse(with(plain, "<Description>", "<Website>\n\thttps://example.com/\n</Website><Description>"));
	EXPECT_EQ("https://example.com/", info.website);
}

class Dcapi2NumericLocale : public Dcapi2Package, public testing::WithParamInterface<const char*> { };

TEST_P(Dcapi2NumericLocale, ManifestsAreReadTheSameInEveryNumericLocale) {
	// setlocale changes process state; restore it even if an assertion fails.
	struct RestoreLocale {
		string previous = std::setlocale(LC_NUMERIC, nullptr);
		~RestoreLocale() { std::setlocale(LC_NUMERIC, previous.c_str()); }
	} restore;
	if(!std::setlocale(LC_NUMERIC, GetParam())) GTEST_SKIP() << "Locale unavailable: " << GetParam();
	SCOPED_TRACE(GetParam());
	const string active = std::setlocale(LC_NUMERIC, nullptr);
	for(const string version: { "0.3", "1", "1.25", "10.20.30.40", "0.0.1" }) {
		SCOPED_TRACE(version);
		Options options;
		options.version = version;
		const auto info = PluginPackage::parseManifest(manifestText(options), "locale.dcext2");
		EXPECT_EQ(version, info.version);
	}
	for(const string version: { "", "0,5", "0.5junk", "0.5.1.2.3", "nan", "inf", "-1", "1e9", "1e-9" }) {
		SCOPED_TRACE(version);
		Options options;
		options.version = version;
		EXPECT_THROW(PluginPackage::parseManifest(manifestText(options), "locale.dcext2"), Exception);
	}
	for(const string api: { "2,0", "2.00x", "2.0.0" }) {
		SCOPED_TRACE(api);
		Options options;
		options.apiVersion = api;
		EXPECT_THROW(PluginPackage::parseManifest(manifestText(options), "locale.dcext2"), Exception);
	}
	EXPECT_EQ(0, comparePluginVersions("1.5", "1.5.0"));
	EXPECT_EQ(-1, comparePluginVersions("1.5", "1.10"));
	EXPECT_EQ(active, std::setlocale(LC_NUMERIC, nullptr));
}

INSTANTIATE_TEST_SUITE_P(NumericLocales, Dcapi2NumericLocale, testing::Values(
#ifdef _WIN32
	"C", "English_United States.1252", "German_Germany.1252", "French_France.1252", "Polish_Poland.1250"
#else
	"C", "en_US.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8", "pl_PL.UTF-8"
#endif
));

// ---- reading a package -------------------------------------------------------------------------------------------

TEST_F(Dcapi2Package, ReadingAPackageHashesTheBinaryAndTheFilesAreWrittenBelowAFolder) {
	EXPECT_EQ("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", PluginPackage::sha256Hex("abc", 3));
	EXPECT_EQ("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", PluginPackage::sha256Hex("", 0));
	const auto abc = fromFsPath(directory / "abc.txt");
	File(abc, File::WRITE, File::CREATE | File::TRUNCATE).write(string("abc"));
	EXPECT_EQ("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", PluginPackage::sha256FileHex(abc));

	Options options;
	options.binary = string("bin/") + binaryName();
	options.extra = "<Files><File>assets/x.txt</File><File>readme.txt</File></Files>";
	const auto path = write("layout.dcext2", { { "info.xml", manifestText(options) }, { options.binary, "BINARY" },
		{ "assets/x.txt", "X" }, { "readme.txt", "R" }, { "unlisted.txt", "not installed" } });
	const auto info = PluginPackage::read(path);
	EXPECT_EQ(path, info.path);
	EXPECT_EQ(manifestText(options), info.manifest);
	EXPECT_EQ(PluginPackage::sha256Hex("BINARY", 6), info.sha256);
	EXPECT_EQ(6u, info.binarySize);
	EXPECT_EQ(options.binary, info.binary);
	ASSERT_EQ(2u, info.files.size());
	ASSERT_NE(nullptr, info.contents);

	const auto folder = fromFsPath(directory / "installed");
	PluginPackage::writeFiles(info, folder);
	const auto in = [&](const string& relative) { return File(fromFsPath(directory / "installed" / relative), File::READ, File::OPEN).read(); };
	EXPECT_EQ("BINARY", in(binaryName())) << "the binary goes to the top, by its file name";
	EXPECT_EQ("X", in("assets/x.txt"));
	EXPECT_EQ("R", in("readme.txt"));
	EXPECT_FALSE(fs::exists(directory / "installed" / "bin")) << "no folder of the package for the binary";
	EXPECT_FALSE(fs::exists(directory / "installed" / "unlisted.txt")) << "what the manifest does not list is not installed";
	EXPECT_NO_THROW(PluginPackage::writeFiles(info, folder)) << "files that are there with the same bytes are left alone";
	File(fromFsPath(directory / "installed" / "readme.txt"), File::WRITE, File::CREATE | File::TRUNCATE).write(string("changed"));
	EXPECT_NO_THROW(PluginPackage::writeFiles(info, folder));
	EXPECT_EQ("R", in("readme.txt")) << "files with other bytes are replaced";

	PluginPackageInfo unread;
	EXPECT_THROW(PluginPackage::writeFiles(unread, folder), Exception);
}

TEST_F(Dcapi2Package, PackagesNeedTheirBinaryTheirFilesAndAnHonestLayout) {
	const auto manifest = [](const std::function<void(Options&)>& change = nullptr) {
		Options options;
		if(change) change(options);
		return manifestText(options);
	};
	const string binary = binaryName();
	EXPECT_NO_THROW(PluginPackage::read(write("good.dcext2", { { "info.xml", manifest() }, { binary, "BINARY" } })));

	struct Case { const char* what; vector<std::pair<string, string>> files; uint32_t attributes; };
	const vector<Case> cases {
		{ "no manifest", { { binary, "BINARY" } }, 0 },
		{ "no binary", { { "info.xml", manifest() } }, 0 },
		{ "an empty binary", { { "info.xml", manifest() }, { binary, "" } }, 0 },
		{ "a file that is listed and missing", { { "info.xml", manifest([](Options& o) { o.extra = "<Files><File>missing.txt</File></Files>"; }) },
			{ binary, "BINARY" } }, 0 },
		{ "a file that is listed twice", { { "info.xml", manifest([](Options& o) { o.extra = "<Files><File>a.txt</File><File>a.txt</File></Files>"; }) },
			{ binary, "BINARY" }, { "a.txt", "A" } }, 0 },
		{ "a binary that leaves the package", { { "info.xml", manifest([](Options& o) { o.binary = "../outside.dll"; }) }, { binary, "BINARY" } }, 0 },
		{ "a binary with an absolute path", { { "info.xml", manifest([](Options& o) { o.binary = "/outside.dll"; }) }, { binary, "BINARY" } }, 0 },
		{ "a binary on a drive", { { "info.xml", manifest([](Options& o) { o.binary = "C:/outside.dll"; }) }, { binary, "BINARY" } }, 0 },
		{ "a file that leaves the package", { { "info.xml", manifest([](Options& o) { o.extra = "<Files><File>../x</File></Files>"; }) },
			{ binary, "BINARY" } }, 0 },
		{ "a file with a name Windows reads as a device", { { "info.xml", manifest([](Options& o) { o.extra = "<Files><File>aux.txt</File></Files>"; }) },
			{ binary, "BINARY" }, { "aux.txt", "A" } }, 0 },
		{ "a file that would land on the binary", { { "info.xml", manifest([](Options& o) { o.binary = "x64/plugin.bin"; o.extra = "<Files><File>plugin.bin</File></Files>"; }) },
			{ "x64/plugin.bin", "BINARY" }, { "plugin.bin", "OTHER" } }, 0 },
		{ "a file that differs from the binary only in case", { { "info.xml", manifest([](Options& o) { o.binary = "x64/plugin.bin"; o.extra = "<Files><File>PLUGIN.BIN</File></Files>"; }) },
			{ "x64/plugin.bin", "BINARY" }, { "PLUGIN.BIN", "OTHER" } }, 0 },
		{ "a file where a folder is needed", { { "info.xml", manifest([](Options& o) { o.extra = "<Files><File>a</File><File>a/b</File></Files>"; }) },
			{ binary, "BINARY" }, { "a", "1" }, { "a/b", "2" } }, 0 },
		{ "a binary where a folder is needed", { { "info.xml", manifest([](Options& o) { o.extra = "<Files><File>" + string(binaryName()) + "/inside</File></Files>"; }) },
			{ binary, "BINARY" }, { binary + "/inside", "2" } }, 0 },
		{ "entries that differ only in case", { { "info.xml", manifest() }, { binary, "BINARY" }, { "A", "1" }, { "a", "2" } }, 0 },
		{ "entries that are links", { { "info.xml", manifest() }, { binary, "BINARY" } }, 0120777u << 16 },
	};
	int index = 0;
	for(const auto& item: cases) {
		SCOPED_TRACE(item.what);
		const auto path = write("case" + std::to_string(index++) + ".dcext2", item.files, item.attributes);
		EXPECT_THROW(PluginPackage::read(path), Exception) << item.what;
	}

	// A manifest that is too large is refused before it is parsed.
	Options large;
	large.extra = "<!-- " + string(300 * 1024, 'x') + " -->";
	EXPECT_THROW(PluginPackage::read(write("large.dcext2", { { "info.xml", manifestText(large) }, { binary, "BINARY" } })), Exception);
	// Nothing at all, or something that is not an archive.
	EXPECT_THROW(PluginPackage::read(fromFsPath(directory / "missing.dcext2")), Exception);
	File(fromFsPath(directory / "text.dcext2"), File::WRITE, File::CREATE | File::TRUNCATE).write(string("this is not a zip file"));
	EXPECT_THROW(PluginPackage::read(fromFsPath(directory / "text.dcext2")), Exception);
	// The old format's root element is not accepted, and neither is a package that names no binary of this platform.
	EXPECT_THROW(PluginPackage::read(write("old.dcext", { { "info.xml", manifest([](Options& o) { o.root = "dcext"; }) }, { binary, "BINARY" } })), Exception);
	EXPECT_THROW(PluginPackage::read(write("other.dcext2", { { "info.xml", manifest([](Options& o) { o.platform = otherPlatform(); }) }, { binary, "BINARY" } })), Exception);
}

TEST_F(Dcapi2Package, ThePackageOfAnotherPluginCannotReuseTheFilesOfAnEarlierOne) {
	const auto first = manager->inspect(fixturePackage());
	EXPECT_THROW(manager->inspect(write("missing.dcext2", { { "info.xml", manifestText(Options()) } })), Exception);
	Options traversal;
	traversal.uuid = "{../escaped}";
	EXPECT_THROW(manager->inspect(write("traversal.dcext2", { { "info.xml", manifestText(traversal) }, { binaryName(), "marker" } })), Exception);
	Options outside;
	outside.binary = "../outside.dll";
	EXPECT_THROW(manager->inspect(write("path.dcext2", { { "info.xml", manifestText(outside) } })), Exception);
	auto changed = first;
	changed.uuid = "changed";
	EXPECT_THROW(manager->install(changed, changed.requested), Exception);
	PluginPackageInfo unread;
	EXPECT_THROW(manager->install(unread, 0), Exception);
	EXPECT_FALSE(fs::exists(directory / "escaped"));
	EXPECT_TRUE(manager->getPluginList().empty());
}

// ---- HTTP addresses ----------------------------------------------------------------------------------------------

TEST_F(Dcapi2Package, TheAddressesOfPluginsMustBeSecureAndPlain) {
	for(const string url: { "http://example.test/", "file:///tmp/a", "https://user:secret@example.test/", "https://@example.test/",
		"https:///", "https://example.test/\r\nInjected: x", "https://example.test/#fragment", "https://example.test\\evil/",
		"https://example.test:8443/", "https://example.test:80/", "https://exa mple.test/", "", "ftp://example.test/" })
		EXPECT_FALSE(PluginHttp::validUrl(url)) << url;
	EXPECT_FALSE(PluginHttp::validUrl("https://example.test/" + string(2100, 'a')));
	EXPECT_TRUE(PluginHttp::validUrl("https://example.test/path?q=test"));
	EXPECT_TRUE(PluginHttp::validUrl("https://example.test:443/"));
	EXPECT_TRUE(PluginHttp::validUrl("https://sub.example.test/a/b.zip"));
}

// ---- installing and starting a real library -------------------------------------------------------------------

TEST_F(Dcapi2Lifecycle, InstallingStartsThePluginAndItsEventsReachTheLibrary) {
	const auto info = manager->inspect(fixturePackage());
	EXPECT_EQ(fixtureId, info.uuid);
	EXPECT_EQ("Fixture", info.name);
	EXPECT_EQ("1.0.0", info.version);
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_INTERCEPT, info.requested);
	EXPECT_FALSE(info.updating);
	EXPECT_EQ(64u, info.sha256.size());
	EXPECT_TRUE(manager->getPluginList().empty()) << "reading a package installs nothing";
	manager->install(info, info.requested);

	const auto plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Running, plugin.state);
	EXPECT_EQ(info.requested, plugin.granted);
	EXPECT_EQ(info.sha256, plugin.sha256);
	EXPECT_TRUE(plugin.enabled);
	EXPECT_FALSE(plugin.restartPending);
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_EQ((vector<string> { fixtureId }), manager->getPluginList());
	EXPECT_NE(string::npos, plugin.installDir.find(info.sha256.substr(0, 24))) << "the files are in a folder named for the hash";
	EXPECT_EQ(string(binaryName()), Util::getFileName(plugin.path));
	EXPECT_TRUE(manager->wants(DCAPI2_EV_CHAT_IN));

	// What start() saw: the host's name and platform, and every subscription it made worked.
	const auto lines = logLines(fixtureId);
	EXPECT_TRUE(has(lines, "start 1.0.0"));
	EXPECT_TRUE(has(lines, string("host:") + APPNAME + " " + PluginPackage::hostPlatform()));
	EXPECT_TRUE(has(lines, "observe chat_in:0"));
	EXPECT_TRUE(has(lines, "intercept chat_in:0"));
	EXPECT_TRUE(has(lines, "observe config:0"));
	EXPECT_TRUE(has(lines, "command:0"));
	EXPECT_TRUE(has(lines, "greeting:" + std::to_string(DCAPI2_E_NOTFOUND))) << "a setting nobody declared or set is not found";

	string text = "hello";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text));
	EXPECT_EQ("hello", text);
	EXPECT_TRUE(waitForLine(fixtureId, "chat_in:hello"));

	string consumed = "fixture-consume";
	EXPECT_TRUE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, consumed)) << "the library's interceptor consumed it";
	EXPECT_TRUE(waitForLine(fixtureId, "chat_in:fixture-consume")) << "observers still see what interceptors consume";

	string replaced = "fixture-replace";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, replaced));
	EXPECT_EQ("replaced by fixture", replaced);
	EXPECT_TRUE(waitForLine(fixtureId, "chat_in:fixture-replace")) << "observers see the original";

	EXPECT_TRUE(manager->onChatCommand(nullptr, "/fixture some words"));
	EXPECT_TRUE(waitForLine(fixtureId, "command:fixture|some words"));
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/nosuchcommand"));
	vector<string> commands;
	for(const auto& command: manager->commandList()) commands.push_back(command.name);
	EXPECT_NE(commands.end(), std::find(commands.begin(), commands.end(), "fixture"));

	// Turning it off stops it at once, and nothing reaches it after that.
	manager->disablePlugin(fixtureId);
	EXPECT_TRUE(waitForLine(fixtureId, "stop"));
	EXPECT_EQ(PluginState::Stopped, manager->getPlugin(fixtureId).state);
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_IN));
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/fixture again"));
	string after = "after";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, after);
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	EXPECT_FALSE(has(logLines(fixtureId), "chat_in:after"));
}

TEST_F(Dcapi2Lifecycle, OnlyWhatTheUserApprovedIsGranted) {
	const auto info = manager->inspect(fixturePackage());
	// The user approves reading chat and, by mistake of the caller, the http capability the manifest never asked for.
	manager->install(info, DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_HTTP);
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ, manager->getPlugin(fixtureId).granted);
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_INTERCEPT, manager->getPlugin(fixtureId).requested);
	const auto lines = logLines(fixtureId);
	EXPECT_TRUE(has(lines, "observe chat_in:0"));
	EXPECT_TRUE(has(lines, "intercept chat_in:" + std::to_string(DCAPI2_E_DENIED))) << "intercepting needs a capability the user did not give";
	string text = "fixture-consume";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text)) << "there is no interceptor to consume it";
	EXPECT_TRUE(waitForLine(fixtureId, "chat_in:fixture-consume"));

	// What was granted stays granted when the program starts again; and a package that asks for nothing is fine.
	restart();
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ, manager->getPlugin(fixtureId).granted);
	EXPECT_TRUE(manager->isRunning(fixtureId));
}

TEST_F(Dcapi2Lifecycle, TheReviewedBytesAreWhatGetsInstalled) {
	const auto binary = fixtureBinary();
	const auto path = fixturePackage();
	const auto info = manager->inspect(path);
	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(string("replaced after the review"));
	EXPECT_NO_THROW(manager->install(info, info.requested));
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_EQ(binary, File(manager->getPlugin(fixtureId).path, File::READ, File::OPEN).read());
	EXPECT_EQ(PluginPackage::sha256Hex(binary.data(), binary.size()), manager->getPlugin(fixtureId).sha256);
	EXPECT_THROW(manager->install(info, info.requested), Exception) << "the same version is already installed";
	EXPECT_EQ(1u, manager->getPluginList().size());
}

TEST_F(Dcapi2Lifecycle, ThePluginAndItsGrantsComeBackWhenTheProgramStartsAgain) {
	const auto path = fixturePackage();
	const auto info = manager->inspect(path);
	manager->install(info, info.requested);
	EXPECT_TRUE(waitForLine(fixtureId, "start 1.0.0"));
	restart();
	const auto plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Running, plugin.state);
	EXPECT_EQ("Fixture", plugin.name);
	EXPECT_EQ("1.0.0", plugin.version);
	EXPECT_EQ("The tests", plugin.author);
	EXPECT_EQ(info.requested, plugin.granted);
	EXPECT_EQ(info.sha256, plugin.sha256);
	EXPECT_TRUE(plugin.enabled);
	EXPECT_EQ(2u, count(logLines(fixtureId), "start 1.0.0")) << "started once for each run";
	EXPECT_EQ(1u, count(logLines(fixtureId), "stop")) << "and stopped when the first run ended";
	string text = "again";
	manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text);
	EXPECT_TRUE(waitForLine(fixtureId, "chat_in:again"));
	// Installing what is installed is refused, also after a restart.
	EXPECT_THROW(manager->inspect(path), Exception);
}

TEST_F(Dcapi2Lifecycle, ABinaryThatDoesNotMatchItsManifestIsRefused) {
	{
		Environment environment;
		environment.set("DCAPI2_FIXTURE_MORE_CAPS", "1");
		try {
			install(fixturePackage());
			ADD_FAILURE() << "a binary that asks for more than its manifest declares was installed";
		} catch(const Exception& e) {
			EXPECT_NE(string::npos, e.getError().find("capabilities")) << e.getError();
		}
	}
	{
		Environment environment;
		environment.set("DCAPI2_FIXTURE_UUID", otherId.c_str());
		try {
			install(fixturePackage());
			ADD_FAILURE() << "a binary of another plugin was installed";
		} catch(const Exception& e) {
			EXPECT_NE(string::npos, e.getError().find("UUID")) << e.getError();
		}
	}
	{
		Environment environment;
		environment.set("DCAPI2_FIXTURE_OLDAPI", "1");
		try {
			install(fixturePackage());
			ADD_FAILURE() << "a binary of another API was installed";
		} catch(const Exception& e) {
			EXPECT_NE(string::npos, e.getError().find("DCAPI 1.0")) << e.getError();
		}
	}
	{
		Options options;
		options.version = "9.9.9";                 // the manifest says 9.9.9, the binary says 1.0.0
		options.binaryVersion = "1.0.0";
		try {
			install(fixturePackage(options));
			ADD_FAILURE() << "a binary of another version was installed";
		} catch(const Exception& e) {
			EXPECT_NE(string::npos, e.getError().find("version")) << e.getError();
		}
	}
	{
		Options options;
		options.binaryUuid = otherId;                // the manifest says one plugin, the binary another
		try {
			install(fixturePackage(options));
			ADD_FAILURE() << "a binary with another UUID was installed";
		} catch(const Exception& e) {
			EXPECT_NE(string::npos, e.getError().find("UUID")) << e.getError();
		}
	}
	EXPECT_TRUE(manager->getPluginList().empty()) << "none of them is registered";
	EXPECT_EQ(string::npos, registryText().find(fixtureId));
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_IN));
	// The same bytes install once nothing is wrong any more (the libraries that were rejected stay loaded; that is no harm).
	EXPECT_NO_THROW(install(fixturePackage()));
	EXPECT_TRUE(manager->isRunning(fixtureId));
}

TEST_F(Dcapi2Lifecycle, APluginThatFailsToStartIsRolledBackAndMayBeInstalledAgain) {
	const auto package = fixturePackage();
	{
		Environment environment;
		environment.set("DCAPI2_FIXTURE_FAIL", "1");
		EXPECT_THROW(install(package), Exception);
	}
	EXPECT_TRUE(manager->getPluginList().empty());
	EXPECT_EQ(string::npos, registryText().find(fixtureId)) << "the registry never held it";
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_IN)) << "its subscriptions were taken back";
	EXPECT_FALSE(manager->onChatCommand(nullptr, "/fixture x")) << "and its command";
	string text = "fixture-consume";
	EXPECT_FALSE(manager->chat(DCAPI2_EV_CHAT_IN, nullptr, nullptr, text));

	EXPECT_NO_THROW(install(package));
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_TRUE(manager->onChatCommand(nullptr, "/fixture works"));
}

TEST_F(Dcapi2Lifecycle, AnUpdateReplacesTheVersionAndKeepsTheSettings) {
	Options first;
	first.extra = greetingSettings;
	install(fixturePackage(first, "one.dcext2"));
	EXPECT_TRUE(waitForLine(fixtureId, "greeting=hello")) << "the default of the manifest";
	ASSERT_EQ(DCAPI2_OK, manager->setSettingText(fixtureId, "greeting", "hi there"));
	EXPECT_TRUE(waitForLine(fixtureId, "config:greeting")) << "the plugin is told";
	const auto before = manager->getPlugin(fixtureId);

	Options second = first;
	second.version = "1.0.1";
	const auto info = manager->inspect(fixturePackage(second, "two.dcext2"));
	EXPECT_TRUE(info.updating);
	EXPECT_EQ("1.0.0", info.installedVersion);
	manager->install(info, info.requested);

	const auto after = manager->getPlugin(fixtureId);
	EXPECT_EQ("1.0.1", after.version);
	EXPECT_EQ(PluginState::Running, after.state);
	EXPECT_NE(before.sha256, after.sha256);
	EXPECT_NE(before.installDir, after.installDir);
	EXPECT_FALSE(after.restartPending);
	EXPECT_EQ(1u, manager->getPluginList().size());
	EXPECT_TRUE(waitForLine(fixtureId, "start 1.0.1"));
	EXPECT_TRUE(waitForLine(fixtureId, "greeting=hi there")) << "the new version finds the setting the user made";
	EXPECT_EQ(1u, count(logLines(fixtureId), "stop")) << "the old version was stopped";
	EXPECT_FALSE(fs::exists(toFsPath(before.installDir))) << "its files are gone";
	EXPECT_NE(string::npos, registryText().find("1.0.1"));

	// Going back is refused, and so is installing the same thing again.
	EXPECT_THROW(manager->inspect(fixturePackage(first, "back.dcext2")), Exception);
	EXPECT_THROW(manager->inspect(fixturePackage(second, "again.dcext2")), Exception);
	EXPECT_EQ("1.0.1", manager->getPlugin(fixtureId).version);
}

TEST_F(Dcapi2Lifecycle, AnUpdateThatFailsGoesBackToTheEarlierVersion) {
	const auto before = [&] {
		install(fixturePackage(Options(), "one.dcext2"));
		return manager->getPlugin(fixtureId);
	}();
	Options second;
	second.version = "1.0.1";
	{
		Environment environment;
		environment.set("DCAPI2_FIXTURE_FAIL_VERSION", "1.0.1");
		EXPECT_THROW(install(fixturePackage(second, "two.dcext2")), Exception);
	}
	const auto after = manager->getPlugin(fixtureId);
	EXPECT_EQ("1.0.0", after.version);
	EXPECT_EQ(before.sha256, after.sha256);
	EXPECT_EQ(before.installDir, after.installDir);
	EXPECT_EQ(PluginState::Running, after.state) << "it runs again, as it did before the update";
	EXPECT_TRUE(fs::exists(toFsPath(after.path)));
	EXPECT_EQ(string::npos, registryText().find("1.0.1"));
	EXPECT_TRUE(manager->onChatCommand(nullptr, "/fixture still here"));
	EXPECT_TRUE(waitForLine(fixtureId, "command:fixture|still here"));
	EXPECT_EQ(1u, count(logLines(fixtureId), "start 1.0.1")) << "the update tried to start";

	// Once the fault is gone the update installs.
	EXPECT_NO_THROW(install(fixturePackage(second, "three.dcext2")));
	EXPECT_EQ("1.0.1", manager->getPlugin(fixtureId).version);
	EXPECT_TRUE(manager->isRunning(fixtureId));
}

TEST_F(Dcapi2Lifecycle, ALibraryThatCannotBeUnloadedWaitsForARestartToUpdate) {
	Environment environment;
	environment.set("DCAPI2_FIXTURE_UNSAFE", "1");       // the library does not say it is safe to unload
	install(fixturePackage(Options(), "one.dcext2"));
	EXPECT_TRUE(manager->isRunning(fixtureId));
	Options second;
	second.version = "1.0.1";
	const auto info = manager->inspect(fixturePackage(second, "two.dcext2"));
	manager->install(info, info.requested);

	auto plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ("1.0.1", plugin.version) << "the registry already names the new version";
	EXPECT_TRUE(plugin.restartPending);
	EXPECT_EQ(PluginState::Stopped, plugin.state) << "the old library is still in memory, so the new one waits";
	EXPECT_FALSE(manager->isRunning(fixtureId));
	try {
		manager->enablePlugin(fixtureId);
		ADD_FAILURE() << "a plugin that waits for a restart was started";
	} catch(const Exception& e) {
		EXPECT_NE(string::npos, e.getError().find("Restart")) << e.getError();
	}
	plugin = manager->getPlugin(fixtureId);
	EXPECT_TRUE(plugin.enabled) << "asking to enable it is remembered: it starts with the next run";
	EXPECT_TRUE(plugin.restartPending);
	EXPECT_EQ(PluginState::Stopped, plugin.state) << "waiting for a restart is not a failure";
	EXPECT_TRUE(plugin.error.empty()) << plugin.error;
	EXPECT_NE(string::npos, registryText().find("1.0.1"));

	restart();
	plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ("1.0.1", plugin.version);
	EXPECT_FALSE(plugin.restartPending);
	EXPECT_EQ(PluginState::Running, plugin.state);
	EXPECT_TRUE(waitForLine(fixtureId, "start 1.0.1"));
}

TEST_F(Dcapi2Lifecycle, ABinaryThatChangedOnDiskIsNotStartedUntilItIsWhatWasApproved) {
	install(fixturePackage());
	const auto path = manager->getPlugin(fixtureId).path;
	const auto original = File(path, File::READ, File::OPEN).read();
	manager->disablePlugin(fixtureId);             // the library is unloaded, so the file can be written
	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(original + "x");
	try {
		manager->enablePlugin(fixtureId);
		ADD_FAILURE() << "a binary that changed was started";
	} catch(const Exception& e) {
		EXPECT_NE(string::npos, e.getError().find("changed")) << e.getError();
	}
	auto plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Failed, plugin.state);
	EXPECT_NE(string::npos, plugin.error.find("changed"));
	EXPECT_FALSE(manager->isRunning(fixtureId));

	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(original);
	EXPECT_NO_THROW(manager->enablePlugin(fixtureId)) << "the bytes are the approved ones again";
	EXPECT_EQ(PluginState::Running, manager->getPlugin(fixtureId).state);
	EXPECT_TRUE(manager->getPlugin(fixtureId).error.empty());

	// A binary that is gone cannot start either.
	manager->disablePlugin(fixtureId);
	File::deleteFile(path);
	EXPECT_THROW(manager->enablePlugin(fixtureId), Exception);
	EXPECT_EQ(PluginState::Failed, manager->getPlugin(fixtureId).state);
}

TEST_F(Dcapi2Lifecycle, APluginThatWasLoadingWhenTheProgramEndedIsQuarantinedUntilTheUserEnablesIt) {
	install(fixturePackage());
	stopManager();
	const auto marker = fromFsPath(directory / "Plugins2" / fixtureId / "loading.marker");
	File(marker, File::WRITE, File::CREATE | File::TRUNCATE).write(string("loading\n"));

	PluginManager::newInstance();
	manager = PluginManager::getInstance();
	manager->loadPlugins(nullptr);
	auto plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Quarantined, plugin.state);
	EXPECT_FALSE(plugin.enabled);
	EXPECT_FALSE(plugin.error.empty());
	EXPECT_FALSE(manager->isRunning(fixtureId));
	EXPECT_LT(File::getSize(marker), 0) << "the marker is used up";
	EXPECT_EQ(1u, count(logLines(fixtureId), "start 1.0.0")) << "it was not started again";

	restart();
	EXPECT_FALSE(manager->isRunning(fixtureId)) << "it stays off";
	EXPECT_NO_THROW(manager->enablePlugin(fixtureId));
	plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Running, plugin.state);
	EXPECT_TRUE(plugin.enabled);
	EXPECT_EQ(2u, count(logLines(fixtureId), "start 1.0.0"));
}

TEST_F(Dcapi2Lifecycle, ACorruptedRegistryIsKeptAsideAndTheProgramStartsWithoutPlugins) {
	install(fixturePackage());
	const auto folder = toFsPath(manager->getPlugin(fixtureId).installDir);
	ASSERT_TRUE(fs::exists(folder));
	stopManager();
	File(fromFsPath(directory / "Plugins2.xml"), File::WRITE, File::CREATE | File::TRUNCATE).write(string("this is not XML <<<"));
	PluginManager::newInstance();
	manager = PluginManager::getInstance();
	EXPECT_NO_THROW(manager->loadPlugins(nullptr));
	EXPECT_TRUE(manager->getPluginList().empty());
	bool keptAside = false;
	for(const auto& entry: fs::directory_iterator(directory)) {
		if(fromFsPath(entry.path().filename()).rfind("Plugins2.xml.bad-", 0) == 0) {
			keptAside = true;
			EXPECT_EQ("this is not XML <<<", File(fromFsPath(entry.path()), File::READ, File::OPEN).read());
		}
	}
	EXPECT_TRUE(keptAside) << "the file the user may want to look at is not overwritten";
	EXPECT_TRUE(fs::exists(folder)) << "no plugin file is cleaned up when it is not known which ones are in use";

	// The program works from here: a new package installs and is remembered.
	EXPECT_NO_THROW(install(fixturePackage(Options(), "again.dcext2")));
	restart();
	EXPECT_TRUE(manager->isRunning(fixtureId));
}

TEST_F(Dcapi2Lifecycle, ARegistryThatIsNotWholeCostsNoFiles) {
	install(fixturePackage());
	const auto folder = toFsPath(manager->getPlugin(fixtureId).installDir);
	ASSERT_TRUE(fs::exists(folder));
	const auto original = registryText();
	const auto tag = original.find("<Plugin ");
	ASSERT_NE(string::npos, tag);
	const auto end = original.find("/>", tag);
	ASSERT_NE(string::npos, end);
	// The record of the plugin with one attribute changed.
	const auto change = [&](const string& name, const string& value) {
		auto text = original;
		const auto key = " " + name + "=\"";
		const auto at = text.find(key, tag);
		EXPECT_NE(string::npos, at) << name;
		if(at == string::npos) return text;
		const auto begin = at + key.size();
		text.replace(begin, text.find('"', begin) - begin, value);
		return text;
	};

	struct Case { const char* what; string registry; size_t plugins; };
	const vector<Case> cases {
		{ "a hash that is no hash", change("Sha256", "not-a-hash"), 0 },
		{ "a website that is not an address", change("Website", "javascript:alert(1)"), 0 },
		{ "an interface need that is none of them", change("Ui", "sometimes"), 0 },
		{ "a binary with a folder in its name", change("Binary", "../plugin.bin"), 0 },
		{ "a name with a line break", change("Name", "two&#10;lines"), 0 },
		{ "a name that is nothing", change("Name", ""), 0 },
		{ "an identity that is no UUID", change("Uuid", "../../etc"), 0 },
		{ "a version that is no version", change("Version", "1.0-beta"), 0 },
		{ "a plugin that is listed twice", original.substr(0, end + 2) + original.substr(tag, end + 2 - tag) + original.substr(end + 2), 1 },
		{ "a file that ends before the plugin", original.substr(0, tag + 20), 0 },
		{ "a file that ends after the plugin", original.substr(0, end + 2), 1 },
	};
	for(const auto& item: cases) {
		SCOPED_TRACE(item.what);
		restartWithRegistry(item.registry);
		EXPECT_EQ(item.plugins, manager->getPluginList().size()) << item.what << ": a record that cannot be used is not used";
		EXPECT_TRUE(fs::exists(folder)) << item.what << ": what it pointed to is not known, so the folder stays";
	}

	// The registry as it was: the plugin is back, with its files.
	restartWithRegistry(original);
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_TRUE(fs::exists(folder));
}

TEST_F(Dcapi2Lifecycle, FoldersThatNoPluginPointsToAreRemovedAtTheNextStart) {
	install(fixturePackage());
	const auto folder = toFsPath(manager->getPlugin(fixtureId).installDir).parent_path();      // .../pkg/<hash>
	const auto packages = folder.parent_path();
	const auto stale = packages / "0123456789abcdef01234567";
	fs::create_directories(stale / "sub");
	File(fromFsPath(stale / "sub" / "old.bin"), File::WRITE, File::CREATE | File::TRUNCATE).write(string("old"));
	// What is not a plugin's package folder is not touched: the data of the plugin, and what no plugin of the program made.
	File(fromFsPath(dataDirectory(fixtureId) / "keep.txt"), File::WRITE, File::CREATE | File::TRUNCATE).write(string("data"));
	const auto stray = directory / "Plugins2" / "stray" / "pkg" / "x";
	fs::create_directories(stray);
	// A plugin that was removed leaves its folders to the next start as well.
	const auto gone = directory / "Plugins2" / otherId / "pkg" / "0123456789abcdef01234567";
	fs::create_directories(gone);

	restart();
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_FALSE(fs::exists(stale)) << "a version of the plugin that is not the one in the registry";
	EXPECT_FALSE(fs::exists(gone)) << "a plugin that is not in the registry";
	EXPECT_TRUE(fs::exists(folder)) << "the folder the registry names";
	EXPECT_TRUE(fs::exists(dataDirectory(fixtureId) / "keep.txt")) << "the data of a plugin is not its files";
	EXPECT_TRUE(fs::exists(stray)) << "a folder that is not named for a plugin is not ours to delete";
}

TEST_F(Dcapi2Lifecycle, TheFolderOfAPluginIsWorkedOutAndNotReadFromTheRegistry) {
	install(fixturePackage());
	const auto expected = manager->getPlugin(fixtureId).installDir;
	auto registry = registryText();
	const auto tag = registry.find("<Plugin ");
	ASSERT_NE(string::npos, tag);
	// A registry that names a folder (the earlier layout did), or hosts and dependencies of its own: none of it is read.
	registry.insert(tag + 8, "InstallDir=\"" + fromFsPath(directory / "elsewhere") + "/\" HttpHost=\"evil.example\" Depends=\"{aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee}\" ");
	restartWithRegistry(registry);
	EXPECT_EQ(expected, manager->getPlugin(fixtureId).installDir) << "the library is where its hash says it is";
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_TRUE(manager->getPlugin(fixtureId).dependencies.empty());
}

TEST_F(Dcapi2Lifecycle, APluginThatIsPartOfTheProgramCannotBeRemoved) {
	PluginProbe probe(0, otherId);
	probe.start();
	EXPECT_TRUE(manager->isRunning(otherId));
	EXPECT_THROW(manager->removePlugin(otherId), Exception);
	EXPECT_TRUE(manager->isRunning(otherId)) << "it has no files to delete and nobody to ask";
	probe.stop();
}

#ifndef _WIN32
TEST_F(Dcapi2Lifecycle, NothingIsWrittenThroughALinkInTheFolderOfAPlugin) {
	const auto outside = directory / "outside";
	fs::create_directories(outside);
	fs::create_directories(directory / "Plugins2" / fixtureId);
	fs::create_directory_symlink(outside, directory / "Plugins2" / fixtureId / "pkg");
	EXPECT_THROW(install(fixturePackage()), Exception) << "a folder that is a link is not written into";
	EXPECT_TRUE(fs::is_empty(outside));
	EXPECT_TRUE(manager->getPluginList().empty());
}
#endif

TEST_F(Dcapi2Lifecycle, DependenciesAreCheckedWhenAPluginStarts) {
	Options options;
	options.extra = "<Dependencies><Plugin>" + otherId + "</Plugin></Dependencies>";
	const auto package = fixturePackage(options);
	try {
		install(package);
		ADD_FAILURE() << "a plugin was started without the plugin it needs";
	} catch(const Exception& e) {
		EXPECT_NE(string::npos, e.getError().find(otherId)) << e.getError();
	}
	EXPECT_TRUE(manager->getPluginList().empty());

	PluginProbe dependency(0, otherId);
	dependency.start();
	EXPECT_NO_THROW(install(package));
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_EQ((vector<string> { otherId }), manager->getPlugin(fixtureId).dependencies);

	// When the program starts and the other plugin is not there, it does not start; it does once it is.
	dependency.stop();
	restart();
	auto plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Failed, plugin.state);
	EXPECT_NE(string::npos, plugin.error.find("another plugin")) << plugin.error;
	PluginProbe again(0, otherId);
	again.start();
	EXPECT_NO_THROW(manager->enablePlugin(fixtureId));
	EXPECT_TRUE(manager->isRunning(fixtureId));
	again.stop();
}

TEST_F(Dcapi2Lifecycle, APluginThatNeedsAnInterfaceDoesNotStartWithoutOne) {
	Options options;
	options.extra = "<Ui>required</Ui>";
	const auto package = fixturePackage(options);
	try {
		install(package);
		ADD_FAILURE() << "a plugin that needs an interface was started without one";
	} catch(const Exception& e) {
		EXPECT_NE(string::npos, e.getError().find("user interface")) << e.getError();
	}
	EXPECT_TRUE(manager->getPluginList().empty());
	manager->setUiHost(&stubUi);
	EXPECT_NO_THROW(install(package));
	EXPECT_EQ("required", manager->getPlugin(fixtureId).ui);
	EXPECT_TRUE(manager->isRunning(fixtureId));
	manager->setUiHost(nullptr);
}

TEST_F(Dcapi2Lifecycle, DeclaredSettingsAreEditedAsTextAndReportedToThePlugin) {
	Options options;
	options.extra =
		"<Settings>"
		"<Setting Key=\"enabled\" Type=\"bool\" Label=\"On\" Default=\"1\"/>"
		"<Setting Key=\"limit\" Type=\"int\" Label=\"Limit\" Default=\"10\" Min=\"1\" Max=\"100\"/>"
		"<Setting Key=\"mode\" Type=\"choice\" Label=\"Mode\" Default=\"b\"><Choice Value=\"a\" Label=\"A\"/><Choice Value=\"b\" Label=\"B\"/></Setting>"
		"<Setting Key=\"greeting\" Type=\"string\" Label=\"Greeting\" Default=\"hello\"/>"
		"</Settings>";
	install(fixturePackage(options));
	const auto plugin = manager->getPlugin(fixtureId);
	ASSERT_EQ(4u, plugin.settings.size());
	EXPECT_EQ("1", manager->getSettingText(fixtureId, "enabled"));
	EXPECT_EQ("10", manager->getSettingText(fixtureId, "limit"));
	EXPECT_EQ("b", manager->getSettingText(fixtureId, "mode"));
	EXPECT_EQ("hello", manager->getSettingText(fixtureId, "greeting"));
	EXPECT_EQ("", manager->getSettingText(fixtureId, "nothing"));
	EXPECT_EQ("", manager->getSettingText("{00000000-0000-4000-8000-000000000000}", "limit"));

	EXPECT_EQ(DCAPI2_OK, manager->setSettingText(fixtureId, "limit", "50"));
	EXPECT_EQ("50", manager->getSettingText(fixtureId, "limit"));
	EXPECT_EQ(DCAPI2_E_ARG, manager->setSettingText(fixtureId, "limit", "101"));
	EXPECT_EQ(DCAPI2_E_ARG, manager->setSettingText(fixtureId, "limit", "0"));
	EXPECT_EQ(DCAPI2_E_ARG, manager->setSettingText(fixtureId, "limit", "many"));
	EXPECT_EQ(DCAPI2_E_ARG, manager->setSettingText(fixtureId, "limit", ""));
	EXPECT_EQ("50", manager->getSettingText(fixtureId, "limit")) << "a refused value changes nothing";
	EXPECT_EQ(DCAPI2_OK, manager->setSettingText(fixtureId, "mode", "a"));
	EXPECT_EQ(DCAPI2_E_ARG, manager->setSettingText(fixtureId, "mode", "c"));
	EXPECT_EQ(DCAPI2_OK, manager->setSettingText(fixtureId, "enabled", "0"));
	EXPECT_EQ("0", manager->getSettingText(fixtureId, "enabled"));
	EXPECT_EQ(DCAPI2_E_ARG, manager->setSettingText(fixtureId, "enabled", "maybe"));
	EXPECT_EQ(DCAPI2_OK, manager->setSettingText(fixtureId, "greeting", "hi"));
	EXPECT_EQ(DCAPI2_E_NOTFOUND, manager->setSettingText(fixtureId, "nothing", "x")) << "only declared settings are edited here";
	EXPECT_EQ(DCAPI2_E_NOTFOUND, manager->setSettingText("{00000000-0000-4000-8000-000000000000}", "limit", "5"));
	EXPECT_EQ(DCAPI2_E_ARG, manager->setSettingText(fixtureId, "Bad Key", "x"));

	for(const auto* key: { "limit", "mode", "enabled", "greeting" })
		EXPECT_TRUE(waitForLine(fixtureId, string("config:") + key)) << key;
	EXPECT_TRUE(fs::exists(directory / "PluginSettings" / (fixtureId + ".xml"))) << "settings are saved when they are set";

	restart();
	EXPECT_EQ("50", manager->getSettingText(fixtureId, "limit"));
	EXPECT_EQ("a", manager->getSettingText(fixtureId, "mode"));
	EXPECT_EQ("0", manager->getSettingText(fixtureId, "enabled"));
	EXPECT_EQ("hi", manager->getSettingText(fixtureId, "greeting"));
	EXPECT_TRUE(waitForLine(fixtureId, "greeting=hi")) << "the plugin reads it when it starts";
}

TEST_F(Dcapi2Lifecycle, RemovingAPluginDeletesItsFilesButNotItsSettingsOrItsData) {
	Options options;
	options.extra = greetingSettings;
	install(fixturePackage(options));
	ASSERT_EQ(DCAPI2_OK, manager->setSettingText(fixtureId, "greeting", "hi there"));
	const auto installDir = manager->getPlugin(fixtureId).installDir;
	ASSERT_TRUE(fs::exists(toFsPath(installDir)));

	manager->removePlugin(fixtureId);
	EXPECT_TRUE(manager->getPluginList().empty());
	EXPECT_EQ(PluginState::Stopped, manager->getPlugin(fixtureId).state);
	EXPECT_TRUE(manager->getPlugin(fixtureId).uuid.empty());
	EXPECT_FALSE(fs::exists(toFsPath(installDir))) << "the library was unloaded, so its files could go";
	EXPECT_TRUE(fs::exists(directory / "PluginSettings" / (fixtureId + ".xml")));
	EXPECT_TRUE(fs::exists(dataDirectory(fixtureId) / "events.log"));
	EXPECT_EQ(string::npos, registryText().find(fixtureId));
	EXPECT_FALSE(manager->wants(DCAPI2_EV_CHAT_IN));
	EXPECT_NO_THROW(manager->removePlugin(fixtureId)) << "removing what is not there is harmless";

	// Installed again, the plugin finds what the user had set.
	install(fixturePackage(options, "again.dcext2"));
	EXPECT_EQ("hi there", manager->getSettingText(fixtureId, "greeting"));
}

TEST_F(Dcapi2Lifecycle, TheFilesOfAPluginThatCouldNotBeUnloadedGoAtTheNextStart) {
	Environment environment;
	environment.set("DCAPI2_FIXTURE_UNSAFE", "1");       // the library does not say it is safe to unload
	install(fixturePackage());
	const auto installDir = toFsPath(manager->getPlugin(fixtureId).installDir);
	ASSERT_TRUE(fs::exists(installDir));

	manager->removePlugin(fixtureId);
	EXPECT_TRUE(manager->getPluginList().empty());
	EXPECT_TRUE(manager->getPlugin(fixtureId).uuid.empty());
	EXPECT_TRUE(fs::exists(installDir)) << "the library is still in memory, so its files stay for now";
	EXPECT_EQ(string::npos, registryText().find(fixtureId));

	restart();
	EXPECT_TRUE(manager->getPluginList().empty());
#ifndef _WIN32
	// (On Windows this process still has the library mapped, which keeps the file; a new process would not.)
	EXPECT_FALSE(fs::exists(installDir)) << "nothing points to the folder any more: the start removes it";
#endif
}

TEST_F(Dcapi2Lifecycle, DisablingStopsAtOnceAndEnablingStartsAgain) {
	install(fixturePackage());
	manager->disablePlugin(fixtureId);
	auto plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Stopped, plugin.state);
	EXPECT_FALSE(plugin.enabled);
	EXPECT_FALSE(manager->isRunning(fixtureId));
	EXPECT_NO_THROW(manager->disablePlugin(fixtureId));
	EXPECT_NO_THROW(manager->disablePlugin("{00000000-0000-4000-8000-000000000000}"));
	EXPECT_THROW(manager->enablePlugin("{00000000-0000-4000-8000-000000000000}"), Exception);

	restart();
	EXPECT_FALSE(manager->isRunning(fixtureId)) << "a plugin that is off stays off";
	EXPECT_FALSE(manager->getPlugin(fixtureId).enabled);

	EXPECT_NO_THROW(manager->enablePlugin(fixtureId));
	plugin = manager->getPlugin(fixtureId);
	EXPECT_EQ(PluginState::Running, plugin.state);
	EXPECT_TRUE(plugin.enabled);
	EXPECT_NO_THROW(manager->enablePlugin(fixtureId)) << "starting what runs does nothing";
	EXPECT_EQ(PluginState::Running, manager->getPlugin(fixtureId).state);
}

TEST_F(Dcapi2Lifecycle, PluginsCanBeMovedAndTheOrderIsKept) {
	install(fixturePackage());
	Options second;
	second.uuid = otherId;
	second.name = "Second";
	EXPECT_NO_THROW(install(fixturePackage(second, "second.dcext2")));
	EXPECT_EQ((vector<string> { fixtureId, otherId }), manager->getPluginList());

	manager->movePlugin(otherId, -1);
	EXPECT_EQ((vector<string> { otherId, fixtureId }), manager->getPluginList());
	manager->movePlugin(otherId, -1);
	EXPECT_EQ((vector<string> { otherId, fixtureId }), manager->getPluginList()) << "not past the top";
	manager->movePlugin(fixtureId, 1);
	EXPECT_EQ((vector<string> { otherId, fixtureId }), manager->getPluginList()) << "not past the end";
	manager->movePlugin(fixtureId, INT_MAX);
	manager->movePlugin(fixtureId, INT_MIN);
	manager->movePlugin("{00000000-0000-4000-8000-000000000000}", 1);
	EXPECT_EQ((vector<string> { otherId, fixtureId }), manager->getPluginList());

	restart();
	EXPECT_EQ((vector<string> { otherId, fixtureId }), manager->getPluginList()) << "the order is part of the registry";
	EXPECT_TRUE(manager->isRunning(otherId));
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_NE(manager->getPlugin(otherId).installDir, manager->getPlugin(fixtureId).installDir);
}

TEST_F(Dcapi2Lifecycle, TheFilesOfThePackageAreInstalledBesideTheBinary) {
	Options options;
	options.binary = string("x64/") + binaryName();
	options.extra = "<Files><File>assets/data.txt</File></Files>";
	install(fixturePackage(options, "nested.dcext2", { { "assets/data.txt", "resource" }, { "assets/unlisted.txt", "not installed" } }));
	const auto plugin = manager->getPlugin(fixtureId);
	ASSERT_EQ(PluginState::Running, plugin.state);
	const auto dir = toFsPath(plugin.installDir);
	EXPECT_EQ("resource", File(fromFsPath(dir / "assets" / "data.txt"), File::READ, File::OPEN).read());
	EXPECT_FALSE(fs::exists(dir / "assets" / "unlisted.txt"));
	EXPECT_TRUE(fs::exists(dir / binaryName())) << "the binary is at the top of its folder";
	EXPECT_FALSE(fs::exists(dir / "x64"));
	EXPECT_TRUE(fs::equivalent(dir / binaryName(), toFsPath(plugin.path)));
	EXPECT_TRUE(fs::exists(dir / "manifest.xml")) << "a copy of the manifest the user approved";
	EXPECT_NE(fromFsPath(dir), fromFsPath(dataDirectory(fixtureId))) << "what the plugin writes is not in its install folder";

	restart();
	EXPECT_TRUE(manager->isRunning(fixtureId));
	EXPECT_EQ("resource", File(fromFsPath(dir / "assets" / "data.txt"), File::READ, File::OPEN).read());
}

// ---- opt-in: the network ----------------------------------------------------------------------------------------

namespace {
std::string hostOfUrl(const std::string& url) {
	const auto begin = url.find("://");
	if(begin == string::npos) return string();
	auto end = url.find_first_of("/:?", begin + 3);
	return Text::toLower(url.substr(begin + 3, end == string::npos ? string::npos : end - begin - 3));
}
std::string portOfUrl(const std::string& url) {
	const auto begin = url.find("://");
	if(begin == string::npos) return string();
	const auto slash = url.find('/', begin + 3);
	const auto colon = url.find(':', begin + 3);
	if(colon == string::npos || (slash != string::npos && colon > slash)) return string();
	return url.substr(colon + 1, (slash == string::npos ? url.size() : slash) - colon - 1);
}
}

class Dcapi2Http : public Dcapi2Package { };

TEST_F(Dcapi2Http, OptInHttpsRequestsAreIsolatedAndAtomic) {
	const auto good = std::getenv("DCPP_PLUGIN_HTTP_OK_URL");
	const auto bad = std::getenv("DCPP_PLUGIN_HTTP_BAD_CERT_URL");
	if(!good || !bad) GTEST_SKIP() << "Run test/support/run_plugin_http_tests.py for the transport integration";
#ifdef _WIN32
	WSADATA wsa {};
	ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &wsa));
	struct Cleanup { ~Cleanup() { WSACleanup(); } } cleanup;
#endif
	struct Reset { ~Reset() { PluginHttp::stop(); PluginHttp::allowPortForTests(string()); } } reset;
	PluginHttp::allowPortForTests(portOfUrl(bad));

	PluginProbe probe(DCAPI2_CAP_HTTP, otherId, { hostOfUrl(good), hostOfUrl(bad) });
	probe.start();
	const auto data = [&](const string& name) { return fromFsPath(dataDirectory(otherId) / name); };
	File(data("preserved.html"), File::WRITE, File::CREATE | File::TRUNCATE).write(string("original"));

	struct Result {
		int calls = 0;
		dcapi2_status error = 12345;
		int32_t status = 0;
		uint64_t total = 0;
		string message, body;
	};
	struct Results {
		std::mutex mutex;
		std::condition_variable ready;
		Result good, bad, stream;
		int completed = 0;
	} results;
	struct Target { Results* all; Result Results::* which; };
	Target goodTarget { &results, &Results::good }, badTarget { &results, &Results::bad }, streamTarget { &results, &Results::stream };
	const auto done = [](dcapi2_session*, void* user, dcapi2_id, const dcapi2_http_result* r) {
		auto* target = static_cast<Target*>(user);
		std::lock_guard<std::mutex> lock(target->all->mutex);
		auto& result = target->all->*(target->which);
		++result.calls;
		result.error = r->error;
		result.status = r->status;
		result.total = r->total;
		result.message.assign(reinterpret_cast<const char*>(r->message.data), r->message.len);
		result.body.assign(reinterpret_cast<const char*>(r->body.data), r->body.len);
		++target->all->completed;
		target->all->ready.notify_all();
	};
	const auto submit = [&](const string& url, const string& save, Target* target) {
		dcapi2_http_request request {};
		request.size = sizeof(request);
		request.url = PluginProbe::str(url);
		request.save_path = PluginProbe::str(save);
		request.done = done;
		request.user = target;
		dcapi2_id id = 0;
		EXPECT_EQ(DCAPI2_OK, probe.host->http_get(probe.session, &request, &id)) << url;
	};
	submit(good, "completed.html", &goodTarget);
	submit(bad, "preserved.html", &badTarget);
	submit(string(good) + "?plugin-stream-test=1", string(), &streamTarget);
	{
		std::unique_lock<std::mutex> lock(results.mutex);
		EXPECT_TRUE(results.ready.wait_for(lock, std::chrono::seconds(90), [&] { return results.completed >= 3; }));
	}
	std::lock_guard<std::mutex> lock(results.mutex);
	EXPECT_EQ(1, results.good.calls);
	EXPECT_EQ(DCAPI2_OK, results.good.error) << results.good.message;
	EXPECT_EQ(200, results.good.status);
	EXPECT_EQ(1, results.bad.calls);
	EXPECT_NE(DCAPI2_OK, results.bad.error);
	EXPECT_NE(string::npos, results.bad.message.find("TLS error")) << "Expected a certificate validation error: " << results.bad.message;
	EXPECT_EQ(1, results.stream.calls);
	EXPECT_EQ(DCAPI2_OK, results.stream.error) << results.stream.message;
	EXPECT_FALSE(results.stream.body.empty()) << "a request without a file gives the body";
	EXPECT_EQ(results.stream.total, results.stream.body.size());
	EXPECT_EQ("original", File(data("preserved.html"), File::READ, File::OPEN).read()) << "a failed request leaves the file as it was";
	ASSERT_TRUE(fs::exists(toFsPath(data("completed.html")))) << "a successful request publishes its file";
	EXPECT_EQ(results.good.total, File(data("completed.html"), File::READ, File::OPEN).read().size());
}

// ---- the SDK example ---------------------------------------------------------------------------------------------
// sdk/dcapi2/examples/hello is built against the SDK header only, and its manifest is the one in the SDK. What
// dcext2-pack.py does (name the library in the manifest, put both into a zip) is done here, so that what a plugin
// author gets is what the program is tested with.

namespace {

const string sdkId = "{3f5c1b78-6a2e-4d49-9a1f-8c2b7e5d0a14}";

#ifdef _WIN32
const char* const sdkLibraryName = "dcapi2-sdk-hello.dll";
#else
const char* const sdkLibraryName = "dcapi2-sdk-hello.so";
#endif

/** The lines a plugin puts into a hub window. */
class LineListener : public ClientListener {
public:
	void on(ClientLine, Client*, const string& line, int type) noexcept override {
		std::lock_guard<std::mutex> lock(mutex);
		lines.emplace_back(type, line);
	}
	vector<std::pair<int, string>> copy() {
		std::lock_guard<std::mutex> lock(mutex);
		return lines;
	}
	std::mutex mutex;
	vector<std::pair<int, string>> lines;
};

/** A hub that is not connected to anything, with a listener. */
struct SdkHub {
	SdkHub() : client(ClientManager::getInstance()->getClient("dchub://127.0.0.1:1")) { client->addListener(&listener); }
	~SdkHub() {
		client->removeListener(&listener);
		ClientManager::getInstance()->putClient(client);
	}
	SdkHub(const SdkHub&) = delete;
	SdkHub& operator=(const SdkHub&) = delete;

	Client* client;
	LineListener listener;
};

/** The thread a hub hands its chat messages to its listeners on, and what they say. */
class MessageListener : public ClientListener {
public:
	void on(Message, Client*, const ChatMessage& message) noexcept override {
		std::lock_guard<std::mutex> lock(mutex);
		messages.push_back(message.message);
		threads.push_back(std::this_thread::get_id());
	}
	size_t count() {
		std::lock_guard<std::mutex> lock(mutex);
		return messages.size();
	}
	std::mutex mutex;
	vector<string> messages;
	vector<std::thread::id> threads;
};

/** What a hub that connects needs of the test: sockets, the connectivity manager that its settings go through, and the crypto manager that its $MyINFO asks. */
struct SocketEnvironment {
	SocketEnvironment() {
#ifdef _WIN32
		WSADATA wsa {};
		started = WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
#endif
		ConnectivityManager::newInstance();
		CryptoManager::newInstance();
	}
	~SocketEnvironment() {
		CryptoManager::deleteInstance();
		ConnectivityManager::deleteInstance();
#ifdef _WIN32
		if(started) WSACleanup();
#endif
	}
	SocketEnvironment(const SocketEnvironment&) = delete;
	SocketEnvironment& operator=(const SocketEnvironment&) = delete;
	bool started = true;
};

/** What arrives at a socket of the test, until `needle` is in it (or for five seconds). */
string receiveFrom(Socket& socket, const string& needle) {
	string data;
	for(int waited = 0; waited < 5000 && data.find(needle) == string::npos; waited += 50) {
		if(!socket.wait(50, true, false).first) continue;
		char buffer[4096];
		const int count = socket.read(buffer, sizeof(buffer));
		if(count <= 0) break;
		data.append(buffer, static_cast<size_t>(count));
	}
	return data;
}

/** A hub that has a connection: to a socket of this process, which takes it and says nothing. */
struct ConnectedHub {
	ConnectedHub() : server(Socket::TYPE_TCP), accepted(Socket::TYPE_TCP) {
		server.setLocalIp4("127.0.0.1");
		server.setV4only(true);
		const auto port = server.listen("0");
		url = "dchub://127.0.0.1:" + port;
		client = ClientManager::getInstance()->getClient(url);
		client->addListener(&listener);
		client->connect();
	}
	~ConnectedHub() {
		client->removeListener(&listener);
		ClientManager::getInstance()->putClient(client);
	}
	ConnectedHub(const ConnectedHub&) = delete;
	ConnectedHub& operator=(const ConnectedHub&) = delete;

	/** The side of the test takes the connection of the hub (false if the hub did not make one). */
	bool take() { return server.wait(5000, true, false).first && (accepted.accept(server), true); }

	/** The hub's side says something to the hub. */
	void say(const string& data) {
		size_t done = 0;
		while(done < data.size()) {
			const int count = accepted.write(data.data() + done, static_cast<int>(data.size() - done));
			if(count <= 0) break;
			done += static_cast<size_t>(count);
		}
	}

	/** What the hub sends to the socket of the test, until `needle` is in it (or for five seconds). */
	string receive(const string& needle) { return receiveFrom(accepted, needle); }

	/** The hub's side logs the client in as `nick`, and announces a user, `other`. False if the client did not get that far. */
	bool login(const string& nick, const string& other) {
		say("$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=hub|");
		if(receive("$ValidateNick " + nick + "|").find("$ValidateNick " + nick + "|") == string::npos) return false;
		say("$Hello " + nick + "|");
		if(receive("$GetNickList|").find("$GetNickList|") == string::npos) return false;
		say("$MyINFO $ALL " + other + " some description<DCPP V:1.0,M:A,H:1/0/0,S:3>$ $LAN(T3)\x01" + other + "@example.com$1234567$|");
		return true;
	}

	SocketEnvironment environment;    // first: the sockets below need it, and it is the last to go
	Socket server, accepted;
	string url;
	Client* client = nullptr;
	MessageListener listener;
};

/** The connection manager of a running program, for a test that needs one (sockets need a SocketEnvironment before it). */
struct ConnectionsScope {
	ConnectionsScope() { ConnectionManager::newInstance(); }
	~ConnectionsScope() {
		ConnectionManager::getInstance()->shutdown();     // connections that run are closed, and gone when it returns
		ConnectionManager::deleteInstance();
		BufferedSocket::waitShutdown();
	}
	ConnectionsScope(const ConnectionsScope&) = delete;
	ConnectionsScope& operator=(const ConnectionsScope&) = delete;
};

/** Peers that connect to the program: the sockets of the test are the peers, and the program has the connections. */
struct PeerSide {
	PeerSide() : server(Socket::TYPE_TCP) {
		server.setLocalIp4("127.0.0.1");
		server.setV4only(true);
		port = server.listen("0");
	}
	PeerSide(const PeerSide&) = delete;
	PeerSide& operator=(const PeerSide&) = delete;

	/** The connection that `remote` (a socket of the test) makes to the program, as it is when a handshake begins. It is the
	    program's from then on: it goes away when it fails, so only its ID is kept. 0 if it was not made. */
	uint64_t connect(Socket& remote, bool nmdc, bool privateTransfer = false) {
		remote.connect("127.0.0.1", port);
		if(!remote.waitConnected(5000) || !server.wait(5000, true, false).first) return 0;
		auto* connection = ConnectionManager::getInstance()->getConnection(nmdc, false);
		const auto id = connection->pluginId;
		connection->setFlag(UserConnection::FLAG_INCOMING);
		if(privateTransfer) connection->setFlag(UserConnection::FLAG_PRIVATE_TRANSFER);
		connection->setState(UserConnection::STATE_SUPNICK);
		connection->setLastActivity(GET_TICK());
		connection->accept(server);
		return id;
	}

	/** Whether the program still has the connection. */
	static bool exists(uint64_t id) { return ConnectionManager::getInstance()->withConnection(id, [](UserConnection&) { }); }

	Socket server;
	string port;
};

class Dcapi2Sdk : public Dcapi2Package {
protected:
	void SetUp() override {
		Dcapi2Package::SetUp();
		// A hub (SdkHub) needs the managers a hub window would have, the statistics those of a running program.
		HttpManager::newInstance();
		FavoriteManager::newInstance();
		UserMatchManager::newInstance();
		HashManager::newInstance();
		HashManager::getInstance()->startup([](float) { });
		ShareManager::newInstance();
		UploadManager::newInstance();
		DownloadManager::newInstance();
		manager->setUiHost(&ui);
	}
	void TearDown() override {
		manager->setUiHost(nullptr);
		DownloadManager::deleteInstance();
		UploadManager::deleteInstance();
		ShareManager::deleteInstance();
		HashManager::getInstance()->shutdown();
		HashManager::deleteInstance();
		UserMatchManager::deleteInstance();
		FavoriteManager::getInstance()->shutdown();
		FavoriteManager::deleteInstance();
		HttpManager::getInstance()->shutdown();
		HttpManager::deleteInstance();
		Dcapi2Package::TearDown();
	}

	string examplePackage() {
		const auto read = [](const fs::path& path) {
			if(!fs::exists(path)) throw std::runtime_error("the SDK example is missing: " + fromFsPath(path));
			return File(fromFsPath(path), File::READ, File::OPEN).read();
		};
		auto manifest = read(executableDirectory() / "dcapi2-sdk-hello.info.xml");
		const auto end = manifest.rfind("</dcext2>");
		if(end == string::npos) throw std::runtime_error("the SDK manifest has no closing element");
		manifest.insert(end, string("<Plugin Platform=\"") + PluginPackage::hostPlatform() + "\">" + sdkLibraryName + "</Plugin>");
		return write("hello.dcext2", { { "info.xml", manifest }, { sdkLibraryName, read(executableDirectory() / sdkLibraryName) } });
	}

	template<class Condition>
	static bool waitUntil(Condition condition, int milliseconds = 5000) {
		for(int waited = 0; waited <= milliseconds; waited += 5) {
			if(condition()) return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return false;
	}

	/** What a user sees as the answer of /hello in a hub window now. */
	static string answer(SdkHub& hub, PluginManager& manager, const string& line) {
		const auto before = hub.listener.copy().size();
		if(!manager.onChatCommand(hub.client, line)) return "(not handled)";
		const auto lines = hub.listener.copy();
		return lines.size() == before + 1 ? lines.back().second : "(no answer)";
	}

	FakeUi ui;
};

} // namespace

TEST_F(Dcapi2Sdk, TheExamplesManifestIsWhatTheProgramExpectsOfAPlugin) {
	const auto info = manager->inspect(examplePackage());
	EXPECT_EQ(sdkId, info.uuid);
	EXPECT_EQ("Hello", info.name);
	EXPECT_EQ("1.0.0", info.version);
	EXPECT_EQ("optional", info.ui);
	EXPECT_EQ(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_WRITE | DCAPI2_CAP_HUB_READ | DCAPI2_CAP_UI_MENU | DCAPI2_CAP_UI_VIEW |
		DCAPI2_CAP_UI_NOTIFY, info.requested);
	ASSERT_EQ(2u, info.settings.size());
	EXPECT_EQ("greeting", info.settings[0].key);
	EXPECT_EQ("string", info.settings[0].type);
	EXPECT_EQ("Hello!", info.settings[0].defaultValue);
	EXPECT_EQ("log_chat", info.settings[1].key);
	EXPECT_EQ("bool", info.settings[1].type);
}

TEST_F(Dcapi2Sdk, TheExampleDoesWhatItsSourceSays) {
	SdkHub hub;
	const auto package = examplePackage();
	manager->install(manager->inspect(package), manager->inspect(package).requested);
	manager->uiReady();
	ASSERT_TRUE(manager->isRunning(sdkId)) << manager->getPlugin(sdkId).error;
	EXPECT_EQ(PluginState::Running, manager->getPlugin(sdkId).state);

	// The command answers in the window it was typed in; a name is greeted.
	EXPECT_EQ("Hello!", answer(hub, *manager, "/hello"));
	EXPECT_EQ("Hello! world", answer(hub, *manager, "/hello  world"));
	ASSERT_FALSE(hub.listener.copy().empty());
	EXPECT_EQ(static_cast<int>(ClientListener::LINE_GENERAL), hub.listener.copy().front().first);
	const auto commands = manager->commandList();
	ASSERT_EQ(1u, commands.size());
	EXPECT_EQ("hello", commands[0].name);
	EXPECT_EQ("Hello", commands[0].owner) << "commands are listed with the name of the plugin that has them";

	// A setting changed on the plugin's page reaches the plugin.
	EXPECT_EQ("Hello!", manager->getSettingText(sdkId, "greeting"));
	EXPECT_EQ(DCAPI2_OK, manager->setSettingText(sdkId, "greeting", "Howdy"));
	EXPECT_TRUE(waitUntil([&] { return answer(hub, *manager, "/hello") == "Howdy"; })) << answer(hub, *manager, "/hello");

	// The menu item and the log tab it asked for.
	const auto items = manager->menuItems(DCAPI2_MENU_PLUGINS);
	ASSERT_EQ(1u, items.size());
	EXPECT_EQ("Hello: how much was said?", items[0].label);
	EXPECT_EQ(sdkId, items[0].owner);
	// The tab is opened when the interface says it is up (the plugin's own thread does it).
	ASSERT_TRUE(waitUntil([&] { std::lock_guard<std::mutex> lock(ui.mutex); return ui.logs.size() == 1; }));
	EXPECT_EQ("Hello", ui.logs[0].title);
	const auto logId = ui.logs[0].id;
	EXPECT_TRUE(waitUntil([&] { return ui.log(logId).lines.size() == 1; })) << "the line the plugin writes when the tab is open";

	// What is said in the hub is counted; it is written to the log only when the setting is on.
	hub.client->emulateCommand("$MyINFO $ALL alice some description<DCPP V:1.0,M:A,H:1/0/0,S:3>$ $LAN(T3)\x01$alice@example.com$1234567$");
	hub.client->emulateCommand("<alice> first");
	const auto counted = [&](const string& text) {
		return waitUntil([&] {
			manager->activateMenuItem(items[0].id, 0, 0);
			std::lock_guard<std::mutex> lock(ui.mutex);
			return !ui.notices.empty() && ui.notices.back().second == text;
		});
	};
	EXPECT_TRUE(counted("1 chat messages seen since the plugin started"));
	EXPECT_EQ("Hello: Chat count", ui.notices.back().first) << "a notice carries the name of the plugin";
	EXPECT_EQ(1u, ui.log(logId).lines.size()) << "log_chat is off";
	EXPECT_EQ(DCAPI2_OK, manager->setSettingText(sdkId, "log_chat", "1"));
	// The setting reaches the plugin on its own thread: say things until the log has the line.
	EXPECT_TRUE(waitUntil([&] {
		hub.client->emulateCommand("<alice> second");
		return ui.log(logId).lines.size() > 1;
	}));
	EXPECT_EQ((std::pair<int, string>(DCAPI2_SEV_INFO, "alice: second")), ui.log(logId).lines[1]);

	// The items in the menu of a hub window and in the menu of a user answer in the hub's window.
	const string url = "dchub://127.0.0.1:1";
	const auto hubId = PluginManager::hubId(*hub.client);
	const auto hubItems = manager->menuItems(DCAPI2_MENU_HUB);
	const auto userItems = manager->menuItems(DCAPI2_MENU_USER);
	ASSERT_EQ(1u, hubItems.size());
	ASSERT_EQ(1u, userItems.size());
	EXPECT_EQ("Hello: greet this hub", hubItems[0].label);
	EXPECT_EQ("Hello: greet this user", userItems[0].label);
	const auto lastLine = [&] { const auto lines = hub.listener.copy(); return lines.empty() ? string() : lines.back().second; };
	EXPECT_TRUE(manager->activateMenuItem(hubItems[0].id, hubId, 0));
	EXPECT_EQ("Howdy " + url, lastLine()) << "the name of a hub that has none is its address";
	const auto aliceId = manager->userIdOf(ClientManager::getInstance()->makeCid("alice", url), url);
	ASSERT_NE(0u, aliceId);
	EXPECT_TRUE(manager->activateMenuItem(userItems[0].id, hubId, aliceId));
	EXPECT_EQ("Howdy alice", lastLine());

	// Taking the plugin away takes away what it added; starting it again gives it all back.
	manager->disablePlugin(sdkId);
	EXPECT_FALSE(manager->isRunning(sdkId));
	EXPECT_TRUE(manager->commandList().empty());
	EXPECT_TRUE(manager->menuItems(DCAPI2_MENU_PLUGINS).empty());
	EXPECT_TRUE(manager->menuItems(DCAPI2_MENU_HUB).empty());
	EXPECT_TRUE(manager->menuItems(DCAPI2_MENU_USER).empty());
	EXPECT_TRUE(ui.log(logId).closed);
	EXPECT_EQ("(not handled)", answer(hub, *manager, "/hello"));
	manager->enablePlugin(sdkId);
	EXPECT_TRUE(manager->isRunning(sdkId)) << manager->getPlugin(sdkId).error;
	EXPECT_EQ("Howdy", answer(hub, *manager, "/hello")) << "the settings are the user's, the plugin starts from them";
	EXPECT_EQ(1u, manager->menuItems(DCAPI2_MENU_PLUGINS).size());
	EXPECT_TRUE(waitUntil([&] { std::lock_guard<std::mutex> lock(ui.mutex); return ui.logs.size() == 2; })) << "a tab again: the interface is still up";
}

// What a plugin that sends too much is told, and that a refused call has not sent anything.
TEST_F(Dcapi2Sdk, CallsThatSendAreLimitedForEachPlugin) {
	SdkHub hub;
	const string url = "dchub://127.0.0.1:1";
	const dcapi2_id hubId = hub.client->pluginId;
	hub.client->emulateCommand("$MyINFO $ALL alice some description<DCPP V:1.0,M:A,H:1/0/0,S:3>$ $LAN(T3)\x01$alice@example.com$1234567$");
	PluginProbe probe(DCAPI2_CAP_CHAT_WRITE | DCAPI2_CAP_HUB_READ | DCAPI2_CAP_HUB_CONTROL);
	probe.start();
	const auto* table = probe.host;
	auto* session = probe.session;
	const dcapi2::Host host(session, table);
	const auto userId = host.find_user(ClientManager::getInstance()->makeCid("alice", url).toBase32(), url);
	ASSERT_TRUE(userId.has_value());

	// A hub that is not connected takes nothing: these calls are refused before they count.
	EXPECT_EQ(DCAPI2_E_STATE, table->chat_send(session, hubId, PluginProbe::str("hello"), 0));
	EXPECT_EQ(DCAPI2_E_STATE, table->hub_send_raw(session, hubId, PluginProbe::bytes("$Quit x")));
	EXPECT_EQ(DCAPI2_E_STATE, table->hub_emulate(session, hubId, PluginProbe::bytes("<alice> hi")));

	// A hundred calls a second that send, whichever they are (the private message goes as far as the hub; that the hub is
	// not connected is not what is looked at here).
	const auto begin = std::chrono::steady_clock::now();
	int limited = 0;
	for(int i = 0; i < 150; ++i) {
		const auto status = table->pm_send(session, *userId, PluginProbe::str("hello"), 0);
		if(status == DCAPI2_E_LIMIT) ++limited;
		else EXPECT_EQ(DCAPI2_E_FAIL, status) << "the hub is not connected";
	}
	const bool quick = std::chrono::steady_clock::now() - begin < std::chrono::milliseconds(500);
	EXPECT_GT(limited, 0);
	if(quick) { EXPECT_EQ(50, limited); }

	// Another plugin has a limit of its own, and the window opens again.
	PluginProbe other(DCAPI2_CAP_CHAT_WRITE | DCAPI2_CAP_HUB_READ, "{7a1d9d7e-6a3e-4c6f-9d63-2f2a1c1f0004}");
	other.start();
	const dcapi2::Host otherHost(other.session, other.host);
	const auto otherUser = otherHost.find_user(ClientManager::getInstance()->makeCid("alice", url).toBase32(), url);
	ASSERT_TRUE(otherUser.has_value());
	EXPECT_EQ(DCAPI2_E_FAIL, other.host->pm_send(other.session, *otherUser, PluginProbe::str("hello"), 0));
	std::this_thread::sleep_for(std::chrono::milliseconds(1100));
	EXPECT_EQ(DCAPI2_E_FAIL, table->pm_send(session, *userId, PluginProbe::str("hello"), 0)) << "a second later it is allowed again";
}

// hub_emulate on a hub that has a connection: the call returns at once, the line is handled on the hub's own thread, observers
// see what comes of it and interceptors are not asked (it is the plugin's own doing, like a message it sends).
TEST_F(Dcapi2Sdk, AnEmulatedLineIsHandledOnTheThreadOfTheHubAndInterceptorsAreNotAskedAboutIt) {
	ConnectedHub hub;
	ASSERT_TRUE(waitUntil([&] { return hub.client->isConnected(); })) << "the hub did not reach the socket of the test";
	const dcapi2_id hubId = hub.client->pluginId;

	PluginProbe probe(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_INTERCEPT | DCAPI2_CAP_HUB_READ | DCAPI2_CAP_HUB_CONTROL);
	probe.start();
	const dcapi2::Host host(probe.session, probe.host);
	std::mutex mutex;
	vector<string> observed;
	std::atomic<int> intercepted { 0 };
	auto observer = host.observe<dcapi2_chat_event>(DCAPI2_EV_CHAT_IN, [&](const dcapi2_chat_event& event) {
		std::lock_guard<std::mutex> lock(mutex);
		observed.push_back(string(dcapi2::view(event.nick)) + ": " + string(dcapi2::view(event.text)));
	});
	auto interceptor = host.intercept<dcapi2_chat_event>(DCAPI2_EV_CHAT_IN, [&](const dcapi2_chat_event&, dcapi2_intercept_ctx&) -> int32_t {
		++intercepted;
		return DCAPI2_PASS;
	});
	ASSERT_TRUE(observer);
	ASSERT_TRUE(interceptor);
	const auto observedCount = [&] { std::lock_guard<std::mutex> lock(mutex); return observed.size(); };

	// One line, as a hub sends it: no line, or two lines in one call, is not that.
	EXPECT_EQ(DCAPI2_E_ARG, host.hub_emulate(hubId, ""));
	EXPECT_EQ(DCAPI2_E_ARG, host.hub_emulate(hubId, "<alice> one|<alice> two"));

	// The user first, then what the user says: the lines are handled in the order they were given. (The $MyINFO of a hub holds a
	// control character: a line is bytes.)
	EXPECT_EQ(DCAPI2_OK, host.hub_emulate(hubId, "$MyINFO $ALL alice some description<DCPP V:1.0,M:A,H:1/0/0,S:3>$ $LAN(T3)\x01$alice@example.com$1234567$"));
	EXPECT_EQ(DCAPI2_OK, host.hub_emulate(hubId, "<alice> through the plugin"));
	ASSERT_TRUE(waitUntil([&] { return hub.listener.count() == 1; })) << "the line was not handled";
	{
		std::lock_guard<std::mutex> lock(hub.listener.mutex);
		EXPECT_NE(std::string::npos, hub.listener.messages[0].find("through the plugin"));
		EXPECT_NE(std::this_thread::get_id(), hub.listener.threads[0]) << "handled on the thread of the hub's socket, not on the caller's";
	}
	ASSERT_TRUE(waitUntil([&] { return observedCount() == 1; }));
	{
		std::lock_guard<std::mutex> lock(mutex);
		EXPECT_EQ("alice: through the plugin", observed[0]) << "observers see what comes of it";
	}
	EXPECT_EQ(0, intercepted.load()) << "interceptors are not asked about what the plugin does itself";

	// A line that is not the plugin's doing is offered to interceptors.
	hub.client->emulateCommand("<alice> not through the plugin");
	ASSERT_TRUE(waitUntil([&] { return observedCount() == 2; }));
	EXPECT_EQ(1, intercepted.load());

	// The hub is closed with a line waiting: nothing is handled afterwards, and nothing breaks.
	EXPECT_EQ(DCAPI2_OK, host.hub_emulate(hubId, "<alice> last words"));
}

// chat_send and pm_send on a hub that is logged in (the test is the hub, and says what a hub says to a client that logs in): what a
// plugin says reaches the hub as what the user would have said, with the nick of the user.
TEST_F(Dcapi2Sdk, WhatAPluginSaysInAHubIsSaidToTheHubAsTheUserWouldSayIt) {
	SettingsManager::getInstance()->set(SettingsManager::NICK, "TestNick");
	ConnectedHub hub;
	ASSERT_TRUE(waitUntil([&] { return hub.client->isConnected(); })) << "the hub did not reach the socket of the test";
	ASSERT_TRUE(hub.take()) << "the socket of the test did not get the connection";
	const dcapi2_id hubId = hub.client->pluginId;
	ASSERT_TRUE(hub.login("TestNick", "alice")) << "the client is logged in";

	PluginProbe probe(DCAPI2_CAP_CHAT_WRITE | DCAPI2_CAP_HUB_READ);
	probe.start();
	const dcapi2::Host host(probe.session, probe.host);
	const auto cid = ClientManager::getInstance()->makeCid("alice", hub.url).toBase32();
	ASSERT_TRUE(waitUntil([&] { return host.find_user(cid, hub.url).has_value(); })) << "the user of the hub is known";
	const auto userId = *host.find_user(cid, hub.url);

	EXPECT_EQ(DCAPI2_OK, host.chat_send(hubId, "hello hub"));
	EXPECT_EQ(DCAPI2_OK, host.chat_send(hubId, "waves", true));
	EXPECT_EQ(DCAPI2_OK, host.pm_send(userId, "psst"));
	const auto data = hub.receive("psst|");
	EXPECT_NE(string::npos, data.find("<TestNick> hello hub|")) << data;
	EXPECT_NE(string::npos, data.find("<TestNick> /me waves|")) << "third person is /me " << data;
	EXPECT_NE(string::npos, data.find("$To: alice From: TestNick $<TestNick> psst|")) << data;
	EXPECT_EQ(DCAPI2_E_ARG, host.chat_send(hubId, "")) << "nothing to say";
}

// hub_send_raw and hub_close on a hub that has a connection: what is sent reaches the socket with the separator of the protocol,
// observers of the traffic see it and interceptors are not asked (it is the plugin's own doing); a line of the program's own is
// offered to interceptors; a hub the plugin closes is closed.
TEST_F(Dcapi2Sdk, WhatAPluginSendsToAHubReachesItsSocketAndOnlyObserversSeeIt) {
	ConnectedHub hub;
	ASSERT_TRUE(waitUntil([&] { return hub.client->isConnected(); })) << "the hub did not reach the socket of the test";
	ASSERT_TRUE(hub.take()) << "the socket of the test did not get the connection";
	const dcapi2_id hubId = hub.client->pluginId;

	PluginProbe probe(DCAPI2_CAP_HUB_READ | DCAPI2_CAP_HUB_CONTROL | DCAPI2_CAP_NET_TAP | DCAPI2_CAP_NET_INTERCEPT);
	probe.start();
	const dcapi2::Host host(probe.session, probe.host);
	std::mutex mutex;
	vector<string> observed;
	std::atomic<int> intercepted { 0 };
	auto observer = host.observe<dcapi2_net_event>(DCAPI2_EV_NET_HUB_OUT, [&](const dcapi2_net_event& event) {
		std::lock_guard<std::mutex> lock(mutex);
		observed.push_back(string(dcapi2::view(event.payload)));
	});
	auto interceptor = host.intercept<dcapi2_net_event>(DCAPI2_EV_NET_HUB_OUT, [&](const dcapi2_net_event&, dcapi2_intercept_ctx&) -> int32_t {
		++intercepted;
		return DCAPI2_PASS;
	});
	ASSERT_TRUE(observer);
	ASSERT_TRUE(interceptor);

	// One line, without the separator inside; the host adds the separator of NMDC.
	EXPECT_EQ(DCAPI2_E_ARG, host.hub_send_raw(hubId, "$One|$Two"));
	EXPECT_EQ(DCAPI2_OK, host.hub_send_raw(hubId, "$Raw first"));
	EXPECT_EQ(DCAPI2_OK, host.hub_send_raw(hubId, "$Raw second"));
	EXPECT_EQ("$Raw first|$Raw second|", hub.receive("$Raw second|"));
	EXPECT_TRUE(waitUntil([&] { std::lock_guard<std::mutex> lock(mutex); return observed.size() == 2; }));
	{
		std::lock_guard<std::mutex> lock(mutex);
		ASSERT_EQ(2u, observed.size());
		EXPECT_EQ("$Raw first", observed[0]) << "observers see the line without its separator";
		EXPECT_EQ("$Raw second", observed[1]);
	}
	EXPECT_EQ(0, intercepted.load()) << "interceptors are not asked about what the plugin sends itself";

	// What the program sends is offered to interceptors (this one passes it on).
	hub.client->send("$Program's own|", 15);
	EXPECT_EQ("$Program's own|", hub.receive("own|"));
	EXPECT_EQ(1, intercepted.load());

	// Closing the hub turns auto-reconnect off and ends the connection.
	EXPECT_EQ(DCAPI2_OK, host.hub_close(hubId));
	EXPECT_TRUE(waitUntil([&] { return !hub.client->isConnected(); })) << "the hub is still connected";
	EXPECT_FALSE(hub.client->getAutoReconnect());
	EXPECT_EQ(DCAPI2_E_STATE, host.hub_send_raw(hubId, "$Too late")) << "nothing is sent to a hub that is not connected";
}

// queue_add_list for a user that a hub announced: the file list of that user is in the queue, with the user as its source. (Nothing
// is downloaded: the connection manager only has the request, as the timers of the program do not run in a test.)
TEST_F(Dcapi2Sdk, AFileListThatAPluginQueuesIsOfTheUserItNamesAndIsInTheQueue) {
	SettingsManager::getInstance()->set(SettingsManager::NICK, "TestNick");
	ConnectionsScope connections;     // before the hub: it waits for every socket to be gone, and the hub's goes with the hub
	ConnectedHub hub;
	ASSERT_TRUE(waitUntil([&] { return hub.client->isConnected(); })) << "the hub did not reach the socket of the test";
	ASSERT_TRUE(hub.take()) << "the socket of the test did not get the connection";
	ASSERT_TRUE(hub.login("TestNick", "alice")) << "the client is logged in";

	PluginProbe probe(DCAPI2_CAP_QUEUE_WRITE | DCAPI2_CAP_HUB_READ | DCAPI2_CAP_CORE_STATS);
	probe.start();
	const dcapi2::Host host(probe.session, probe.host);
	const auto cid = ClientManager::getInstance()->makeCid("alice", hub.url);
	ASSERT_TRUE(waitUntil([&] { return host.find_user(cid.toBase32(), hub.url).has_value(); })) << "the user of the hub is known";
	const auto userId = *host.find_user(cid.toBase32(), hub.url);
	const auto alice = ClientManager::getInstance()->findUser(cid);
	ASSERT_TRUE(alice);

	const auto listsOf = [&] {
		int count = 0;
		QueueManager::getInstance()->lockedOperation([&](const QueueItem::StringMap& queue) {
			for(const auto& entry: queue) {
				if(entry.second->isSet(QueueItem::FLAG_USER_LIST) && entry.second->isSource(alice)) ++count;
			}
		});
		return count;
	};
	EXPECT_EQ(0, listsOf());
	EXPECT_EQ(DCAPI2_E_ARG, host.queue_add_list(userId, 1)) << "the flags are reserved";
	EXPECT_EQ(0, listsOf()) << "a refused call has queued nothing";
	EXPECT_EQ(DCAPI2_E_STALE, host.queue_add_list(userId + 1000000));
	EXPECT_EQ(DCAPI2_OK, host.queue_add_list(userId));
	EXPECT_EQ(1, listsOf()) << "the file list of alice, with alice as its source";

	// The statistics are of this program now: one hub that is logged in (not one that the user operates), one item in the queue.
	const auto stats = host.stats();
	ASSERT_TRUE(stats.has_value());
	EXPECT_EQ(1u, stats->hubs);
	EXPECT_EQ(0u, stats->hubs_op);
	EXPECT_EQ(1u, stats->queue_items);
	EXPECT_EQ(static_cast<uint32_t>(SETTING(SLOTS)), stats->upload_slots_total);
	EXPECT_EQ(0u, stats->downloads_running);
}

// peer_info, peer_send and peer_close on connections that exist: a plugin that may only tap sees them and does no more; one that
// may intercept sends lines that fit the connection and the state it is in, and closes it.
TEST_F(Dcapi2Sdk, APluginLooksAtPeerConnectionsSendsToThemAndClosesThemOnlyAsItMay) {
	SocketEnvironment environment;    // first: the sockets need it, and it is the last to go
	ConnectionsScope connections;
	PeerSide peers;
	Socket adcRemote(Socket::TYPE_TCP), nmdcRemote(Socket::TYPE_TCP), privateRemote(Socket::TYPE_TCP);
	const auto adc = peers.connect(adcRemote, false);
	const auto nmdc = peers.connect(nmdcRemote, true);
	const auto privateTransfer = peers.connect(privateRemote, false, true);
	ASSERT_NE(0u, adc);
	ASSERT_NE(0u, nmdc);
	ASSERT_NE(0u, privateTransfer);

	// Looking is net.tap; nothing else is done with it.
	{
		PluginProbe tapper(DCAPI2_CAP_NET_TAP);
		tapper.start();
		const dcapi2::Host host(tapper.session, tapper.host);
		const auto info = host.peer(adc);
		ASSERT_TRUE(info.has_value());
		EXPECT_EQ(adc, info->id);
		EXPECT_EQ(0u, info->user) << "the peer has not said who it is";
		EXPECT_EQ(DCAPI2_PROTO_ADC, info->protocol);
		EXPECT_EQ("127.0.0.1", info->ip);
		EXPECT_NE(0u, info->port);
		EXPECT_EQ(0u, info->flags & DCAPI2_NETF_TLS);
		EXPECT_EQ(DCAPI2_PROTO_NMDC, host.peer(nmdc).value_or(dcapi2::PeerInfo()).protocol);
		EXPECT_FALSE(host.peer(adc + 1000000).has_value()) << "an ID that no connection has";
		EXPECT_EQ(DCAPI2_E_DENIED, host.peer_send(adc, "CSUP ADBASE"));
		EXPECT_EQ(DCAPI2_E_DENIED, host.peer_close(adc));
		EXPECT_TRUE(PeerSide::exists(adc));
	}

	PluginProbe probe(DCAPI2_CAP_NET_TAP | DCAPI2_CAP_NET_INTERCEPT);
	probe.start();
	const dcapi2::Host host(probe.session, probe.host);
	std::mutex mutex;
	vector<string> observed;
	std::atomic<int> intercepted { 0 };
	auto observer = host.observe<dcapi2_net_event>(DCAPI2_EV_NET_PEER_OUT, [&](const dcapi2_net_event& event) {
		std::lock_guard<std::mutex> lock(mutex);
		observed.push_back(string(dcapi2::view(event.payload)));
	});
	auto interceptor = host.intercept<dcapi2_net_event>(DCAPI2_EV_NET_PEER_OUT, [&](const dcapi2_net_event&, dcapi2_intercept_ctx&) -> int32_t {
		++intercepted;
		return DCAPI2_PASS;
	});
	ASSERT_TRUE(observer);
	ASSERT_TRUE(interceptor);

	// ADC: one command that the state of the connection allows (the handshake has not got further than SUP).
	EXPECT_EQ(DCAPI2_OK, host.peer_send(adc, "CSUP ADBASE ADTIGR"));
	EXPECT_EQ(DCAPI2_E_STATE, host.peer_send(adc, "CGET file TTH/AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA 0 -1"))
		<< "CGET is for a connection that has finished its handshake: nothing is sent, and the plugin is told";
	EXPECT_EQ(DCAPI2_E_ARG, host.peer_send(adc, "this is not a command"));
	EXPECT_EQ(DCAPI2_E_ARG, host.peer_send(adc, ""));
	EXPECT_EQ(DCAPI2_E_ARG, host.peer_send(adc, "CSUP ADBASE\nCSUP ADTIGR")) << "one line only";
	EXPECT_EQ(DCAPI2_E_DENIED, host.peer_send(adc, "CPFT whatever")) << "the records of Private Send have a path of their own";
	EXPECT_EQ(DCAPI2_OK, host.peer_send(adc, "CSTA 000 done"));
	EXPECT_EQ("CSUP ADBASE ADTIGR\nCSTA 000 done\n", receiveFrom(adcRemote, "done\n")) << "what was refused was not sent";

	// NMDC: a line as it is, and the separator is added.
	EXPECT_EQ(DCAPI2_OK, host.peer_send(nmdc, "$Test line"));
	EXPECT_EQ(DCAPI2_E_ARG, host.peer_send(nmdc, "$One|$Two")) << "one line only";
	EXPECT_EQ(DCAPI2_E_DENIED, host.peer_send(nmdc, "CPFT whatever"));
	EXPECT_EQ("$Test line|", receiveFrom(nmdcRemote, "line|"));

	// A Private Send connection has no raw lines.
	EXPECT_EQ(DCAPI2_E_DENIED, host.peer_send(privateTransfer, "CSUP ADBASE"));

	// An ID of something else, and one of nothing.
	EXPECT_EQ(DCAPI2_E_STALE, host.peer_send(0, "CSUP ADBASE"));
	EXPECT_EQ(DCAPI2_E_STALE, host.peer_send(adc + 1000000, "CSUP ADBASE"));
	EXPECT_FALSE(host.peer(privateTransfer + 1000000).has_value());

	// The plugin's own lines are seen by observers and not offered to interceptors; the program's own are offered.
	EXPECT_TRUE(waitUntil([&] { std::lock_guard<std::mutex> lock(mutex); return observed.size() == 3; }));
	{
		std::lock_guard<std::mutex> lock(mutex);
		ASSERT_EQ(3u, observed.size()) << "the three lines that were sent";
		EXPECT_EQ("CSUP ADBASE ADTIGR", observed[0]);
		EXPECT_EQ("CSTA 000 done", observed[1]);
		EXPECT_EQ("$Test line", observed[2]);
	}
	EXPECT_EQ(0, intercepted.load()) << "interceptors are not asked about what the plugin sends itself";
	ConnectionManager::getInstance()->withConnection(nmdc, [](UserConnection& connection) { connection.send("$Program's own|"); });
	EXPECT_EQ("$Program's own|", receiveFrom(nmdcRemote, "own|"));
	EXPECT_EQ(1, intercepted.load());

	// Closing: the peer sees its connection end, and the ID is stale after that.
	EXPECT_EQ(DCAPI2_OK, host.peer_close(adc));
	EXPECT_EQ(DCAPI2_OK, host.peer_close(nmdc, true));
	EXPECT_TRUE(waitUntil([&] { return !PeerSide::exists(adc) && !PeerSide::exists(nmdc); })) << "the connections are still there";
	const auto ended = [](Socket& remote) {
		try {
			for(int waited = 0; waited < 5000; waited += 50) {
				if(!remote.wait(50, true, false).first) continue;
				char buffer[256];
				if(remote.read(buffer, sizeof(buffer)) == 0) return true;     // the program closed it
			}
		} catch(const SocketException&) { return true; }                       // a reset ends it all the same
		return false;
	};
	EXPECT_TRUE(ended(adcRemote)) << "the peer still has its connection";
	EXPECT_TRUE(ended(nmdcRemote)) << "the peer still has its connection (closed without waiting)";
	EXPECT_EQ(DCAPI2_E_STALE, host.peer_close(adc));
	EXPECT_EQ(DCAPI2_E_STALE, host.peer_send(adc, "CSUP ADBASE"));
	EXPECT_FALSE(host.peer(adc).has_value());
}

// The SDK's C++ wrapper against the real host: what it turns the packed records and the calls into.
TEST_F(Dcapi2Sdk, TheWrapperTurnsWhatTheHostPacksIntoValues) {
	SdkHub hub;
	const string url = "dchub://127.0.0.1:1";
	const dcapi2_id hubId = hub.client->pluginId;
	PluginProbe probe(DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_WRITE | DCAPI2_CAP_CHAT_INTERCEPT | DCAPI2_CAP_HUB_READ |
		DCAPI2_CAP_HUB_CONTROL | DCAPI2_CAP_QUEUE_READ | DCAPI2_CAP_QUEUE_WRITE | DCAPI2_CAP_CORE_STATS);
	probe.start();
	const dcapi2::Host host(probe.session, probe.host);

	const auto info = host.info();
	ASSERT_TRUE(info.has_value());
	EXPECT_EQ(static_cast<uint32_t>(DCAPI2_MAJOR), info->api_major);
	EXPECT_EQ(static_cast<uint32_t>(DCAPI2_MINOR), info->api_minor);
	EXPECT_EQ(string(APPNAME), info->host_name);
	EXPECT_EQ(string(PluginPackage::hostPlatform()), info->platform);
	EXPECT_EQ(static_cast<uint32_t>(DCAPI2_HOSTF_UI), info->flags & DCAPI2_HOSTF_UI) << "the fixture has an interface";

	// hubs
	EXPECT_EQ((vector<dcapi2_id> { hubId }), host.hubs());
	EXPECT_EQ(hubId, host.find_hub(url).value_or(0));
	EXPECT_FALSE(host.find_hub("dchub://nowhere:1").has_value());
	const auto hubInfo = host.hub(hubId);
	ASSERT_TRUE(hubInfo.has_value());
	EXPECT_EQ(hubId, hubInfo->id);
	EXPECT_EQ(url, hubInfo->url);
	EXPECT_EQ(DCAPI2_PROTO_NMDC, hubInfo->protocol);
	EXPECT_EQ(1u, hubInfo->port);
	EXPECT_FALSE(host.hub(hubId + 12345).has_value());

	// users
	hub.client->emulateCommand("$MyINFO $ALL alice some description<DCPP V:1.0,M:A,H:1/0/0,S:3>$ $LAN(T3)\x01$alice@example.com$1234567$");
	const auto cid = ClientManager::getInstance()->makeCid("alice", url).toBase32();
	const auto userId = host.find_user(cid, url);
	ASSERT_TRUE(userId.has_value());
	EXPECT_FALSE(host.find_user(cid, "dchub://nowhere:1").has_value());
	const auto user = host.user(*userId);
	ASSERT_TRUE(user.has_value());
	EXPECT_EQ(*userId, user->id);
	EXPECT_EQ("alice", user->nick);
	EXPECT_EQ(cid, user->cid);
	EXPECT_EQ(hubId, user->hub);
	EXPECT_EQ(url, user->hub_url);
	EXPECT_EQ(DCAPI2_PROTO_NMDC, user->protocol);

	// settings: the three types, text with more than ASCII, a value that needs the second call, empty, removed
	EXPECT_EQ(DCAPI2_OK, host.set_string("text", "h\xC3\xA9llo w\xC3\xB6rld"));
	EXPECT_EQ("h\xC3\xA9llo w\xC3\xB6rld", host.get_string("text").value_or("(missing)"));
	EXPECT_EQ(DCAPI2_OK, host.set_int("number", -42));
	EXPECT_EQ(-42, host.get_int("number").value_or(0));
	EXPECT_EQ(DCAPI2_OK, host.set_bool("flag", true));
	EXPECT_TRUE(host.get_bool("flag").value_or(false));
	const string big(1000, 'x');
	EXPECT_EQ(DCAPI2_OK, host.set_string("big", big));
	EXPECT_EQ(big, host.get_string("big").value_or("(missing)"));
	EXPECT_EQ(DCAPI2_OK, host.set_string("empty", ""));
	EXPECT_EQ("", host.get_string("empty").value_or("(missing)"));
	EXPECT_EQ(DCAPI2_OK, host.remove("text"));
	EXPECT_FALSE(host.get_string("text").has_value());
	EXPECT_FALSE(host.get_int("nothing-here").has_value());

	// events: a typed observer and interceptor, and what giving the handle back does
	std::mutex mutex;
	vector<string> seen;
	std::atomic<int> intercepted { 0 };
	auto observer = host.observe<dcapi2_chat_event>(DCAPI2_EV_CHAT_IN, [&](const dcapi2_chat_event& event) {
		std::lock_guard<std::mutex> lock(mutex);
		seen.push_back(string(dcapi2::view(event.nick)) + ": " + string(dcapi2::view(event.text)));
	});
	auto interceptor = host.intercept<dcapi2_chat_event>(DCAPI2_EV_CHAT_IN, [&](const dcapi2_chat_event& event, dcapi2_intercept_ctx&) -> int32_t {
		++intercepted;
		return dcapi2::view(event.text) == "swallow me" ? DCAPI2_CONSUME : DCAPI2_PASS;
	});
	ASSERT_TRUE(observer);
	ASSERT_TRUE(interceptor);
	hub.client->emulateCommand("<alice> hi there");
	hub.client->emulateCommand("<alice> swallow me");
	const auto seenCount = [&] { std::lock_guard<std::mutex> lock(mutex); return seen.size(); };
	EXPECT_TRUE(waitUntil([&] { return seenCount() == 2; }));
	EXPECT_EQ(2, intercepted.load());
	{
		std::lock_guard<std::mutex> lock(mutex);
		ASSERT_EQ(2u, seen.size());
		EXPECT_EQ("alice: hi there", seen[0]);
		EXPECT_EQ("alice: swallow me", seen[1]) << "an observer sees what an interceptor consumes";
	}
	observer.reset();
	interceptor.reset();
	EXPECT_FALSE(observer);
	hub.client->emulateCommand("<alice> after");
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	EXPECT_EQ(2u, seenCount()) << "nothing is called after the handle is given back";
	EXPECT_EQ(2, intercepted.load());

	// the queue: items are named by target path, and only inside the download folder
	const auto downloads = directory / "Downloads";
	fs::create_directories(downloads);
	SettingsManager::getInstance()->set(SettingsManager::DOWNLOAD_DIRECTORY, fromFsPath(downloads) + "/");
	const string tth = "LWPNACQDBZRYXW3VHJVCJ64QBZNGHOHHHZWCLNQ";    // any hash but the null one
	const auto target = fromFsPath(downloads / "file.bin");
	EXPECT_EQ(DCAPI2_E_ARG, host.queue_add_file(tth, 100, fromFsPath(directory / "outside.bin"))) << "not in the download folder";
	ASSERT_EQ(DCAPI2_OK, host.queue_add_file(tth, 1234, target));
	const auto item = host.queue_item(target);
	ASSERT_TRUE(item.has_value());
	EXPECT_EQ(1234u, item->file_size);
	EXPECT_EQ(tth, item->tth);
	EXPECT_EQ(target, item->target);
	EXPECT_EQ(DCAPI2_OK, host.queue_set_priority(target, 5));
	EXPECT_EQ(5, host.queue_item(target)->priority);
	bool paused = false;
	EXPECT_EQ(DCAPI2_OK, host.queue_pause(target, true, &paused));
	EXPECT_TRUE(paused);
	EXPECT_EQ(0, host.queue_item(target)->priority);
	EXPECT_EQ(DCAPI2_OK, host.queue_pause(target, false, &paused));
	EXPECT_FALSE(paused);
	EXPECT_EQ(DCAPI2_E_NOTFOUND, host.queue_pause(fromFsPath(downloads / "nothing.bin"), true, &paused));
	EXPECT_EQ(DCAPI2_OK, host.queue_remove(target));
	EXPECT_FALSE(host.queue_item(target).has_value());

	// A plugin cannot read where the download folder is, so a target without a drive or a root is inside it.
	EXPECT_EQ(DCAPI2_E_ARG, host.queue_add_file(tth, 100, "../escape.bin")) << "not out of the folder";
	EXPECT_EQ(DCAPI2_E_ARG, host.queue_add_file(tth, 100, "movies/../../escape.bin"));
	EXPECT_EQ(DCAPI2_E_ARG, host.queue_add_file(tth, 100, "movies/")) << "a file, not a folder";
	ASSERT_EQ(DCAPI2_OK, host.queue_add_file(tth, 55, "movies/relative.bin"));
	const auto relativeTarget = fromFsPath(downloads / "movies" / "relative.bin");
	const auto relative = host.queue_item("movies/relative.bin");
	ASSERT_TRUE(relative.has_value());
	EXPECT_EQ(relativeTarget, relative->target) << "the queue keeps the whole path";
	EXPECT_EQ(55u, relative->file_size);
	EXPECT_TRUE(host.queue_item(relativeTarget).has_value()) << "and it answers to that path too";
	EXPECT_EQ(DCAPI2_OK, host.queue_remove("movies/relative.bin"));
	EXPECT_FALSE(host.queue_item(relativeTarget).has_value());

	// statistics
	const auto stats = host.stats();
	ASSERT_TRUE(stats.has_value());
	EXPECT_EQ(0u, stats->queue_items);

	// a plugin without the capability is told so, and the wrapper says nothing more than the status
	PluginProbe bare(0, "{7a1d9d7e-6a3e-4c6f-9d63-2f2a1c1f0003}");
	bare.start();
	const dcapi2::Host bareHost(bare.session, bare.host);
	EXPECT_TRUE(bareHost.hubs().empty());
	EXPECT_FALSE(bareHost.hub(hubId).has_value());
	EXPECT_FALSE(bareHost.stats().has_value());
	EXPECT_EQ(DCAPI2_E_DENIED, bareHost.queue_remove(target));
	dcapi2_status status = DCAPI2_OK;
	EXPECT_FALSE(bareHost.observe(DCAPI2_EV_CHAT_IN, [](int32_t, const void*) { }, nullptr, &status));
	EXPECT_EQ(DCAPI2_E_DENIED, status);
}
