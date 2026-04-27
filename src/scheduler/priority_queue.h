#pragma once
#include <vector>
#include <stdexcept>
#include <limits>
#include <cerrno>
#include <cstdio>
#include "../../include/task.h"
#include "../../include/event.h"
#include "../logging/logger.h"
#include "../metrics/metrics_engine.h"
#include <pthread.h>
#include <cassert>
class TaskPriorityQueue {
    static constexpr uint64_t AGING_INTERVAL_MS = 200;
    static constexpr int AGING_MAX_BOOST = 20;

    struct queue_entry_t {
        task_t task;
        uint64_t enqueued_at_ms;
    };

public:
    TaskPriorityQueue() {
        pthread_mutex_init(&mutex, nullptr);
        pthread_cond_init(&cond, nullptr);
    }
    ~TaskPriorityQueue() {
        pthread_mutex_destroy(&mutex);
        pthread_cond_destroy(&cond);
    }
    void set_metrics(metrics_t* metrics_handle) {
        pthread_mutex_lock(&mutex);
        metrics = metrics_handle;
        pthread_mutex_unlock(&mutex);
    }
    void enqueue_task(const task_t& task, bool track_activity = true) {
        pthread_mutex_lock(&mutex);
        queue_entry_t entry{};
        entry.task = task;
        entry.enqueued_at_ms = get_time_ms();
        entries.push_back(entry);
        if (track_activity && task.func != nullptr) {
            metrics_record_queue_enqueue(metrics);
            // Emit event
            event_t ev{};
            ev.type = EVENT_TASK_ENQUEUED;
            ev.timestamp = entry.enqueued_at_ms;
            ev.id = task.id;
            snprintf(ev.data, EVENT_DATA_SIZE, "priority=%d", task.priority);
            log_event_t(&ev);
        }
        pthread_cond_signal(&cond);
        pthread_mutex_unlock(&mutex);
    }
    task_t dequeue_task() {
        pthread_mutex_lock(&mutex);
        while (entries.empty()) {
            pthread_cond_wait(&cond, &mutex);
        }
        const size_t best_index = pick_best_index();
        task_t top = entries[best_index].task;
        entries[best_index] = entries.back();
        entries.pop_back();
        if (top.func != nullptr) {
            metrics_record_queue_dequeue(metrics);
        }
        pthread_mutex_unlock(&mutex);
        return top;
    }
    bool dequeue_task_for(task_t* out_task, uint64_t timeout_ms) {
        if (!out_task) return false;
        pthread_mutex_lock(&mutex);
        if (entries.empty()) {
            struct timespec ts;
            clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_sec += static_cast<time_t>(timeout_ms / 1000ULL);
            ts.tv_nsec += static_cast<long>((timeout_ms % 1000ULL) * 1000000ULL);
            if (ts.tv_nsec >= 1000000000L) {
                ts.tv_sec += 1;
                ts.tv_nsec -= 1000000000L;
            }
            while (entries.empty()) {
                const int rc = pthread_cond_timedwait(&cond, &mutex, &ts);
                if (rc == ETIMEDOUT && entries.empty()) {
                    pthread_mutex_unlock(&mutex);
                    return false;
                }
                if (rc == EINTR) {
                    continue;
                }
            }
        }
        const size_t best_index = pick_best_index();
        *out_task = entries[best_index].task;
        entries[best_index] = entries.back();
        entries.pop_back();
        if (out_task->func != nullptr) {
            metrics_record_queue_dequeue(metrics);
        }
        pthread_mutex_unlock(&mutex);
        return true;
    }
    task_t peek() {
        pthread_mutex_lock(&mutex);
        if (entries.empty()) {
            pthread_mutex_unlock(&mutex);
            throw std::out_of_range("Heap is empty");
        }
        task_t t = entries[pick_best_index()].task;
        pthread_mutex_unlock(&mutex);
        return t;
    }

    bool empty() const {
        pthread_mutex_lock(const_cast<pthread_mutex_t*>(&mutex));
        bool is_empty = entries.empty();
        pthread_mutex_unlock(const_cast<pthread_mutex_t*>(&mutex));
        return is_empty;
    }
    size_t size() const {
        pthread_mutex_lock(const_cast<pthread_mutex_t*>(&mutex));
        size_t sz = entries.size();
        pthread_mutex_unlock(const_cast<pthread_mutex_t*>(&mutex));
        return sz;
    }

    /** Wake every waiter on the queue (e.g. graceful shutdown). Caller must not destroy queue until waiters exit. */
    void shutdown_broadcast() {
        pthread_mutex_lock(&mutex);
        pthread_cond_broadcast(&cond);
        pthread_mutex_unlock(&mutex);
    }

private:
    std::vector<queue_entry_t> entries;
    mutable pthread_mutex_t mutex;
    pthread_cond_t cond;
    metrics_t* metrics = nullptr;

    static uint64_t get_time_ms() {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        return ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
    }

    int effective_priority(const queue_entry_t& entry, uint64_t now_ms) const {
        const uint64_t waited_ms = now_ms - entry.enqueued_at_ms;
        const int aging_boost = static_cast<int>(waited_ms / AGING_INTERVAL_MS);
        const int capped_boost = aging_boost > AGING_MAX_BOOST ? AGING_MAX_BOOST : aging_boost;

        if (entry.task.priority > std::numeric_limits<int>::max() - capped_boost) {
            return std::numeric_limits<int>::max();
        }
        return entry.task.priority + capped_boost;
    }

    size_t pick_best_index() const {
        const uint64_t now_ms = get_time_ms();
        size_t best_index = 0;
        int best_effective_priority = effective_priority(entries[0], now_ms);
        uint64_t best_enqueued_at_ms = entries[0].enqueued_at_ms;

        for (size_t i = 1; i < entries.size(); ++i) {
            const int candidate_priority = effective_priority(entries[i], now_ms);
            const bool higher = candidate_priority > best_effective_priority;
            const bool tie_and_older =
                candidate_priority == best_effective_priority &&
                entries[i].enqueued_at_ms < best_enqueued_at_ms;
            if (higher || tie_and_older) {
                best_index = i;
                best_effective_priority = candidate_priority;
                best_enqueued_at_ms = entries[i].enqueued_at_ms;
            }
        }
        return best_index;
    }
};
