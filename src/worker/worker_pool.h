#pragma once
#include <vector>
#include <memory>
#include <pthread.h>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <thread>
#include <chrono>
#include <cstdio>
#include "../../include/task.h"
#include "../metrics/metrics_engine.h"
#include "../scheduler/priority_queue.h"
#include "../logging/logger.h"
#include "../watchdog/running_tasks_monitor.h"

/**
 * Worker pool with bounded autoscaling and explicit lifecycle control.
 *
 * Termination: shutdown_requested is set once; queue is broadcast-woken; workers drain
 * or exit idle. Every pthread_create is matched by exactly one pthread_join in shutdown()
 * (joinable threads, never detached) to avoid zombie/unjoined threads.
 **/
class WorkerPool {
public:
    WorkerPool(TaskPriorityQueue* queue, int num_threads, metrics_t* metrics = nullptr)
        : queue(queue),
          metrics(metrics),
          shutdown_requested(false),
          min_threads(std::max(1, num_threads)),
          max_threads(std::max(min_threads, num_threads * 4)),
          desired_threads(min_threads),
          live_threads(0),
          workers_executing(0),
          workers_waiting_on_queue(0),
          manager_started(false),
          task_watchdog_(std::make_unique<RunningTasksMonitor>(metrics)) {
        for (int i = 0; i < min_threads; ++i) {
            spawn_worker();
        }
        if (pthread_create(&manager_thread, nullptr, &WorkerPool::manager_entry, this) != 0) {
            manager_started = false;
        } else {
            manager_started = true;
        }
    }

    ~WorkerPool() {
        shutdown();
    }

    /** Live worker threads still running the worker loop (until join). */
    int get_live_workers() const { return live_threads.load(std::memory_order_acquire); }
    /** Workers currently executing a user task (task.func). */
    int get_active_workers() const { return workers_executing.load(std::memory_order_acquire); }
    /** Workers not running a task: blocked on queue or between dequeue attempts. */
    int get_idle_workers() const {
        const int live = live_threads.load(std::memory_order_acquire);
        const int busy = workers_executing.load(std::memory_order_acquire);
        return std::max(0, live - busy);
    }
    int get_workers_waiting_on_queue() const {
        return workers_waiting_on_queue.load(std::memory_order_acquire);
    }
    bool is_paused() const { return scheduler_paused.load(std::memory_order_acquire); }
    void set_paused(bool paused) { scheduler_paused.store(paused, std::memory_order_release); }
    bool request_scale_up() {
        int target = desired_threads.load(std::memory_order_acquire);
        if (target >= max_threads) return false;
        desired_threads.store(target + 1, std::memory_order_release);
        if (live_threads.load(std::memory_order_acquire) < desired_threads.load(std::memory_order_acquire)) {
            spawn_worker();
        }
        return true;
    }
    bool request_scale_down() {
        int target = desired_threads.load(std::memory_order_acquire);
        if (target <= min_threads) return false;
        desired_threads.store(target - 1, std::memory_order_release);
        return true;
    }

    void shutdown() {
        if (shutdown_requested.exchange(true)) {
            return;
        }

        desired_threads.store(min_threads);

        if (manager_started) {
            pthread_join(manager_thread, nullptr);
            manager_started = false;
        }

        // Safe termination: wake all queue waiters without relying only on dummy tasks.
        queue->shutdown_broadcast();

        const int n = live_threads.load(std::memory_order_acquire) + 4;
        for (int i = 0; i < n; ++i) {
            queue->enqueue_task(task_t{}, false);
        }

        std::vector<pthread_t> to_join;
        {
            std::lock_guard<std::mutex> lock(threads_mutex);
            to_join.swap(threads);
        }
        for (pthread_t tid : to_join) {
            pthread_join(tid, nullptr);
        }

        if (task_watchdog_) {
            task_watchdog_->shutdown();
            task_watchdog_.reset();
        }
    }

    static void* manager_entry(void* arg) {
        WorkerPool* pool = static_cast<WorkerPool*>(arg);
        pool->manager_loop();
        return nullptr;
    }

    void manager_loop() {
        while (!shutdown_requested.load(std::memory_order_acquire)) {
            const size_t queue_size = queue->size();
            const int current_live = live_threads.load(std::memory_order_acquire);
            int target = desired_threads.load(std::memory_order_acquire);

            if (queue_size > static_cast<size_t>(current_live) && target < max_threads) {
                target += 1;
            } else if (queue_size == 0 && target > min_threads) {
                target -= 1;
            }

            if (!shutdown_requested.load(std::memory_order_acquire)) {
                if (target < min_threads) target = min_threads;
                if (target > max_threads) target = max_threads;
                desired_threads.store(target);

                if (current_live < target) {
                    spawn_worker();
                    log_message("Auto-scale UP: workers=" + std::to_string(live_threads.load()) +
                                " target=" + std::to_string(target) +
                                " queue=" + std::to_string(queue_size));
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(MANAGER_INTERVAL_MS));
        }
    }

    void spawn_worker() {
        pthread_t tid;
        live_threads.fetch_add(1, std::memory_order_acq_rel);
        if (pthread_create(&tid, nullptr, &WorkerPool::worker_entry, this) == 0) {
            std::lock_guard<std::mutex> lock(threads_mutex);
            threads.push_back(tid);
            event_t ev{};
            ev.type = EVENT_WORKER_STARTED;
            ev.timestamp = get_time_ms();
            ev.id = reinterpret_cast<uint64_t>(tid);
            snprintf(ev.data, EVENT_DATA_SIZE, "live_workers=%d", live_threads.load(std::memory_order_acquire));
            log_event_t(&ev);
        } else {
            live_threads.fetch_sub(1, std::memory_order_acq_rel);
        }
    }

    static void* worker_entry(void* arg) {
        WorkerPool* pool = static_cast<WorkerPool*>(arg);
        pool->worker_loop();
        return nullptr;
    }

    void worker_loop() {
        while (true) {
            if (scheduler_paused.load(std::memory_order_acquire) &&
                !shutdown_requested.load(std::memory_order_acquire)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            workers_waiting_on_queue.fetch_add(1, std::memory_order_acq_rel);
            task_t task{};
            const bool has_task = queue->dequeue_task_for(&task, IDLE_TIMEOUT_MS);
            workers_waiting_on_queue.fetch_sub(1, std::memory_order_acq_rel);

            if (shutdown_requested.load(std::memory_order_acquire) && !has_task) {
                break;
            }

            if (!has_task) {
                const int current_live = live_threads.load(std::memory_order_acquire);
                const int target = desired_threads.load(std::memory_order_acquire);
                if (!shutdown_requested.load(std::memory_order_acquire) &&
                    current_live > target && current_live > min_threads) {
                    log_message("Auto-scale DOWN: workers=" + std::to_string(current_live - 1) +
                                " target=" + std::to_string(target));
                    break;
                }
                continue;
            }

            if (shutdown_requested.load(std::memory_order_acquire) && !task.func) {
                break;
            }
            if (!task.func) {
                continue;
            }

            workers_executing.fetch_add(1, std::memory_order_acq_rel);
            set_task_status(&task, TASK_RUNNING);
            task.start_time = get_time_ms();
            std::shared_ptr<RunningTaskWatchHandle> watch_handle;
            if (task_watchdog_) {
                watch_handle = task_watchdog_->register_running(task.id, task.start_time, task.timeout);
            }
            struct WatchUnregister {
                RunningTasksMonitor* mon;
                std::shared_ptr<RunningTaskWatchHandle> h;
                ~WatchUnregister() {
                    if (mon && h) {
                        mon->unregister(h);
                    }
                }
            } watch_guard{task_watchdog_.get(), watch_handle};

            metrics_record_task_start(metrics);
            log_message("Task " + std::to_string(task.id) + " RUNNING at " + std::to_string(task.start_time));
            try {
                task.func(task.arg);
                const bool proactive_after_body =
                    watch_handle && watch_handle->proactive_timeout.load(std::memory_order_acquire);
                if (!proactive_after_body) {
                    set_task_status(&task, TASK_COMPLETED);
                    log_message("Task " + std::to_string(task.id) + " COMPLETED");
                }
            } catch (...) {
                set_task_status(&task, TASK_FAILED);
                log_message("Task " + std::to_string(task.id) + " FAILED");
            }
            task.end_time = get_time_ms();
            bool timed_out = false;
            log_message("Task " + std::to_string(task.id) + " ENDED at " + std::to_string(task.end_time));
            const bool proactive =
                watch_handle && watch_handle->proactive_timeout.load(std::memory_order_acquire);
            if (proactive) {
                timed_out = true;
                set_task_status(&task, TASK_FAILED);
                log_message("Task " + std::to_string(task.id) +
                            " marked FAILED after proactive watchdog timeout");
            } else if (task.end_time - task.start_time > task.timeout) {
                timed_out = true;
                set_task_status(&task, TASK_FAILED);
                log_message("Task " + std::to_string(task.id) + " TIMEOUT: duration " +
                            std::to_string(task.end_time - task.start_time) + "ms > " +
                            std::to_string(task.timeout) + "ms");
            }
            metrics_record_task_end(
                metrics,
                task.status == TASK_COMPLETED,
                timed_out,
                task.end_time - task.start_time
            );
            workers_executing.fetch_sub(1, std::memory_order_acq_rel);
        }

        event_t stop_ev{};
        stop_ev.type = EVENT_WORKER_STOPPED;
        stop_ev.timestamp = get_time_ms();
        stop_ev.id = 0;
        snprintf(stop_ev.data, EVENT_DATA_SIZE, "live_workers=%d",
                 live_threads.load(std::memory_order_acquire) - 1);
        log_event_t(&stop_ev);
        live_threads.fetch_sub(1, std::memory_order_acq_rel);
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
    std::atomic<bool> shutdown_requested;
    int min_threads;
    int max_threads;
    std::atomic<int> desired_threads;
    std::atomic<int> live_threads;
    std::atomic<int> workers_executing;
    std::atomic<int> workers_waiting_on_queue;
    std::atomic<bool> scheduler_paused{false};
    pthread_t manager_thread{};
    bool manager_started;
    std::unique_ptr<RunningTasksMonitor> task_watchdog_;
};
