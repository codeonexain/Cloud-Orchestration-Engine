
#include "include/task.h"
#include "src/metrics/metrics_engine.h"
#include "src/scheduler/priority_queue.h"
#include "src/worker/worker_pool.h"
#include <iostream>
#include "src/logging/logger.h"
#include <thread>
#include <chrono>

// Example task function
void example_task(void* arg) {
	int id = *static_cast<int*>(arg);
	log_message("Task " + std::to_string(id) + " is running on thread " + std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id())));
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

int main() {
	TaskPriorityQueue queue;
	metrics_t metrics;
	metrics_init(&metrics);
	queue.set_metrics(&metrics);
	int num_workers = 4;
	WorkerPool pool(&queue, num_workers, &metrics);

	// Enqueue 10 tasks
	int ids[10];
	for (int i = 0; i < 10; ++i) {
		ids[i] = i;
		task_t t;
		create_task(&t, i, 10 - i, 1000, example_task, &ids[i]);
		queue.enqueue_task(t);
	}

	// Wait for tasks to finish
	std::this_thread::sleep_for(std::chrono::seconds(2));

	pool.shutdown();
	log_message(metrics_to_string(&metrics));
	metrics_destroy(&metrics);
	std::cout << "All tasks processed. Exiting.\n";
	return 0;
}
