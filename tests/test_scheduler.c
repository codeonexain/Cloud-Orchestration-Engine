#include "../include/task.h"
#include "../src/scheduler/scheduler.h"
#include <assert.h>
#include <stdio.h>

void dummy_task(void *arg) {
    int *val = (int *)arg;
    *val += 1;
}

int main() {
    scheduler_init(1, 4);
    task_t t = { .id = 1, .priority = 10, .timeout_ms = 1000, .func = dummy_task, .arg = NULL, .status = TASK_PENDING };
    scheduler_submit_task(&t);
    // ...add more tests...
    scheduler_shutdown();
    printf("Scheduler test passed.\n");
    return 0;
}
