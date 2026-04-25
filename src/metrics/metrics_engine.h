#pragma once

#include <stdint.h>
#include <pthread.h>
#include <string>

typedef struct {
    uint64_t tasks_started;
    uint64_t tasks_completed;
    uint64_t tasks_failed;
    uint64_t tasks_timed_out;
    uint64_t watchdog_proactive_timeouts;
    uint64_t queue_enqueued;
    uint64_t queue_dequeued;
    uint64_t total_execution_time_ms;
    uint64_t runtime_ms;
    double throughput_tasks_per_sec;
    double avg_execution_time_ms;
} metrics_snapshot_t;

typedef struct {
    pthread_mutex_t mutex;
    uint64_t tasks_started;
    uint64_t tasks_completed;
    uint64_t tasks_failed;
    uint64_t tasks_timed_out;
    uint64_t watchdog_proactive_timeouts;
    uint64_t queue_enqueued;
    uint64_t queue_dequeued;
    uint64_t total_execution_time_ms;
    uint64_t first_task_start_ms;
    uint64_t last_task_end_ms;
} metrics_t;

void metrics_init(metrics_t* metrics);
void metrics_destroy(metrics_t* metrics);
void metrics_record_task_start(metrics_t* metrics);
void metrics_record_task_end(metrics_t* metrics, bool successful, bool timed_out, uint64_t execution_time_ms);
void metrics_record_queue_enqueue(metrics_t* metrics);
void metrics_record_queue_dequeue(metrics_t* metrics);
void metrics_record_watchdog_proactive(metrics_t* metrics);
metrics_snapshot_t metrics_get_snapshot(metrics_t* metrics);
std::string metrics_to_string(metrics_t* metrics);
