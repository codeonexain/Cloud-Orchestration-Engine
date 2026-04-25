#pragma once
#include <vector>
#include <pthread.h>
#include <atomic>
#include "../../include/task.h"
#include "../metrics/metrics_engine.h"
#include "../scheduler/priority_queue.h"
#include "../logging/logger.h"

class WorkerPool {
public:
    WorkerPool(TaskPriorityQueue* queue, int num_threads, metrics_t* metrics = nullptr)
        : queue(queue), metrics(metrics), running(true), thread_count(num_threads) {
        for (int i = 0; i < thread_count; ++i) {
            pthread_t tid;
            pthread_create(&tid, nullptr, &WorkerPool::worker_entry, this);
            threads.push_back(tid);
        }
    }

    ~WorkerPool() {
        shutdown();
    }

    void shutdown() {
        running = false;
        for (int i = 0; i < thread_count; ++i) {
            queue->enqueue_task(task_t{}); 
        }
        for (pthread_t tid : threads) {
            pthread_join(tid, nullptr);
        }
        threads.clear();
    }

    static void* worker_entry(void* arg) {
        WorkerPool* pool = static_cast<WorkerPool*>(arg);
        pool->worker_loop();
        return nullptr;
    }

    void worker_loop() {
        while (running) {
            task_t task = queue->dequeue_task();
            if (!running) break;
            if (task.func) {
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
        }
    }
    static uint64_t get_time_ms() {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        return ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
    }

private:
    TaskPriorityQueue* queue;
    metrics_t* metrics;
    std::vector<pthread_t> threads;
    std::atomic<bool> running;
    int thread_count;
};
