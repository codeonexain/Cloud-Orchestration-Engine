#include "running_tasks_monitor.h"

#include <chrono>
#include <algorithm>
#include <string>
#include <time.h>

#include "../metrics/metrics_engine.h"
#include "../logging/logger.h"

static uint64_t now_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
}

RunningTasksMonitor::RunningTasksMonitor(metrics_t* metrics) : metrics_(metrics) {
    worker_ = std::thread([this] { loop(); });
}

RunningTasksMonitor::~RunningTasksMonitor() {
    shutdown();
}

std::shared_ptr<RunningTaskWatchHandle> RunningTasksMonitor::register_running(
    uint64_t task_id, uint64_t start_ms, uint64_t timeout_ms) {
    auto handle = std::make_shared<RunningTaskWatchHandle>();
    handle->task_id = task_id;
    handle->start_ms = start_ms;
    handle->timeout_ms = timeout_ms;
    handle->proactive_timeout.store(false, std::memory_order_release);
    std::lock_guard<std::mutex> lock(slots_mutex_);
    slots_.push_back(handle);
    return handle;
}

void RunningTasksMonitor::unregister(const std::shared_ptr<RunningTaskWatchHandle>& handle) {
    if (!handle) return;
    std::lock_guard<std::mutex> lock(slots_mutex_);
    slots_.erase(std::remove(slots_.begin(), slots_.end(), handle), slots_.end());
}

void RunningTasksMonitor::shutdown() {
    stop_.store(true, std::memory_order_release);
    if (worker_.joinable()) {
        worker_.join();
    }
}

void RunningTasksMonitor::loop() {
    constexpr int k_scan_interval_ms = 100;

    while (!stop_.load(std::memory_order_acquire)) {
        std::vector<std::shared_ptr<RunningTaskWatchHandle>> snapshot;
        {
            std::lock_guard<std::mutex> lock(slots_mutex_);
            snapshot = slots_;
        }

        const uint64_t now = now_ms();
        if (stop_.load(std::memory_order_acquire)) {
            break;
        }
        for (const auto& slot : snapshot) {
            if (!slot) {
                continue;
            }
            if (slot->proactive_timeout.load(std::memory_order_acquire)) {
                continue;
            }
            if (slot->timeout_ms == 0) {
                continue;
            }
            if (now < slot->start_ms + slot->timeout_ms) {
                continue;
            }
            bool expected = false;
            if (slot->proactive_timeout.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
                log_message("Watchdog: task " + std::to_string(slot->task_id) +
                            " exceeded timeout (proactive) elapsed_ms=" + std::to_string(now - slot->start_ms) +
                            " limit_ms=" + std::to_string(slot->timeout_ms));
                metrics_record_watchdog_proactive(metrics_);
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(k_scan_interval_ms));
    }
}
