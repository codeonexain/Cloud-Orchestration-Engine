#pragma once
#include <vector>
#include <stdexcept>
#include "../../include/task.h"
#include "../metrics/metrics_engine.h"
#include <pthread.h>
#include <cassert>
class TaskPriorityQueue {
public:
    TaskPriorityQueue() {
        pthread_mutex_init(&mutex, nullptr);
        pthread_cond_init(&cond, nullptr);
    }
    ~TaskPriorityQueue() {
        pthread_mutex_destroy(&mutex);
        pthread_cond_destroy(&cond);
    }
    void set_metrics(metrics_t* metrics_handle) {
        pthread_mutex_lock(&mutex);
        metrics = metrics_handle;
        pthread_mutex_unlock(&mutex);
    }
    void enqueue_task(const task_t& task, bool track_activity = true) {
        pthread_mutex_lock(&mutex);
        heap.push_back(task);
        heapify_up(heap.size() - 1);
        if (track_activity && task.func != nullptr) {
            metrics_record_queue_enqueue(metrics);
        }
        pthread_cond_signal(&cond); 
        pthread_mutex_unlock(&mutex);
    }
    task_t dequeue_task() {
        pthread_mutex_lock(&mutex);
        while (heap.empty()) {
            pthread_cond_wait(&cond, &mutex);
        }
        task_t top = heap[0];
        heap[0] = heap.back();
        heap.pop_back();
        if (!heap.empty()) heapify_down(0);
        if (top.func != nullptr) {
            metrics_record_queue_dequeue(metrics);
        }
        pthread_mutex_unlock(&mutex);
        return top;
    }
    task_t peek() {
        pthread_mutex_lock(&mutex);
        if (heap.empty()) {
            pthread_mutex_unlock(&mutex);
            throw std::out_of_range("Heap is empty");
        }
        task_t t = heap[0];
        pthread_mutex_unlock(&mutex);
        return t;
    }

    bool empty() const {
        pthread_mutex_lock(const_cast<pthread_mutex_t*>(&mutex));
        bool is_empty = heap.empty();
        pthread_mutex_unlock(const_cast<pthread_mutex_t*>(&mutex));
        return is_empty;
    }
    size_t size() const {
        pthread_mutex_lock(const_cast<pthread_mutex_t*>(&mutex));
        size_t sz = heap.size();
        pthread_mutex_unlock(const_cast<pthread_mutex_t*>(&mutex));
        return sz;
    }

private:
    std::vector<task_t> heap;
    mutable pthread_mutex_t mutex;
    pthread_cond_t cond;
    metrics_t* metrics = nullptr;

    bool higher_priority(const task_t& a, const task_t& b) const {
        return a.priority > b.priority;
    }

    void heapify_up(size_t idx) {
        while (idx > 0) {
            size_t parent = (idx - 1) / 2;
            if (higher_priority(heap[idx], heap[parent])) {
                std::swap(heap[idx], heap[parent]);
                idx = parent;
            } else {
                break;
            }
        }
    }
    void heapify_down(size_t idx) {
        size_t n = heap.size();
        while (true) {
            size_t left = 2 * idx + 1;
            size_t right = 2 * idx + 2;
            size_t largest = idx;
            if (left < n && higher_priority(heap[left], heap[largest])) largest = left;
            if (right < n && higher_priority(heap[right], heap[largest])) largest = right;
            if (largest != idx) {
                std::swap(heap[idx], heap[largest]);
                idx = largest;
            } else {
                break;
            }
        }
    }
};
