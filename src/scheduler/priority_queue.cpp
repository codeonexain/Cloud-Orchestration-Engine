#include "priority_queue.h"
#include <iostream>
#ifdef PRIORITY_QUEUE_TEST
#include <random>
#include <chrono>

int main() {
    TaskPriorityQueue pq;
    std::vector<task_t> tasks;
    // Generate 10000 tasks with random priorities
    for (int i = 0; i < 10000; ++i) {
        task_t t;
        t.id = i;
        t.priority = rand() % 10000;
        pq.push(t);
    }
    int last_priority = 10001;
    while (!pq.empty()) {
        task_t t = pq.pop();
        if (t.priority > last_priority) {
            std::cerr << "Heap property violated!" << std::endl;
            return 1;
        }
        last_priority = t.priority;
    }
    std::cout << "Stress test passed!" << std::endl;
    return 0;
}
#endif
