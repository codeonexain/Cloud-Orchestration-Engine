# Task Orchestration Engine in C++

## 1. Title Page

- Project Title: Task Orchestration Engine in C++
- Course Name: [Insert Course Name]
- Instructor Name: [Insert Instructor Name]
- Submitted By: [Insert Names and Roll Numbers]
- University: FAST Karachi
- Submission Date: [Insert Date]

---

## 2. Abstract

This project delivers a high-performance task orchestration engine in C++ that schedules and executes user-defined tasks through a multithreaded worker pool. The system exposes a RESTful API for submitting tasks with priorities and timeouts, monitors runtime behavior, and emits real-time events over WebSocket for a dashboard UI. Scheduling is based on a priority queue with an aging mechanism to prevent starvation, while a manager thread dynamically scales worker threads based on queue pressure. A watchdog monitors running tasks and proactively flags timeouts before completion, and a metrics engine aggregates throughput and execution statistics that are retrievable through an API endpoint. The implementation uses C++17, POSIX threads, and the Mongoose HTTP/WebSocket library, plus a React + TypeScript dashboard for visualization. The outcome is a lightweight orchestration layer suitable for OS-level concepts such as scheduling, concurrency, synchronization, and performance analysis, while keeping the design modular and extensible for future improvements.

---

## 3. Introduction

### Background
Modern systems require reliable task scheduling, resource utilization, and monitoring. Task orchestration engines coordinate how work is queued, executed, and observed, which makes them a key concept in operating systems and distributed computing.

### Problem Statement
Design and implement a lightweight orchestration engine that can accept tasks via API, schedule them with priority and fairness, execute them concurrently, and expose real-time observability.

### Motivation
The project demonstrates OS fundamentals such as thread management, synchronization, scheduling policies, and performance monitoring within a practical, end-to-end system.

### Scope
The scope includes a local multithreaded scheduler, worker pool, task timeouts, metrics tracking, event streaming, and a dashboard. Distributed execution and persistence are out of scope.

---

## 4. Objectives

- Build a thread-safe task queue with priority scheduling and starvation prevention.
- Execute tasks using a scalable worker pool with controlled lifecycle.
- Detect task timeouts using a watchdog mechanism.
- Provide real-time logging, metrics, and monitoring.
- Expose REST APIs and WebSocket event streams.
- Provide a dashboard for runtime visibility.

---

## 5. Literature Review / Related Work

- **Apache Airflow**: Workflow orchestration with DAG-based scheduling; powerful but heavy for a single-node OS project.
- **Kubernetes Jobs**: Distributed scheduling and container-based execution; robust but complex for a focused OS assignment.

**Comparison**: This project is intentionally lightweight and single-node, prioritizing clarity of scheduling logic, thread control, and observability without the operational complexity of cluster systems.

---

## 6. System Overview

### High-Level Flow

```
User -> REST API -> Priority Queue -> Worker Pool -> Execution -> Logs/Metrics -> Dashboard
                             |                           |
                             +---- Watchdog -----------+ +-> Event Stream (WebSocket)
```

### Summary
Users submit tasks through HTTP. Tasks enter a priority queue, are executed by worker threads, and update logs and metrics. Events are streamed to the dashboard using WebSockets.

---

## 7. Methodology / Design Approach

### 7.1 Development Model
- Modular components (queue, worker pool, metrics, logging, API).
- Incremental development with unit-style functionality tests.

### 7.2 Tools & Technologies
- C++17
- POSIX threads (pthreads)
- Mongoose HTTP/WebSocket server
- CMake build system
- React + TypeScript + Vite dashboard

---

## 8. System Architecture

### Modules and Responsibilities

- **Task Queue**: Manages task ordering with priority and aging.
- **Worker Pool**: Executes tasks and scales threads dynamically.
- **Execution Engine**: Invokes task callbacks and handles completion.
- **Logging System**: Asynchronous logging with batching and event emission.
- **Metrics Engine**: Aggregates throughput, latency, and counters.
- **Monitoring Thread**: Detects anomalies such as idle workers or high failures.
- **API Server**: Accepts tasks and exposes metrics and control endpoints.
- **Event Stream**: WebSocket broadcast for real-time UI updates.

---

## 9. Core Implementation Details

### 9.1 Task Structure
Each task contains ID, priority, timeout, status, and a callback function. This is defined in the task module and used throughout the system.

### 9.2 Scheduling Algorithm
The scheduler selects the task with the highest effective priority. Aging adds a bounded boost based on wait time to prevent starvation (interval 200 ms, max boost 20).

### 9.3 Thread Pool Design
Workers are managed by a pool with a min/max bound. Threads are joinable, and a manager thread scales worker count based on queue size and idleness.

### 9.4 Timeout Handling
A watchdog monitors running tasks. If the wall-clock time exceeds the timeout, a proactive timeout flag is set and the task is marked as failed when it returns.

### 9.5 Dynamic Scaling
The manager thread periodically checks queue size. If queue pressure is high, it spawns a new worker up to a cap; if queue is empty, it reduces desired threads and allows workers to exit idle.

### 9.6 Logging System
Logs are pushed into a bounded queue and flushed by a dedicated logging thread. Events are also broadcast to the WebSocket stream for UI visibility.

### 9.7 Metrics Engine
The metrics module tracks started/completed/failed tasks, timeouts, queue activity, total execution time, and exposes throughput and average execution time.

---

## 10. Algorithms Used

- **Priority Scheduling**: Selects the highest priority task available.
- **Aging**: Increases effective priority based on waiting time to avoid starvation.
- **Worker Scaling**: Adjusts desired thread count based on queue depth and idle cycles.

---

## 11. Synchronization & Concurrency

- Mutexes protect shared state in queue, metrics, and registries.
- Condition variables allow workers to sleep efficiently while waiting on tasks.
- Atomics handle shutdown flags, worker counts, and watchdog state.
- Joinable threads ensure clean shutdown without zombies.

---

## 12. Testing & Results

### 12.1 Test Cases
Implemented in `tests/test_functionality.cpp`:

- Queue enqueue/dequeue metrics correctness.
- Metrics calculation accuracy (throughput and averages).
- Priority aging prevents starvation.
- Worker pool lifecycle and shutdown behavior.
- Watchdog proactive timeout detection.

### 12.2 Performance Results
The metrics engine exposes real-time throughput and average execution time via `GET /metrics`. Representative results should be captured during demo runs (e.g., with mixed sleep/cpu/io tasks) and recorded here.

---

## 13. Performance Analysis

- **Queue selection cost**: O(n) scan for best task; acceptable for moderate queues but can be optimized with a heap or indexed structure.
- **Logging backpressure**: Log queue is bounded; excess logs are dropped to avoid blocking workers.
- **WebSocket broadcast**: Single event loop handles all clients; can be parallelized for high fan-out.

---

## 14. Challenges & Solutions

| Challenge | Solution |
| --- | --- |
| Preventing starvation in priority scheduling | Implemented aging with capped boosts. |
| Safe worker shutdown | Used joinable threads and broadcast wakeups. |
| Detecting timeout before completion | Added a proactive watchdog monitor. |
| Keeping logging non-blocking | Introduced a bounded log queue with a flush thread. |
| Balancing throughput and resource usage | Implemented bounded autoscaling. |

---

## 15. Team Work Distribution

| Member Name | Roll No | Responsibilities |
| --- | --- | --- |
| Faizan Basheer | 24K-0571 | Core scheduling and execution pipeline, worker pool and queues, realtime interface integration |
| Pankaj Lal | 24K-0805 | Eventing and logging pipeline, runtime monitoring, baseline timeout handling |
| Shehryar Rafiq | 24K-0569 | Metrics and performance analytics, autoscaling and lifecycle controls, advanced timeout safeguards |

---

## 16. Project Timeline

| Week | Task |
| --- | --- |
| Week 1 | Design |
| Week 2 | Queue + Threads |
| Week 3 | Scheduling + Timeout |
| Week 4 | Logging + Metrics |
| Week 5 | Testing + Report |

---

## 17. Future Enhancements

- Persistent task storage and replay on restart.
- Authentication and role-based API access.
- Additional task types and custom plugins.
- Distributed workers across multiple nodes.
- Advanced scheduling policies and QoS guarantees.

---

## 18. Conclusion

The project successfully demonstrates a complete task orchestration engine with scheduling, concurrency, monitoring, and observability in C++. It highlights core OS concepts such as priority scheduling, thread synchronization, and resource management, while also providing real-time metrics and a dashboard for visibility. The modular design allows future expansion into more advanced orchestration capabilities.

---

## 19. References

- Mongoose HTTP/WebSocket Library: https://github.com/cesanta/mongoose
- POSIX Threads (pthreads) documentation
- C++17 standard library documentation
- React + Vite documentation (dashboard UI)
