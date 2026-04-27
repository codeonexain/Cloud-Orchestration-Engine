#include "metrics_engine.h"
#include "event.h"
#include "src/logging/logger.h"
#include <sstream>

static uint64_t now_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL;
}

void metrics_init(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_init(&metrics->mutex, nullptr);
    metrics->tasks_started = 0;
    metrics->tasks_completed = 0;
    metrics->tasks_failed = 0;
    metrics->tasks_timed_out = 0;
    metrics->watchdog_proactive_timeouts = 0;
    metrics->queue_enqueued = 0;
    metrics->queue_dequeued = 0;
    metrics->total_execution_time_ms = 0;
    metrics->first_task_start_ms = 0;
    metrics->last_task_end_ms = 0;
}

void metrics_destroy(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_destroy(&metrics->mutex);
}

void metrics_record_task_start(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    metrics->tasks_started++;
    if (metrics->first_task_start_ms == 0) {
        metrics->first_task_start_ms = now_ms();
    }
    pthread_mutex_unlock(&metrics->mutex);
    // Emit event
    event_t ev{};
    ev.type = EVENT_METRIC_UPDATE;
    ev.timestamp = now_ms();
    ev.id = 0;
    snprintf(ev.data, EVENT_DATA_SIZE, "tasks_started=%llu", (unsigned long long)metrics->tasks_started);
    log_event_t(&ev);
}

void metrics_record_task_end(metrics_t* metrics, bool successful, bool timed_out, uint64_t execution_time_ms) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    if (successful) {
        metrics->tasks_completed++;
        metrics->total_execution_time_ms += execution_time_ms;
    } else {
        metrics->tasks_failed++;
    }
    if (timed_out) {
        metrics->tasks_timed_out++;
    }
    metrics->last_task_end_ms = now_ms();
    pthread_mutex_unlock(&metrics->mutex);
    // Emit event
    #include "event.h"
    #include "src/logging/logger.h"
    event_t ev{};
    ev.type = EVENT_METRIC_UPDATE;
    ev.timestamp = now_ms();
    ev.id = 0;
    snprintf(ev.data, EVENT_DATA_SIZE, "completed=%llu failed=%llu timed_out=%llu", (unsigned long long)metrics->tasks_completed, (unsigned long long)metrics->tasks_failed, (unsigned long long)metrics->tasks_timed_out);
    log_event_t(&ev);
}

void metrics_record_queue_enqueue(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    metrics->queue_enqueued++;
    pthread_mutex_unlock(&metrics->mutex);
    // Emit event
    #include "event.h"
    #include "src/logging/logger.h"
    event_t ev{};
    ev.type = EVENT_METRIC_UPDATE;
    ev.timestamp = now_ms();
    ev.id = 0;
    snprintf(ev.data, EVENT_DATA_SIZE, "queue_enqueued=%llu", (unsigned long long)metrics->queue_enqueued);
    log_event_t(&ev);
}

void metrics_record_queue_dequeue(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    metrics->queue_dequeued++;
    pthread_mutex_unlock(&metrics->mutex);
    // Emit event
    #include "event.h"
    #include "src/logging/logger.h"
    event_t ev{};
    ev.type = EVENT_METRIC_UPDATE;
    ev.timestamp = now_ms();
    ev.id = 0;
    snprintf(ev.data, EVENT_DATA_SIZE, "queue_dequeued=%llu", (unsigned long long)metrics->queue_dequeued);
    log_event_t(&ev);
}

void metrics_record_watchdog_proactive(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    metrics->watchdog_proactive_timeouts++;
    pthread_mutex_unlock(&metrics->mutex);
}

metrics_snapshot_t metrics_get_snapshot(metrics_t* metrics) {
    metrics_snapshot_t snapshot{};
    if (!metrics) return snapshot;

    const uint64_t current_ms = now_ms();
    pthread_mutex_lock(&metrics->mutex);
    snapshot.tasks_started = metrics->tasks_started;
    snapshot.tasks_completed = metrics->tasks_completed;
    snapshot.tasks_failed = metrics->tasks_failed;
    snapshot.tasks_timed_out = metrics->tasks_timed_out;
    snapshot.watchdog_proactive_timeouts = metrics->watchdog_proactive_timeouts;
    snapshot.queue_enqueued = metrics->queue_enqueued;
    snapshot.queue_dequeued = metrics->queue_dequeued;
    snapshot.total_execution_time_ms = metrics->total_execution_time_ms;
    if (metrics->first_task_start_ms != 0) {
        const uint64_t end_ms = (metrics->last_task_end_ms != 0) ? metrics->last_task_end_ms : current_ms;
        snapshot.runtime_ms = end_ms - metrics->first_task_start_ms;
    } else {
        snapshot.runtime_ms = 0;
    }
    pthread_mutex_unlock(&metrics->mutex);

    const double runtime_sec = snapshot.runtime_ms / 1000.0;
    snapshot.throughput_tasks_per_sec = (runtime_sec > 0.0)
        ? (static_cast<double>(snapshot.tasks_completed) / runtime_sec)
        : 0.0;
    snapshot.avg_execution_time_ms = (snapshot.tasks_completed > 0)
        ? (static_cast<double>(snapshot.total_execution_time_ms) / snapshot.tasks_completed)
        : 0.0;
    return snapshot;
}

std::string metrics_to_string(metrics_t* metrics) {
    metrics_snapshot_t snapshot = metrics_get_snapshot(metrics);

    std::ostringstream out;
    out << "Metrics { started=" << snapshot.tasks_started
        << ", completed=" << snapshot.tasks_completed
        << ", failed=" << snapshot.tasks_failed
        << ", timed_out=" << snapshot.tasks_timed_out
        << ", watchdog_proactive=" << snapshot.watchdog_proactive_timeouts
        << ", enqueued=" << snapshot.queue_enqueued
        << ", dequeued=" << snapshot.queue_dequeued
        << ", total_exec_ms=" << snapshot.total_execution_time_ms
        << ", runtime_ms=" << snapshot.runtime_ms
        << ", throughput_tps=" << snapshot.throughput_tasks_per_sec
        << ", avg_exec_ms=" << snapshot.avg_execution_time_ms
        << " }";
    return out.str();
}
