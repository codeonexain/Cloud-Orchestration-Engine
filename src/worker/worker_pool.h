#pragma once
#include <vector>
#include <pthread.h>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <thread>
#include <chrono>
#include "../../include/task.h"
#include "../metrics/metrics_engine.h"
#include "../scheduler/priority_queue.h"
#include "../logging/logger.h"

class WorkerPool {
public:
    WorkerPool(TaskPriorityQueue* queue, int num_threads, metrics_t* metrics = nullptr)
        : queue(queue),
          metrics(metrics),
          running(true),
          min_threads(std::max(1, num_threads)),
          max_threads(std::max(min_threads, num_threads * 4)),
          desired_threads(min_threads),
          live_threads(0),
          manager_started(false) {
        for (int i = 0; i < min_threads; ++i) {
            spawn_worker();
        }
        pthread_create(&manager_thread, nullptr, &WorkerPool::manager_entry, this);
        manager_started = true;
    }

    ~WorkerPool() {
        shutdown();
    }

    void shutdown() {
        if (!running.exchange(false)) {
            return;
        }

        desired_threads.store(0);
        if (manager_started) {
            pthread_join(manager_thread, nullptr);
            manager_started = false;
        }

        // Wake all workers so timed waits unblock promptly.
        int wake_count = live_threads.load() + 1;
        for (int i = 0; i < wake_count; ++i) {
            queue->enqueue_task(task_t{}, false);
        }

        std::lock_guard<std::mutex> lock(threads_mutex);
        for (pthread_t tid : threads) {
            pthread_join(tid, nullptr);
        }
        threads.clear();
    }

    static void* manager_entry(void* arg) {
        WorkerPool* pool = static_cast<WorkerPool*>(arg);
        pool->manager_loop();
        return nullptr;
    }

    void manager_loop() {
        while (running) {
            const size_t queue_size = queue->size();
            const int current_live = live_threads.load();
            int target = desired_threads.load();

            if (queue_size > static_cast<size_t>(current_live) && target < max_threads) {
                target += 1;  // Ramp up gradually to avoid thread explosion.
            } else if (queue_size == 0 && target > min_threads) {
                target -= 1;  // Ramp down gradually when idle.
            }

            if (target < min_threads && running) target = min_threads;
            if (target > max_threads) target = max_threads;
            desired_threads.store(target);

            if (running && current_live < target) {
                spawn_worker();
                log_message("Auto-scale UP: workers=" + std::to_string(live_threads.load()) +
                            " target=" + std::to_string(target) +
                            " queue=" + std::to_string(queue_size));
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(MANAGER_INTERVAL_MS));
        }
    }

    void spawn_worker() {
        pthread_t tid;
        live_threads.fetch_add(1);
        if (pthread_create(&tid, nullptr, &WorkerPool::worker_entry, this) == 0) {
            std::lock_guard<std::mutex> lock(threads_mutex);
            threads.push_back(tid);
        } else {
            live_threads.fetch_sub(1);
        }
    }

    static void* worker_entry(void* arg) {
        WorkerPool* pool = static_cast<WorkerPool*>(arg);
        pool->worker_loop();
        return nullptr;
    }

    void worker_loop() {
        while (true) {
            task_t task{};
            const bool has_task = queue->dequeue_task_for(&task, IDLE_TIMEOUT_MS);

            if (!running && !has_task) {
                break;
            }

            if (!has_task) {
                const int current_live = live_threads.load();
                const int target = desired_threads.load();
                if (running && current_live > target && current_live > min_threads) {
                    log_message("Auto-scale DOWN: workers=" + std::to_string(current_live - 1) +
                                " target=" + std::to_string(target));
                    break;  // Safe scale-down: worker exits only when idle.
                }
                continue;
            }

            if (!running && !task.func) break;
            if (!task.func) continue;

            set_task_status(&task, TASK_RUNNING);
            task.start_time = get_time_ms();
            metrics_record_task_start(metrics);
            log_message("Task " + std::to_string(task.id) + " RUNNING at " + std::to_string(task.start_time));
            try {
                task.func(task.arg);
                set_task_status(&task, TASK_COMPLETED);
                log_message("Task " + std::to_string(task.id) + " COMPLETED");
            } catch (...) {
                set_task_status(&task, TASK_FAILED);
                log_message("Task " + std::to_string(task.id) + " FAILED");
            }
            task.end_time = get_time_ms();
            bool timed_out = false;
            log_message("Task " + std::to_string(task.id) + " ENDED at " + std::to_string(task.end_time));
            if (task.end_time - task.start_time > task.timeout) {
                timed_out = true;
                set_task_status(&task, TASK_FAILED);
                log_message("Task " + std::to_string(task.id) + " TIMEOUT: duration " + std::to_string(task.end_time - task.start_time) + "ms > " + std::to_string(task.timeout) + "ms");
            }
            metrics_record_task_end(
                metrics,
                task.status == TASK_COMPLETED,
                timed_out,
                task.end_time - task.start_time
            );
        }

        live_threads.fetch_sub(1);
    }

    static uint64_t get_time_ms() {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        return ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
    }

private:
    static constexpr uint64_t IDLE_TIMEOUT_MS = 150;
    static constexpr uint64_t MANAGER_INTERVAL_MS = 100;

    TaskPriorityQueue* queue;
    metrics_t* metrics;
    std::vector<pthread_t> threads;
    std::mutex threads_mutex;
    std::atomic<bool> running;
    int min_threads;
    int max_threads;
    std::atomic<int> desired_threads;
    std::atomic<int> live_threads;
    pthread_t manager_thread;
    bool manager_started;
};
