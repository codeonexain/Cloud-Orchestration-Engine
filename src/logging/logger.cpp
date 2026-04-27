#include "../../include/event.h"
#include "../event_stream/event_stream.h"
#include "logger.h"
#include <iostream>
#include <atomic>
#include <memory>
#include <cassert>
#include <thread>
#include <chrono>
#include <cstring>
#include "../../include/log_queue.h"

namespace {
	constexpr size_t LOG_BATCH_SIZE = 16;
	constexpr size_t LOG_QUEUE_MAX = 1024;
	std::unique_ptr<LogQueue> log_queue;
	std::thread log_thread;
	std::atomic<bool> logger_running{false};
}

void log_thread_func() {
	std::vector<std::string> batch;
	batch.reserve(LOG_BATCH_SIZE);
	while (logger_running.load() || (log_queue && !log_queue->is_stopped())) {
		batch.clear();
		if (log_queue->pop_batch(batch, LOG_BATCH_SIZE) > 0) {
			for (const auto& msg : batch) {
				std::cout << msg << std::endl;
			}
		}
	}
	// Flush any remaining logs
	batch.clear();
	while (log_queue && log_queue->pop_batch(batch, LOG_BATCH_SIZE) > 0) {
		for (const auto& msg : batch) {
			std::cout << msg << std::endl;
		}
		batch.clear();
	}
}

void init_logger() {
	if (logger_running.load()) return;
	log_queue = std::make_unique<LogQueue>(LOG_QUEUE_MAX);
	logger_running = true;
	log_thread = std::thread(log_thread_func);
}

void shutdown_logger() {
	if (!logger_running.load()) return;
	logger_running = false;
	if (log_queue) log_queue->stop();
	if (log_thread.joinable()) log_thread.join();
	log_queue.reset();
}



void log_message(const std::string& msg) {
	if (log_queue) {
		log_queue->push(msg); // If full, log is dropped silently
	}
}

void log_event_t(const event_t* ev) {
	if (!ev) return;
	// Format event as string for logging
	char buf[512];
	snprintf(buf, sizeof(buf), "[EVENT] type=%d id=%llu ts=%llu data=%.*s",
		(int)ev->type, (unsigned long long)ev->id, (unsigned long long)ev->timestamp, EVENT_DATA_SIZE, ev->data);
	log_message(std::string(buf));
	// Broadcast to WebSocket clients
	event_stream_broadcast(ev);
}

extern "C" void log_event(const char* msg) {
	if (msg) {
		event_t ev{};
		ev.type = EVENT_LOG_MESSAGE;
		ev.timestamp = (uint64_t)time(nullptr);
		strncpy(ev.data, msg, EVENT_DATA_SIZE-1);
		ev.data[EVENT_DATA_SIZE-1] = '\0';
		log_event_t(&ev);
	}
}
