
#include "include/task.h"
#include "src/metrics/metrics_engine.h"
#include "src/scheduler/priority_queue.h"
#include "src/worker/worker_pool.h"
#include <iostream>
#include "src/logging/logger.h"
#include <thread>
#include <chrono>
#include "src/monitoring/monitoring_thread.h"
#include "src/event_stream/event_stream.h"
#include "include/api_server.h"
#include <atomic>
#include <csignal>

namespace {
std::atomic<bool> g_keep_running{true};
void handle_signal(int /*signal*/) { g_keep_running.store(false); }
}

int main() {
	std::signal(SIGINT, handle_signal);
	std::signal(SIGTERM, handle_signal);
	init_logger();
	event_stream_start(9001);
	TaskPriorityQueue queue;
	metrics_t metrics;
	metrics_init(&metrics);
	queue.set_metrics(&metrics);
	int num_workers = 4;
	WorkerPool pool(&queue, num_workers, &metrics);
	api_server_set_context(&queue, &pool, &metrics);
	api_server_start(8080);
	MonitoringThread monitor(&pool, &queue, &metrics, 1000); // 1s interval
	monitor.start();

	log_message("Orchestrator runtime started. No built-in tasks; submit work via POST /task (explicit taskType + runtimeMs). HTTP API :8080, WebSocket stream :9001.");

	while (g_keep_running.load()) {
		log_message(metrics_to_string(&metrics));
		std::this_thread::sleep_for(std::chrono::seconds(1));
	}

	api_server_stop();
	event_stream_stop();
	monitor.stop();
	pool.shutdown();
	log_message(metrics_to_string(&metrics));
	metrics_destroy(&metrics);
	shutdown_logger();
	std::cout << "Orchestrator stopped.\n";
	return 0;
}
