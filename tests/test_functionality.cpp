#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

#include "../include/task.h"
#include "../src/metrics/metrics_engine.h"
#include "../src/scheduler/priority_queue.h"
#include "../src/worker/worker_pool.h"

namespace {

void noop_task(void* /*arg*/) {}

void test_queue_metrics_activity_counts() {
    std::cout << "[TEST] queue_metrics_activity_counts: start\n";
    metrics_t metrics;
    metrics_init(&metrics);

    TaskPriorityQueue queue;
    queue.set_metrics(&metrics);

    task_t t1{};
    task_t t2{};
    task_t sentinel{};
    create_task(&t1, 1, 10, 1000, noop_task, nullptr);
    create_task(&t2, 2, 20, 1000, noop_task, nullptr);

    queue.enqueue_task(t1);
    queue.enqueue_task(t2);
    queue.enqueue_task(sentinel);  // Control/sentinel item should not count.

    task_t out1 = queue.dequeue_task();
    task_t out2 = queue.dequeue_task();
    task_t out3 = queue.dequeue_task();
    (void)out3;

    metrics_snapshot_t snapshot = metrics_get_snapshot(&metrics);
    std::cout << "[TEST] queue_metrics_activity_counts: metrics -> "
              << metrics_to_string(&metrics) << "\n";
    assert(snapshot.queue_enqueued == 2);
    assert(snapshot.queue_dequeued == 2);
    assert(out1.func != nullptr);
    assert(out2.func != nullptr);

    metrics_destroy(&metrics);
    std::cout << "[TEST] queue_metrics_activity_counts: pass\n";
}

void test_metrics_computation_values() {
    std::cout << "[TEST] metrics_computation_values: start\n";
    metrics_t metrics;
    metrics_init(&metrics);

    metrics_record_task_start(&metrics);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    metrics_record_task_end(&metrics, true, false, 120);

    metrics_record_task_start(&metrics);
    metrics_record_task_end(&metrics, true, false, 80);

    metrics_record_task_start(&metrics);
    metrics_record_task_end(&metrics, false, true, 999);  // Failed should not affect avg.

    metrics_snapshot_t snapshot = metrics_get_snapshot(&metrics);
    std::cout << "[TEST] metrics_computation_values: metrics -> "
              << metrics_to_string(&metrics) << "\n";
    assert(snapshot.tasks_started == 3);
    assert(snapshot.tasks_completed == 2);
    assert(snapshot.tasks_failed == 1);
    assert(snapshot.tasks_timed_out == 1);
    assert(snapshot.total_execution_time_ms == 200);
    assert(std::fabs(snapshot.avg_execution_time_ms - 100.0) < 0.0001);
    assert(snapshot.runtime_ms > 0);
    assert(snapshot.throughput_tasks_per_sec > 0.0);

    metrics_destroy(&metrics);
    std::cout << "[TEST] metrics_computation_values: pass\n";
}

void test_priority_aging_prevents_starvation() {
    std::cout << "[TEST] priority_aging_prevents_starvation: start\n";
    TaskPriorityQueue queue;

    task_t low_priority_old{};
    create_task(&low_priority_old, 1, 1, 1000, noop_task, nullptr);
    queue.enqueue_task(low_priority_old, false);

    // Let the first task age so it can catch up and avoid starvation.
    std::this_thread::sleep_for(std::chrono::milliseconds(250));

    task_t newer_higher_priority{};
    create_task(&newer_higher_priority, 2, 2, 1000, noop_task, nullptr);
    queue.enqueue_task(newer_higher_priority, false);

    task_t first_out = queue.dequeue_task();
    std::cout << "[TEST] priority_aging_prevents_starvation: first dequeued task id="
              << first_out.id << " (expected " << low_priority_old.id << ")\n";
    assert(first_out.id == low_priority_old.id);
    std::cout << "[TEST] priority_aging_prevents_starvation: pass\n";
}

void test_worker_pool_lifecycle_shutdown() {
    std::cout << "[TEST] worker_pool_lifecycle_shutdown: start\n";
    TaskPriorityQueue q;
    metrics_t metrics;
    metrics_init(&metrics);
    q.set_metrics(&metrics);
    {
        WorkerPool pool(&q, 2, &metrics);
        assert(pool.get_live_workers() >= 2);
        int arg = 0;
        task_t t{};
        create_task(&t, 42, 5, 5000, noop_task, &arg);
        q.enqueue_task(t);
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        std::cout << "[TEST] worker_pool_lifecycle_shutdown: live=" << pool.get_live_workers()
                  << " active=" << pool.get_active_workers()
                  << " idle=" << pool.get_idle_workers()
                  << " waiting_on_queue=" << pool.get_workers_waiting_on_queue() << "\n";
    }
    metrics_destroy(&metrics);
    std::cout << "[TEST] worker_pool_lifecycle_shutdown: pass\n";
}

}  // namespace

int main() {
    test_queue_metrics_activity_counts();
    test_metrics_computation_values();
    test_priority_aging_prevents_starvation();
    test_worker_pool_lifecycle_shutdown();

    std::cout << "All functionality tests passed.\n";
    return 0;
}
