
#include "include/task.h"
#include "src/metrics/metrics_engine.h"
#include "src/scheduler/priority_queue.h"
#include "src/worker/worker_pool.h"
#include <iostream>
#include "src/logging/logger.h"
#include <thread>
#include <chrono>
#include "src/monitoring/monitoring_thread.h"

// Example task function
void example_task(void* arg) {
	int id = *static_cast<int*>(arg);
	log_message("Task " + std::to_string(id) + " is running on thread " + std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id())));
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

int main() {
	init_logger();
	TaskPriorityQueue queue;
	metrics_t metrics;
	metrics_init(&metrics);
	queue.set_metrics(&metrics);
	int num_workers = 4;
	WorkerPool pool(&queue, num_workers, &metrics);
	MonitoringThread monitor(&pool, &queue, &metrics, 1000); // 1s interval
	monitor.start();

	// Enqueue 10 tasks
	int ids[10];
	for (int i = 0; i < 10; ++i) {
		ids[i] = i;
		task_t t;
		create_task(&t, i, 10 - i, 1000, example_task, &ids[i]);
		queue.enqueue_task(t);
	}

	// Stream live metrics until all real tasks finish.
	const int total_tasks = 10;
	while (true) {
		log_message(metrics_to_string(&metrics));
		metrics_snapshot_t snapshot = metrics_get_snapshot(&metrics);
		if (static_cast<int>(snapshot.tasks_completed + snapshot.tasks_failed) >= total_tasks) {
			break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	monitor.stop();
	pool.shutdown();
	log_message(metrics_to_string(&metrics));
	metrics_destroy(&metrics);
	shutdown_logger();
	std::cout << "All tasks processed. Exiting.\n";
	return 0;
}
