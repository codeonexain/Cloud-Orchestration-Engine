#ifndef API_SERVER_H
#define API_SERVER_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void api_server_start(int port);
void api_server_stop();

#ifdef __cplusplus
}

class TaskPriorityQueue;
class WorkerPool;
void api_server_set_context(TaskPriorityQueue* queue, WorkerPool* pool, void* metrics);
#endif

#endif // API_SERVER_H
