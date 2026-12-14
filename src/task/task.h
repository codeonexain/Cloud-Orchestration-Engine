#pragma once    //This makes sure the file is included only once.
#include <stdint.h>  //gives fixed-size types like uint64_t
#include <stddef.h> //basic utilities (like NULL)

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TASK_PENDING = 0,
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED
} task_status_t;

typedef void (*task_func_t)(void *arg); 
//used function pointer to allow task to run dynamic functions
#define TASK_RESULT_BUFFER_SIZE 256

typedef struct {
    uint64_t id;
    int priority;
    uint64_t timeout; // in ms
    task_func_t func;
    void *arg;  // generic arugument passed to string
    task_status_t status;
    uint64_t start_time;
    uint64_t end_time;
    char result[TASK_RESULT_BUFFER_SIZE];
} task_t;

// Helper to initialize a task
void create_task(task_t *task, uint64_t id, int priority, uint64_t timeout, task_func_t func, void *arg);
// Status transition
void set_task_status(task_t *task, task_status_t status);

#ifdef __cplusplus
}
#endif
