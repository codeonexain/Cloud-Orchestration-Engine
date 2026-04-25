#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "../metrics/metrics_engine.h"

/** Per-task handle shared between worker and watchdog (timeout before worker finishes). */
struct RunningTaskWatchHandle {
    uint64_t task_id = 0;
    uint64_t start_ms = 0;
    uint64_t timeout_ms = 0;
    std::atomic<bool> proactive_timeout{false};
};

/**
 * Background monitor: periodically scans registered RUNNING tasks and detects wall-clock
 * timeout before the worker marks completion. Uses a fixed sleep interval to avoid
 * high CPU polling.
 */
class RunningTasksMonitor {
public:
    explicit RunningTasksMonitor(metrics_t* metrics);
    ~RunningTasksMonitor();

    RunningTasksMonitor(const RunningTasksMonitor&) = delete;
    RunningTasksMonitor& operator=(const RunningTasksMonitor&) = delete;

    std::shared_ptr<RunningTaskWatchHandle> register_running(uint64_t task_id, uint64_t start_ms, uint64_t timeout_ms);
    void unregister(const std::shared_ptr<RunningTaskWatchHandle>& handle);

    void shutdown();

private:
    void loop();

    metrics_t* metrics_;
    std::mutex slots_mutex_;
    std::vector<std::shared_ptr<RunningTaskWatchHandle>> slots_;
    std::atomic<bool> stop_{false};
    std::thread worker_;
};
