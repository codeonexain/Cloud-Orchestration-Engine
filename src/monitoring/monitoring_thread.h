#pragma once
#include "../worker/worker_pool.h"
#include "../scheduler/priority_queue.h"
#include "../metrics/metrics_engine.h"
#include "../logging/logger.h"
#include "../../include/event.h"
#include <atomic>
#include <thread>
#include <chrono>
#include <cstring>

class MonitoringThread {
public:
    MonitoringThread(WorkerPool* pool, TaskPriorityQueue* queue, metrics_t* metrics, int interval_ms = 1000)
        : pool_(pool), queue_(queue), metrics_(metrics), interval_ms_(interval_ms), stop_flag_(false) {}

    void start() {
        stop_flag_ = false;
        thread_ = std::thread(&MonitoringThread::run, this);
    }

    void stop() {
        stop_flag_ = true;
        if (thread_.joinable()) thread_.join();
    }

    ~MonitoringThread() { stop(); }

private:
    void run() {
        int last_completed = -1;
        int idle_cycles = 0;
        while (!stop_flag_) {
            int live = pool_->get_live_workers();
            int active = pool_->get_active_workers();
            int idle = pool_->get_idle_workers();
            size_t qsize = queue_->size();
            metrics_snapshot_t snap = metrics_get_snapshot(metrics_);
            event_t ev{};
            ev.timestamp = (uint64_t)time(nullptr);
            // Example anomaly: all workers idle for too long
            if (idle == live && live > 0) {
                idle_cycles++;
                if (idle_cycles > 5) {
                    ev.type = EVENT_MONITOR_ANOMALY;
                    ev.id = 0;
                    strncpy(ev.data, "All workers idle for extended period", EVENT_DATA_SIZE-1);
                    log_event_t(&ev);
                }
            } else {
                idle_cycles = 0;
            }
            // Example anomaly: no progress in completed tasks
            if ((int)snap.tasks_completed == last_completed) {
                ev.type = EVENT_MONITOR_ANOMALY;
                ev.id = 0;
                strncpy(ev.data, "No new completed tasks detected", EVENT_DATA_SIZE-1);
                log_event_t(&ev);
            } else {
                last_completed = (int)snap.tasks_completed;
            }
            // Example anomaly: too many failed tasks
            if (snap.tasks_failed > 0 && snap.tasks_failed > snap.tasks_completed / 2) {
                ev.type = EVENT_MONITOR_ANOMALY;
                ev.id = 0;
                strncpy(ev.data, "High failure rate detected", EVENT_DATA_SIZE-1);
                log_event_t(&ev);
            }
            // Example anomaly: queue growing too large
            if (qsize > 100) {
                ev.type = EVENT_MONITOR_ANOMALY;
                ev.id = 0;
                strncpy(ev.data, "Task queue size exceeds 100", EVENT_DATA_SIZE-1);
                log_event_t(&ev);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms_));
        }
    }

    WorkerPool* pool_;
    TaskPriorityQueue* queue_;
    metrics_t* metrics_;
    int interval_ms_;
    std::atomic<bool> stop_flag_;
    std::thread thread_;
};