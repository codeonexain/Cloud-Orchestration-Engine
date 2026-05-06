#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    EVENT_NONE = 0,
    EVENT_TASK_ENQUEUED,
    EVENT_TASK_STARTED,
    EVENT_TASK_COMPLETED,
    EVENT_TASK_FAILED,
    EVENT_WORKER_STARTED,
    EVENT_WORKER_IDLE,
    EVENT_WORKER_STOPPED,
    EVENT_METRIC_UPDATE,
    EVENT_LOG_MESSAGE,
    EVENT_MONITOR_ANOMALY,
    // Add more as needed
} event_type_t;

#define EVENT_DATA_SIZE 256

typedef struct {
    event_type_t type;
    uint64_t timestamp;
    uint64_t id; // e.g., task or worker id
    char data[EVENT_DATA_SIZE]; // optional payload (message, serialized struct, etc.)
} event_t;

#ifdef __cplusplus
}
#endif
