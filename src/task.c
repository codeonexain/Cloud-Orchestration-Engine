#include "task.h"
#include <string.h>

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
    memset(task->result, 0, TASK_RESULT_BUFFER_SIZE);
}

void set_task_status(task_t *task, task_status_t status) {
    if (!task) return;
    task->status = status;
}
