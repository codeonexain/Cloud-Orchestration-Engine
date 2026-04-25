#include "metrics_engine.h"

#include <sstream>

void metrics_init(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_init(&metrics->mutex, nullptr);
    metrics->tasks_started = 0;
    metrics->tasks_completed = 0;
    metrics->tasks_failed = 0;
    metrics->tasks_timed_out = 0;
    metrics->queue_enqueued = 0;
    metrics->queue_dequeued = 0;
    metrics->total_execution_time_ms = 0;
}

void metrics_destroy(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_destroy(&metrics->mutex);
}

void metrics_record_task_start(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    metrics->tasks_started++;
    pthread_mutex_unlock(&metrics->mutex);
}

void metrics_record_task_end(metrics_t* metrics, bool successful, bool timed_out, uint64_t execution_time_ms) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    if (successful) {
        metrics->tasks_completed++;
    } else {
        metrics->tasks_failed++;
    }
    if (timed_out) {
        metrics->tasks_timed_out++;
    }
    metrics->total_execution_time_ms += execution_time_ms;
    pthread_mutex_unlock(&metrics->mutex);
}

void metrics_record_queue_enqueue(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    metrics->queue_enqueued++;
    pthread_mutex_unlock(&metrics->mutex);
}

void metrics_record_queue_dequeue(metrics_t* metrics) {
    if (!metrics) return;
    pthread_mutex_lock(&metrics->mutex);
    metrics->queue_dequeued++;
    pthread_mutex_unlock(&metrics->mutex);
}

metrics_snapshot_t metrics_get_snapshot(metrics_t* metrics) {
    metrics_snapshot_t snapshot{};
    if (!metrics) return snapshot;

    pthread_mutex_lock(&metrics->mutex);
    snapshot.tasks_started = metrics->tasks_started;
    snapshot.tasks_completed = metrics->tasks_completed;
    snapshot.tasks_failed = metrics->tasks_failed;
    snapshot.tasks_timed_out = metrics->tasks_timed_out;
    snapshot.queue_enqueued = metrics->queue_enqueued;
    snapshot.queue_dequeued = metrics->queue_dequeued;
    snapshot.total_execution_time_ms = metrics->total_execution_time_ms;
    pthread_mutex_unlock(&metrics->mutex);
    return snapshot;
}

std::string metrics_to_string(metrics_t* metrics) {
    metrics_snapshot_t snapshot = metrics_get_snapshot(metrics);
    const uint64_t finished = snapshot.tasks_completed + snapshot.tasks_failed;
    const uint64_t avg_time_ms = finished ? (snapshot.total_execution_time_ms / finished) : 0;

    std::ostringstream out;
    out << "Metrics { started=" << snapshot.tasks_started
        << ", completed=" << snapshot.tasks_completed
        << ", failed=" << snapshot.tasks_failed
        << ", timed_out=" << snapshot.tasks_timed_out
        << ", enqueued=" << snapshot.queue_enqueued
        << ", dequeued=" << snapshot.queue_dequeued
        << ", total_exec_ms=" << snapshot.total_execution_time_ms
        << ", avg_exec_ms=" << avg_time_ms
        << " }";
    return out.str();
}
