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

// The web server's connection layer over real loopback sockets: HTTP, WebSocket, TLS, limits and shutdown.
#include "testbase.h"

#ifdef _WIN32

#include <atomic>
#include <chrono>
#include <filesystem>
#include <thread>

#include <dcpp/connection/socket/SSLSocket.h>
#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/core/io/FsPath.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/web/api/OrderedTasks.h>
#include <dcpp/web/server/TaskPool.h>
#include <dcpp/web/server/WebEncoding.h>
#include <dcpp/web/server/WebServer.h>
#include <dcpp/web/server/WebSocketCodec.h>
#include <dcpp/web/server/WebTls.h>

#include "webtestclient.h"

using namespace dcpp;
using namespace dcpp::web;
using webtest::WebClient;
using webtest::clock_type;

namespace {

struct TestHandler : WebServerHandler {
	std::atomic<int> opened { 0 };
	std::atomic<int> closed { 0 };
	std::atomic<int> requests { 0 };

	size_t maxBodySize(const HttpRequest& r, const ConnectionInfo&) override {
		return r.path == "/big" ? 1 << 20 : 1024;
	}

	HttpResponse handleHttp(const HttpRequest& r, const ConnectionInfo& info) override {
		++requests;
		HttpResponse out;
		out.addHeader("Content-Type", "text/plain");
		if(r.path == "/boom") {
			throw std::runtime_error("handler failure");
		}
		out.body = "hello " + r.path + " body=" + std::to_string(r.body.size()) + (info.secure ? " tls" : " plain");
		return out;
	}

	bool acceptWebSocket(const HttpRequest& r, const ConnectionInfo&, HttpResponse& refusal) override {
		if(r.path == "/ws") {
			return true;
		}
		refusal.status = 404;
		refusal.body = "no such socket";
		return false;
	}

	void webSocketOpened(const std::shared_ptr<WebSocketConnection>&, const HttpRequest&) override { ++opened; }

	void webSocketMessage(const std::shared_ptr<WebSocketConnection>& s, const string& text) override {
		if(text == "close") {
			s->close(ws::CloseCode::Normal, "bye");
		} else if(text == "flood") {
			// More than the queue allows, without the test reading anything.
			string chunk(1024 * 1024, 'x');
			for(int i = 0; i < 40 && s->send(chunk); ++i) { }
		} else {
			s->send("echo:" + text);
		}
	}

	void webSocketClosed(const std::shared_ptr<WebSocketConnection>&) override { ++closed; }
};

} // namespace

class webserver : public ::testing::Test {
protected:
	std::filesystem::path base;
	TestHandler handler;
	std::unique_ptr<WebTlsContext> tls;

	void SetUp() override {
		WSADATA data {};
		ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
		base = std::filesystem::current_path() / "build" / ("dcpp-webserver-" + std::to_string(GetCurrentProcessId()));
		std::filesystem::remove_all(base);
		std::filesystem::create_directories(base);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path) {
			paths[static_cast<Util::Paths>(path)] = fromFsPath(base) + PATH_SEPARATOR;
		}
		Util::initialize(paths);
		SettingsManager::newInstance();
		LogManager::newInstance();
		TimerManager::newInstance();
		ClientManager::newInstance();
		CryptoManager::newInstance();
		SettingsManager::getInstance()->set(SettingsManager::TLS_CERTIFICATE_FILE, fromFsPath(base / "local.crt"));
		SettingsManager::getInstance()->set(SettingsManager::TLS_PRIVATE_KEY_FILE, fromFsPath(base / "local.key"));
		CryptoManager::getInstance()->loadCertificates();
		ASSERT_TRUE(CryptoManager::getInstance()->TLSOk());
	}

	void TearDown() override {
		tls.reset();
		CryptoManager::deleteInstance();
		ClientManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		WSACleanup();
		std::filesystem::remove_all(base);
	}

	string listenPlain(WebServer& server) { return server.listen("127.0.0.1", "0", nullptr); }

	string listenTls(WebServer& server) {
		tls = WebTlsContext::create("", "", fromFsPath(base / "web") + PATH_SEPARATOR);
		return server.listen("127.0.0.1", "0", tls->get());
	}

	static bool waitUntil(const std::function<bool ()>& f, int ms = 5000) {
		const auto deadline = clock_type::now() + std::chrono::milliseconds(ms);
		while(!f()) {
			if(clock_type::now() > deadline) {
				return false;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return true;
	}
};

TEST_F(webserver, bind_address_forms) {
	string a4, a6;
	bool v4 = false;
	WebServer::parseBindAddress("", a4, a6, v4);
	EXPECT_EQ("", a4); EXPECT_EQ("", a6); EXPECT_FALSE(v4);
	WebServer::parseBindAddress("localhost", a4, a6, v4);
	EXPECT_EQ("127.0.0.1", a4); EXPECT_EQ("::1", a6); EXPECT_FALSE(v4);
	WebServer::parseBindAddress("192.168.1.5", a4, a6, v4);
	EXPECT_EQ("192.168.1.5", a4); EXPECT_EQ("", a6); EXPECT_TRUE(v4);
	WebServer::parseBindAddress("fe80::1", a4, a6, v4);
	EXPECT_EQ("127.0.0.1", a4); EXPECT_EQ("fe80::1", a6); EXPECT_FALSE(v4);
	EXPECT_THROW(WebServer::parseBindAddress("example.com", a4, a6, v4), std::invalid_argument);
	EXPECT_THROW(WebServer::parseBindAddress("1.2.3", a4, a6, v4), std::invalid_argument);
	EXPECT_THROW(WebServer::parseBindAddress("1.2.3.4:80", a4, a6, v4), std::invalid_argument);
}

TEST_F(webserver, task_pool_runs_survives_exceptions_and_stops) {
	TaskPool pool;
	EXPECT_FALSE(pool.post([] { }));
	pool.start(3);
	std::atomic<int> ran { 0 };
	pool.post([] { throw std::runtime_error("ignored"); });
	for(int i = 0; i < 100; ++i) {
		EXPECT_TRUE(pool.post([&] { ++ran; }));
	}
	EXPECT_TRUE(waitUntil([&] { return ran == 100; }));
	pool.stop();
	EXPECT_FALSE(pool.running());
	EXPECT_FALSE(pool.post([] { }));
	pool.stop();
	pool.start(1);
	EXPECT_TRUE(pool.post([&] { ++ran; }));
	EXPECT_TRUE(waitUntil([&] { return ran == 101; }));
}

namespace {

/** Posts to the pool as it is destroyed, as what a dropped task holds may do. */
struct PostsWhenDestroyed {
	PostsWhenDestroyed(TaskPool& pool, std::atomic<int>& refused) : pool(pool), refused(refused) { }
	~PostsWhenDestroyed() {
		if(!pool.post([] { })) {
			++refused;
		}
	}
	TaskPool& pool;
	std::atomic<int>& refused;
};

}

TEST_F(webserver, task_pool_stop_drops_waiting_tasks_without_its_lock) {
	TaskPool pool;
	pool.start(1);

	// The one worker is busy until it is let go, so the tasks below wait in the queue.
	std::atomic<bool> busy { false };
	std::atomic<bool> release { false };
	ASSERT_TRUE(pool.post([&] {
		busy = true;
		while(!release) {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
	}));
	ASSERT_TRUE(waitUntil([&] { return busy.load(); }));

	std::atomic<int> ran { 0 };
	std::atomic<int> refused { 0 };
	for(int i = 0; i < 3; ++i) {
		auto holder = std::make_shared<PostsWhenDestroyed>(pool, refused);
		ASSERT_TRUE(pool.post([&ran, holder] { ++ran; }));
	}

	// stop() takes the queue at once and then waits for the busy worker.
	std::thread stopper([&] { pool.stop(); });
	ASSERT_TRUE(waitUntil([&] { return !pool.running(); }));
	release = true;
	stopper.join();

	// The waiting tasks didn't run; destroying them posted, which was refused rather than deadlocking.
	EXPECT_EQ(0, ran.load());
	EXPECT_EQ(3, refused.load());
	EXPECT_FALSE(pool.running());
}

TEST_F(webserver, ordered_tasks_start_again_after_a_dropped_drain) {
	// The executor keeps the drains it is given; the test runs them, or drops them as a stopping pool does.
	std::vector<std::function<void ()>> taken;
	auto tasks = std::make_shared<OrderedTasks>([&taken](std::function<void ()> f) {
		taken.push_back(std::move(f));
		return true;
	}, 10);

	int ran = 0;
	EXPECT_TRUE(tasks->post([&] { ++ran; }));
	EXPECT_TRUE(tasks->post([&] { ++ran; }));
	EXPECT_EQ(1u, taken.size());
	EXPECT_FALSE(tasks->idle());

	// The drain is dropped: without clear() the queue would wait for it forever.
	taken.clear();
	tasks->clear();
	EXPECT_TRUE(tasks->idle());
	EXPECT_TRUE(tasks->post([&] { ++ran; }));
	ASSERT_EQ(1u, taken.size());
	taken[0]();
	EXPECT_EQ(1, ran);
	EXPECT_TRUE(tasks->idle());

	// A drain from before clear() that runs late does nothing: the queue belongs to the newer drain.
	EXPECT_TRUE(tasks->post([&] { ++ran; }));
	ASSERT_EQ(2u, taken.size());
	auto stale = std::move(taken[1]);
	tasks->clear();
	EXPECT_TRUE(tasks->post([&] { ran += 10; }));
	ASSERT_EQ(3u, taken.size());
	stale();
	EXPECT_EQ(1, ran);
	EXPECT_FALSE(tasks->idle());
	taken[2]();
	EXPECT_EQ(11, ran);
	EXPECT_TRUE(tasks->idle());

	// What the dropped tasks held is freed, even when that is the queue itself.
	auto cyclic = std::make_shared<OrderedTasks>([](std::function<void ()>) { return true; }, 10);
	std::weak_ptr<OrderedTasks> weak = cyclic;
	EXPECT_TRUE(cyclic->post([cyclic] { }));
	cyclic->clear();
	cyclic.reset();
	EXPECT_TRUE(weak.expired());
}

TEST_F(webserver, websocket_answers_only_the_newest_ping_and_queues_nothing_after_close) {
	WebSocketConnection s(1, "127.0.0.1", false);
	int wakes = 0;
	s.setWake([&] { ++wakes; });

	string frames;
	bool closeQueued = false;

	// A peer that pings and doesn't read gets one answer, to its newest ping, where the first one waited.
	s.queuePong("one");
	s.queuePong("two");
	ASSERT_TRUE(s.send("text"));
	s.queuePong("three");
	s.takeOutgoing(frames, closeQueued);
	EXPECT_EQ(ws::buildFrame(ws::OP_PONG, "three") + ws::buildFrame(ws::OP_TEXT, "text"), frames);
	EXPECT_FALSE(closeQueued);

	// Once that is written, the next ping gets an answer of its own.
	s.queuePong("four");
	s.queuePing();
	s.takeOutgoing(frames, closeQueued);
	EXPECT_EQ(ws::buildFrame(ws::OP_PONG, "four") + ws::buildFrame(ws::OP_PING, string()), frames);

	// After the close frame nothing more is queued: no answer, ping, message or second close.
	s.close(1000, "bye");
	s.queuePong("five");
	s.queuePing();
	EXPECT_FALSE(s.send("late"));
	s.close(1001);
	EXPECT_FALSE(s.isOpen());
	s.takeOutgoing(frames, closeQueued);
	EXPECT_TRUE(closeQueued);
	EXPECT_EQ(ws::buildClose(1000, "bye"), frames);

	// Gone: nothing is queued, and the thread that was woken isn't any more.
	const auto wakesBefore = wakes;
	s.markClosed();
	s.queuePong("six");
	s.queuePing();
	s.close(1000);
	EXPECT_FALSE(s.send("gone"));
	EXPECT_FALSE(s.hasOutgoing());
	EXPECT_EQ(wakesBefore, wakes);
}

TEST_F(webserver, websocket_send_queue_is_bounded_and_ends_with_one_close) {
	WebSocketConnection s(1, "127.0.0.1", false);
	const string chunk(1024 * 1024, 'x');
	size_t sent = 0;
	while(s.send(chunk)) {
		++sent;
		ASSERT_LE(sent, WebSocketConnection::maxQueuedBytes / chunk.size());
	}
	EXPECT_GE(sent, WebSocketConnection::maxQueuedBytes / chunk.size() - 1);
	EXPECT_FALSE(s.isOpen());
	EXPECT_FALSE(s.send("more"));

	string frames;
	bool closeQueued = false;
	s.takeOutgoing(frames, closeQueued);
	EXPECT_TRUE(closeQueued);
	EXPECT_LE(frames.size(), WebSocketConnection::maxQueuedBytes + 64);

	// The last frame is the only close: 1008, the peer doesn't read.
	const auto closeFrame = ws::buildClose(ws::CloseCode::PolicyViolation, "Too many unsent messages");
	ASSERT_GE(frames.size(), closeFrame.size());
	EXPECT_EQ(frames.size() - closeFrame.size(), frames.find(closeFrame));
}

TEST_F(webserver, generated_certificate_is_reused_and_checked) {
	const auto dir = fromFsPath(base / "certs") + PATH_SEPARATOR;
	auto first = WebTlsContext::create("", "", dir);
	ASSERT_TRUE(first);
	EXPECT_TRUE(first->isGenerated());
	EXPECT_FALSE(first->fingerprint().empty());
	EXPECT_GT(WebTlsContext::daysLeft(first->getCertPath()), 300);

	const auto fingerprint = first->fingerprint();
	first.reset();
	auto second = WebTlsContext::create("", "", dir);
	EXPECT_EQ(fingerprint, second->fingerprint());

	// A configured file that can't be used is an error and never silently replaced.
	EXPECT_THROW(WebTlsContext::create(fromFsPath(base / "missing.crt"), fromFsPath(base / "missing.key"), dir), WebTlsException);

	// A key that doesn't belong to the certificate.
	const auto otherCert = fromFsPath(base / "other.crt");
	const auto otherKey = fromFsPath(base / "other.key");
	WebTlsContext::generate(otherCert, otherKey);
	EXPECT_TRUE(WebTlsContext::keyMatches(otherCert, otherKey));
	EXPECT_FALSE(WebTlsContext::keyMatches(second->getCertPath(), otherKey));
	EXPECT_THROW(WebTlsContext::create(second->getCertPath(), otherKey, dir), WebTlsException);
	EXPECT_LT(WebTlsContext::daysLeft(fromFsPath(base / "nothing")), -1000);
}

TEST_F(webserver, http_keep_alive_and_head) {
	WebServer server(handler);
	const auto port = listenPlain(server);
	WebClient c;
	ASSERT_TRUE(c.open(port, false));

	c.write("GET /one HTTP/1.1\r\nHost: x\r\n\r\nGET /two HTTP/1.1\r\nHost: x\r\n\r\n");
	string head, body;
	ASSERT_TRUE(c.readResponse(head, body));
	EXPECT_EQ(0u, head.find("HTTP/1.1 200 OK"));
	EXPECT_EQ("hello /one body=0 plain", body);
	ASSERT_TRUE(c.readResponse(head, body));
	EXPECT_EQ("hello /two body=0 plain", body);

	c.write("POST /three HTTP/1.1\r\nHost: x\r\nContent-Length: 5\r\n\r\nabcde");
	ASSERT_TRUE(c.readResponse(head, body));
	EXPECT_EQ("hello /three body=5 plain", body);

	c.write("HEAD /four HTTP/1.1\r\nHost: x\r\n\r\n");
	ASSERT_TRUE(c.waitFor([&] { return c.buf.find("\r\n\r\n") != string::npos; }, 5000));
	EXPECT_NE(string::npos, c.buf.find("Content-Length: "));
	EXPECT_EQ(c.buf.size(), c.buf.find("\r\n\r\n") + 4);
	c.buf.clear();

	c.write("GET /five HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n");
	ASSERT_TRUE(c.readResponse(head, body));
	EXPECT_NE(string::npos, head.find("Connection: close"));
	EXPECT_FALSE(c.waitFor([] { return false; }, 2000));
	EXPECT_TRUE(c.eof);
}

TEST_F(webserver, http_errors_and_handler_exceptions) {
	WebServer server(handler);
	const auto port = listenPlain(server);
	string head, body;

	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GARBAGE\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ(0u, head.find("HTTP/1.1 400"));
		c.waitFor([] { return false; }, 5000);
		EXPECT_TRUE(c.eof);
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("POST /x HTTP/1.1\r\nHost: x\r\nContent-Length: 5000\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ(0u, head.find("HTTP/1.1 413"));
		EXPECT_EQ(0, handler.requests.load());
	}
	{
		// The limit may differ per request: this path allows a megabyte.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		const string payload(5000, 'a');
		c.write("POST /big HTTP/1.1\r\nHost: x\r\nContent-Length: 5000\r\n\r\n" + payload);
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ("hello /big body=5000 plain", body);
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GET /boom HTTP/1.1\r\nHost: x\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ(0u, head.find("HTTP/1.1 500"));
		// The server is still serving.
		c.write("GET /after HTTP/1.1\r\nHost: x\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ("hello /after body=0 plain", body);
	}
	{
		// API paths get JSON errors.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GET /api/v1/x HTTP/1.1\r\nBad Header\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_NE(string::npos, head.find("application/json"));
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("POST /x HTTP/1.1\r\nHost: x\r\nExpect: 100-continue\r\nContent-Length: 4\r\n\r\n");
		ASSERT_TRUE(c.waitFor([&] { return c.buf.find("100 Continue\r\n\r\n") != string::npos; }, 5000));
		c.buf.clear();
		c.write("wxyz");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ("hello /x body=4 plain", body);
	}
}

// The answer comes at the headers, while the peer goes on sending: it must not lose it to a reset connection.
TEST_F(webserver, a_refusal_arrives_while_the_request_is_still_sent) {
	for(const bool tls: { false, true }) {
		WebServer::Limits limits;
		limits.discardIdleTimeoutMs = 300;
		WebServer server(handler, limits);
		const auto port = tls ? listenTls(server) : listenPlain(server);
		WebClient c;
		ASSERT_TRUE(c.open(port, tls));
		c.write("POST /x HTTP/1.1\r\nHost: x\r\nContent-Length: 1000000\r\n\r\n");
		for(int i = 0; i < 20; ++i) {
			ASSERT_NO_THROW(c.write(string(50000, 'a'))) << tls << i;
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		string head, body;
		ASSERT_TRUE(c.readResponse(head, body)) << tls;
		EXPECT_EQ(0u, head.find("HTTP/1.1 413")) << tls;

		// Not for ever: a peer that falls silent is dropped, and so is one that goes on and on.
		EXPECT_FALSE(c.waitFor([] { return false; }, 5000));
		EXPECT_TRUE(c.eof) << tls;
	}

	WebServer::Limits limits;
	limits.discardTimeoutMs = 300;
	WebServer server(handler, limits);
	const auto port = listenPlain(server);
	WebClient c;
	ASSERT_TRUE(c.open(port, false));
	c.write("POST /x HTTP/1.1\r\nHost: x\r\nContent-Length: 1000000000\r\n\r\n");
	const auto start = clock_type::now();
	bool dropped = false;
	while(!dropped && clock_type::now() - start < std::chrono::seconds(8)) {
		try {
			c.write(string(1000, 'a'));
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		} catch(const SocketException&) {
			dropped = true;
		}
	}
	EXPECT_TRUE(dropped);
}

TEST_F(webserver, stalled_peers_are_dropped) {
	WebServer::Limits limits;
	limits.firstRequestTimeoutMs = 400;
	limits.headerTimeoutMs = 400;
	limits.bodyIdleTimeoutMs = 400;
	limits.keepAliveTimeoutMs = 400;
	WebServer server(handler, limits);
	const auto port = listenPlain(server);
	string head, body;

	{
		// Connects and says nothing.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		EXPECT_FALSE(c.waitFor([] { return false; }, 3000));
		EXPECT_TRUE(c.eof);
	}
	{
		// Starts a request and never finishes the headers.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GET /x HTTP/1.1\r\nHost: x\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ(0u, head.find("HTTP/1.1 408"));
	}
	{
		// Promises a body and stops sending it.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("POST /x HTTP/1.1\r\nHost: x\r\nContent-Length: 10\r\n\r\nabc");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ(0u, head.find("HTTP/1.1 408"));
	}
	{
		// Served one request, then idle.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GET /x HTTP/1.1\r\nHost: x\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_FALSE(c.waitFor([] { return false; }, 3000));
		EXPECT_TRUE(c.eof);
	}
}

TEST_F(webserver, connection_limits_per_address_and_total) {
	WebServer::Limits limits;
	limits.maxConnectionsPerIp = 3;
	limits.maxConnections = 3;
	WebServer server(handler, limits);
	const auto port = listenPlain(server);

	std::vector<std::unique_ptr<WebClient>> clients;
	for(int i = 0; i < 3; ++i) {
		clients.emplace_back(new WebClient);
		ASSERT_TRUE(clients.back()->open(port, false));
	}
	ASSERT_TRUE(waitUntil([&] { return server.connectionCount() == 3; }));

	// The fourth is accepted by the system and closed by the server at once.
	WebClient extra;
	ASSERT_TRUE(extra.open(port, false));
	EXPECT_FALSE(extra.waitFor([] { return false; }, 2000));
	EXPECT_TRUE(extra.eof);
	EXPECT_EQ(3u, server.connectionCount());

	// Room again once one goes away.
	clients.front()->sock.reset();
	clients.erase(clients.begin());
	ASSERT_TRUE(waitUntil([&] { return server.connectionCount() == 2; }));
	WebClient again;
	ASSERT_TRUE(again.open(port, false));
	again.write("GET /ok HTTP/1.1\r\nHost: x\r\n\r\n");
	string head, body;
	ASSERT_TRUE(again.readResponse(head, body));
	EXPECT_EQ("hello /ok body=0 plain", body);
}

TEST_F(webserver, websocket_echo_ping_and_close) {
	WebServer server(handler);
	const auto port = listenPlain(server);
	WebClient c;
	ASSERT_TRUE(c.open(port, false));
	ASSERT_TRUE(c.upgrade());
	ASSERT_TRUE(waitUntil([&] { return handler.opened == 1; }));

	c.writeFrame(ws::OP_TEXT, "hi");
	WebClient::Frame f;
	ASSERT_TRUE(c.readFrame(f));
	EXPECT_EQ(ws::OP_TEXT, f.op);
	EXPECT_EQ("echo:hi", f.payload);

	// Cross the length encodings: 60000 bytes needs the 16-bit length field.
	const string mid(60000, 'm');
	c.writeFrame(ws::OP_TEXT, mid);
	ASSERT_TRUE(c.readFrame(f));
	EXPECT_EQ("echo:" + mid, f.payload);

	c.writeFrame(ws::OP_PING, "are you there");
	ASSERT_TRUE(c.readFrame(f));
	EXPECT_EQ(ws::OP_PONG, f.op);
	EXPECT_EQ("are you there", f.payload);

	// The server closes on request and waits for the answer.
	c.writeFrame(ws::OP_TEXT, "close");
	ASSERT_TRUE(c.readFrame(f));
	EXPECT_EQ(ws::OP_CLOSE, f.op);
	ASSERT_GE(f.payload.size(), 2u);
	EXPECT_EQ(1000, (static_cast<uint8_t>(f.payload[0]) << 8) | static_cast<uint8_t>(f.payload[1]));
	c.writeFrame(ws::OP_CLOSE, f.payload.substr(0, 2));
	EXPECT_FALSE(c.waitFor([] { return false; }, 2000));
	EXPECT_TRUE(waitUntil([&] { return handler.closed == 1; }));
}

TEST_F(webserver, websocket_peer_close_and_abrupt_disconnect) {
	WebServer server(handler);
	const auto port = listenPlain(server);
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		ASSERT_TRUE(c.upgrade());
		c.writeFrame(ws::OP_CLOSE, string("\x03\xe8", 2));
		WebClient::Frame f;
		ASSERT_TRUE(c.readFrame(f));
		EXPECT_EQ(ws::OP_CLOSE, f.op);
		EXPECT_FALSE(c.waitFor([] { return false; }, 2000));
		EXPECT_TRUE(waitUntil([&] { return handler.closed == 1; }));
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		ASSERT_TRUE(c.upgrade());
		ASSERT_TRUE(waitUntil([&] { return handler.opened == 2; }));
		c.sock.reset();
		EXPECT_TRUE(waitUntil([&] { return handler.closed == 2; }));
	}
	EXPECT_TRUE(waitUntil([&] { return server.connectionCount() == 0; }));
}

TEST_F(webserver, websocket_violations_and_refusals) {
	WebServer server(handler);
	const auto port = listenPlain(server);
	string head, body;
	WebClient::Frame f;

	{
		// An unmasked frame from a client is a protocol error: close 1002.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		ASSERT_TRUE(c.upgrade());
		c.write(string("\x81\x02hi", 4));
		ASSERT_TRUE(c.readFrame(f));
		EXPECT_EQ(ws::OP_CLOSE, f.op);
		EXPECT_EQ(1002, (static_cast<uint8_t>(f.payload[0]) << 8) | static_cast<uint8_t>(f.payload[1]));
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		ASSERT_TRUE(c.upgrade());
		c.writeFrame(ws::OP_BINARY, "x");
		ASSERT_TRUE(c.readFrame(f));
		EXPECT_EQ(ws::OP_CLOSE, f.op);
		EXPECT_EQ(1003, (static_cast<uint8_t>(f.payload[0]) << 8) | static_cast<uint8_t>(f.payload[1]));
	}
	{
		// The application can turn an upgrade down.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		EXPECT_FALSE(c.upgrade("/nope"));
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
			"Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 8\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ(0u, head.find("HTTP/1.1 426"));
		EXPECT_NE(string::npos, head.find("Sec-WebSocket-Version: 13"));
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
			"Sec-WebSocket-Key: short\r\nSec-WebSocket-Version: 13\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ(0u, head.find("HTTP/1.1 400"));
	}
	{
		// A message above the limit is refused before it is read.
		WebServer::Limits limits;
		limits.maxWebSocketMessage = 1000;
		WebServer small(handler, limits);
		const auto smallPort = listenPlain(small);
		WebClient c;
		ASSERT_TRUE(c.open(smallPort, false));
		ASSERT_TRUE(c.upgrade());
		c.writeFrame(ws::OP_TEXT, string(5000, 'a'));
		ASSERT_TRUE(c.readFrame(f));
		EXPECT_EQ(ws::OP_CLOSE, f.op);
		EXPECT_EQ(1009, (static_cast<uint8_t>(f.payload[0]) << 8) | static_cast<uint8_t>(f.payload[1]));
	}
}

TEST_F(webserver, websocket_heartbeat) {
	WebServer::Limits limits;
	limits.pingIntervalMs = 200;
	limits.pongTimeoutMs = 400;
	limits.closeTimeoutMs = 300;
	WebServer server(handler, limits);
	const auto port = listenPlain(server);
	WebClient::Frame f;

	{
		// A peer that answers pings stays connected.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		ASSERT_TRUE(c.upgrade());
		for(int i = 0; i < 3; ++i) {
			ASSERT_TRUE(c.readFrame(f, 3000));
			ASSERT_EQ(ws::OP_PING, f.op);
			c.writeFrame(ws::OP_PONG, f.payload);
		}
		c.writeFrame(ws::OP_TEXT, "still here");
		ASSERT_TRUE(c.readFrame(f, 3000));
		EXPECT_EQ("echo:still here", f.payload);
	}
	{
		// One that doesn't is closed.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		ASSERT_TRUE(c.upgrade());
		ASSERT_TRUE(c.readFrame(f, 3000));
		EXPECT_EQ(ws::OP_PING, f.op);
		ASSERT_TRUE(c.readFrame(f, 3000));
		EXPECT_EQ(ws::OP_CLOSE, f.op);
		EXPECT_FALSE(c.waitFor([] { return false; }, 2000));
		EXPECT_TRUE(c.eof);
	}
}

TEST_F(webserver, slow_websocket_reader_is_dropped_instead_of_buffered) {
	WebServer server(handler);
	const auto port = listenPlain(server);
	WebClient c;
	ASSERT_TRUE(c.open(port, false));
	ASSERT_TRUE(c.upgrade());
	ASSERT_TRUE(waitUntil([&] { return handler.opened == 1; }));
	const auto closedBefore = handler.closed.load();
	c.writeFrame(ws::OP_TEXT, "flood");
	// Nothing is read here; the server must give up on the socket by itself.
	EXPECT_TRUE(waitUntil([&] { return handler.closed > closedBefore; }, 15000));
}

TEST_F(webserver, stop_closes_everything_quickly_and_the_port_is_freed) {
	WebServer::Limits limits;
	limits.closeTimeoutMs = 500;
	auto server = std::make_unique<WebServer>(handler, limits);
	const auto port = listenPlain(*server);

	WebClient socketClient, idleClient, requestClient;
	ASSERT_TRUE(socketClient.open(port, false));
	ASSERT_TRUE(socketClient.upgrade());
	ASSERT_TRUE(idleClient.open(port, false));
	ASSERT_TRUE(requestClient.open(port, false));
	requestClient.write("GET /half HTTP/1.1\r\nHost: x\r\n");
	ASSERT_TRUE(waitUntil([&] { return server->connectionCount() == 3; }));

	const auto start = clock_type::now();
	server->stop();
	const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(clock_type::now() - start).count();
	EXPECT_LT(took, 2500);
	EXPECT_EQ(0u, server->connectionCount());
	EXPECT_FALSE(server->isListening());
	EXPECT_EQ(1, handler.closed.load());

	WebClient::Frame f;
	ASSERT_TRUE(socketClient.readFrame(f));
	EXPECT_EQ(ws::OP_CLOSE, f.op);
	EXPECT_EQ(1001, (static_cast<uint8_t>(f.payload[0]) << 8) | static_cast<uint8_t>(f.payload[1]));

	// Stopping twice is fine, and the port can be bound again.
	server->stop();
	server.reset();
	WebServer again(handler);
	EXPECT_EQ(port, again.listen("127.0.0.1", port, nullptr));
}

TEST_F(webserver, tls_http_and_websocket) {
	WebServer server(handler);
	const auto port = listenTls(server);
	string head, body;

	{
		WebClient c;
		ASSERT_TRUE(c.open(port, true));
		c.write("GET /secure HTTP/1.1\r\nHost: x\r\n\r\n");
		ASSERT_TRUE(c.readResponse(head, body));
		EXPECT_EQ("hello /secure body=0 tls", body);
		EXPECT_TRUE(c.sock->isSecure());
	}
	{
		WebClient c;
		ASSERT_TRUE(c.open(port, true));
		ASSERT_TRUE(c.upgrade());
		c.writeFrame(ws::OP_TEXT, "over tls");
		WebClient::Frame f;
		ASSERT_TRUE(c.readFrame(f));
		EXPECT_EQ("echo:over tls", f.payload);
		const string big(100000, 'z');
		c.writeFrame(ws::OP_TEXT, big);
		ASSERT_TRUE(c.readFrame(f));
		EXPECT_EQ("echo:" + big, f.payload);
	}
	{
		// A plain client on the TLS port gets nowhere and doesn't hold a thread for long.
		WebClient c;
		ASSERT_TRUE(c.open(port, false));
		c.write("GET / HTTP/1.1\r\nHost: x\r\n\r\n");
		EXPECT_FALSE(c.waitFor([&] { return c.buf.find("HTTP/1.1 200") != string::npos; }, 1500));
	}
	EXPECT_EQ(0, handler.requests.load() - 1);
}

TEST_F(webserver, tls_handshake_that_never_finishes_times_out) {
	WebServer::Limits limits;
	limits.tlsHandshakeTimeoutMs = 400;
	WebServer server(handler, limits);
	const auto port = listenTls(server);
	WebClient c;
	ASSERT_TRUE(c.open(port, false));
	EXPECT_FALSE(c.waitFor([] { return false; }, 3000));
	EXPECT_TRUE(c.eof);
	EXPECT_TRUE(waitUntil([&] { return server.connectionCount() == 0; }));
}

#endif
