#include "task/task.h"
#include <cstring>
#include "event/event.h"
#include "logging/logger.h"

void create_task(task_t *task, uint64_t id, int priority, uint64_t timeout, task_func_t func, void *arg) {
    if (!task) return;
    task->id = id;
    task->priority = priority;
    task->timeout = timeout;
    task->func = func;
    task->arg = arg;
    task->status = TASK_PENDING;
    task->start_time = 0;
    task->end_time = 0;
    memset(task->result, 0, TASK_RESULT_BUFFER_SIZE); //clears results buffer 
}

void set_task_status(task_t *task, task_status_t status) {
    if (!task) return;
    task->status = status;
    // Emit event for task status change
    event_t ev{};  //initialize event struct with zeros
    ev.timestamp = (uint64_t)time(nullptr);
    ev.id = task->id;
    switch (status) {
        case TASK_RUNNING: ev.type = EVENT_TASK_STARTED; break;
        case TASK_COMPLETED: ev.type = EVENT_TASK_COMPLETED; break;
        case TASK_FAILED: ev.type = EVENT_TASK_FAILED; break;
        default: ev.type = EVENT_NONE; break;
    }
    snprintf(ev.data, EVENT_DATA_SIZE, "priority=%d", task->priority);
    if (ev.type != EVENT_NONE) log_event_t(&ev); //prevents buffer overflow 
}
