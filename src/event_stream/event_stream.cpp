#include "event_stream.h"
#include "mongoose.h"
#include <mutex>
#include <vector>
#include <string>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <queue>
#include <cstring>
#include <sstream>

// --- Internal state ---
static struct mg_mgr mgr;
static std::thread server_thread;
static std::atomic<bool> running{false};
static int ws_port = 9001;

struct ws_client {
	struct mg_connection* nc;
};

static std::mutex clients_mutex;
static std::vector<ws_client*> clients;

// Thread-safe event queue for broadcast
static std::mutex queue_mutex;
static std::condition_variable queue_cv;
static std::queue<std::string> event_queue;

// --- Utility: Serialize event_t to JSON ---
static std::string event_to_json(const event_t* ev) {
	std::ostringstream oss;
	oss << "{\"type\":" << (int)ev->type
		<< ",\"timestamp\":" << ev->timestamp
		<< ",\"id\":" << ev->id
		<< ",\"data\":\"";
	for (size_t i = 0; i < EVENT_DATA_SIZE && ev->data[i]; ++i) {
		char c = ev->data[i];
		if (c == '"') oss << "\\\"";
		else if (c == '\\') oss << "\\\\";
		else if (c == '\n') oss << "\\n";
		else if (c == '\r') oss << "\\r";
		else oss << c;
	}
	oss << "\"}";
	return oss.str();
}

// --- WebSocket event handler ---
static void ws_handler(struct mg_connection* c, int ev, void* ev_data) {
	(void)ev_data;
	if (ev == MG_EV_HTTP_MSG) {
		auto* hm = static_cast<mg_http_message*>(ev_data);
		if (mg_match(hm->uri, mg_str("/ws"), nullptr)) {
			mg_ws_upgrade(c, hm, nullptr);
		} else {
			mg_http_reply(c, 404, "", "Not found\n");
		}
	} else if (ev == MG_EV_WS_OPEN) {
		// New client
		auto* client = new ws_client{c};
		{
			std::lock_guard<std::mutex> lock(clients_mutex);
			clients.push_back(client);
		}
	} else if (ev == MG_EV_WS_MSG) {
		// Optionally handle incoming messages from clients
	} else if (ev == MG_EV_CLOSE) {
		// Remove client
		std::lock_guard<std::mutex> lock(clients_mutex);
		for (auto it = clients.begin(); it != clients.end(); ++it) {
			if ((*it)->nc == c) {
				delete *it;
				clients.erase(it);
				break;
			}
		}
	}
}

// --- Server thread: broadcast events from queue ---
static void server_loop() {
	// Silence Mongoose logs to avoid console spam
	mg_log_set(MG_LL_NONE);
	mg_mgr_init(&mgr);
	char addr[32];
	snprintf(addr, sizeof(addr), "http://0.0.0.0:%d", ws_port);
	mg_http_listen(&mgr, addr, ws_handler, nullptr);
	while (running.load()) {
		// Broadcast events
		std::unique_lock<std::mutex> lock(queue_mutex);
		queue_cv.wait_for(lock, std::chrono::milliseconds(50), [] { return !event_queue.empty() || !running.load(); });
		while (!event_queue.empty()) {
			std::string msg = std::move(event_queue.front());
			event_queue.pop();
			lock.unlock();
			// Send to all clients
			std::lock_guard<std::mutex> c_lock(clients_mutex);
			for (auto* client : clients) {
				if (client->nc) {
					mg_ws_send(client->nc, msg.c_str(), msg.size(), WEBSOCKET_OP_TEXT);
				}
			}
			lock.lock();
		}
		lock.unlock();
		mg_mgr_poll(&mgr, 50);
	}
	mg_mgr_free(&mgr);
	// Cleanup clients
	std::lock_guard<std::mutex> c_lock(clients_mutex);
	for (auto* client : clients) delete client;
	clients.clear();
}

extern "C" void event_stream_start(int port) {
	if (running.load()) return;
	ws_port = port;
	running = true;
	server_thread = std::thread(server_loop);
}

extern "C" void event_stream_stop() {
	if (!running.load()) return;
	running = false;
	queue_cv.notify_all();
	if (server_thread.joinable()) server_thread.join();
}

extern "C" void event_stream_broadcast(const event_t* ev) {
	if (!ev) return;
	std::string msg = event_to_json(ev);
	{
		std::lock_guard<std::mutex> lock(queue_mutex);
		event_queue.push(std::move(msg));
	}
	queue_cv.notify_one();
}
