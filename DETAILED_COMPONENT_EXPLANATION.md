# Task Orchestration Engine - Component Detailed Explanation

This document explains the four core parts of the project: **Scheduling**, **Worker Pool**, **Execution Pipeline**, and **Dashboard** in simple language with exact code references.

---

## 1. SCHEDULING SYSTEM (Priority Queue) 🗂️

### What Does Scheduling Do?
The scheduler decides **WHICH TASK** should run **WHEN**. Imagine a restaurant queue - you don't serve people randomly; you have rules about who goes first (VIPs get served first, elderly get priority, etc.). The scheduler does the same for tasks.

### Files Involved:
- **Header:** [src/scheduler/priority_queue.h](src/scheduler/priority_queue.h)
- **Implementation:** [src/scheduler/priority_queue.cpp](src/scheduler/priority_queue.cpp)

### How It Works (Simple Explanation):

#### The Task Structure (What Gets Queued)
See [src/task/task.h](src/task/task.h#L17-L28):

```cpp
typedef struct {
    uint64_t id;           // Unique ID for the task
    int priority;          // Higher number = more important
    uint64_t timeout;      // How long (ms) before timeout
    task_func_t func;      // The actual function to run
    void *arg;             // Data to pass to the function
    task_status_t status;  // PENDING, RUNNING, COMPLETED, FAILED
    uint64_t start_time;   // When it started
    uint64_t end_time;     // When it finished
    char result[256];      // Output/result buffer
} task_t;
```

#### The Queue Structure
The [TaskPriorityQueue](src/scheduler/priority_queue.h#L12-L28) has:

```
ENTRIES STORED IN A VECTOR:
┌─────────┬─────────┬─────────┐
│ Task 1  │ Task 2  │ Task 3  │
│ pri=10  │ pri=50  │ pri=5   │
└─────────┴─────────┴─────────┘
         ↓ (When task needed)
  Pick the one with:
  - HIGHEST priority
  - PLUS boost for waiting too long (aging)
```

#### Key Features:

**1. Priority-Based Selection**
- Tasks with higher priority numbers get picked first
- Location: [priority_queue.h#L70-L95](src/scheduler/priority_queue.h#L70-L95) - `pick_best_index()` method

**2. Aging Mechanism (Anti-Starvation)**
- Problem: A low-priority task might wait forever
- Solution: Every 200ms, we add a boost to waiting tasks
- The longer a task waits, the higher its effective priority becomes
- Location: [priority_queue.h#L16-L17](src/scheduler/priority_queue.h#L16-L17)

```cpp
static constexpr uint64_t AGING_INTERVAL_MS = 200;
static constexpr int AGING_MAX_BOOST = 20;
```

**3. Thread-Safe Operations**
- Multiple workers might try to add/remove tasks simultaneously
- Mutex locks protect the queue: [priority_queue.h#L22-L27](src/scheduler/priority_queue.h#L22-L27)
- Condition variables wake up sleeping workers when tasks arrive

### How Tasks Enter the Queue:

See `enqueue_task()` in [priority_queue.h#L30-L46](src/scheduler/priority_queue.h#L30-L46):

```
User sends HTTP request
       ↓
API Server receives it
       ↓
Creates a task_t
       ↓
Calls queue.enqueue_task(task)
       ↓
Task stored in vector
Condition variable signals workers
       ↓
Event logged for dashboard
```

### How Tasks Leave the Queue:

See `dequeue_task()` in [priority_queue.h#L48-L62](src/scheduler/priority_queue.h#L48-L62):

```
Worker thread asks for task
       ↓
Queue picks best_index (highest priority)
       ↓
Returns task to worker
       ↓
Worker is now RESPONSIBLE for running it
```

---

## 2. WORKER POOL 👷‍♂️👷‍♀️

### What Does Worker Pool Do?
A worker pool is a **team of threads** ready to execute tasks. Instead of creating a new thread for each task (expensive), we have a fixed team that waits for work.

### Files Involved:
- **Header:** [src/worker/worker_pool.h](src/worker/worker_pool.h)

### How It Works:

#### The Pool Structure
See [worker_pool.h#L18-L50](src/worker/worker_pool.h#L18-L50):

```cpp
class WorkerPool {
    TaskPriorityQueue* queue;      // Reference to scheduler
    int min_threads;               // Minimum threads (e.g., 4)
    int max_threads;               // Maximum threads (e.g., 16)
    int desired_threads;           // Target number right now
    int live_threads;              // Actually running threads
    int workers_executing;         // Workers doing a task
    int workers_waiting_on_queue;  // Workers waiting for tasks
};
```

#### Dynamic Scaling (Auto-Scaling)
The pool AUTOMATICALLY adds or removes workers based on load:

```
Queue is FULL → Too much work! → Spawn more workers (up to max)
Queue is EMPTY → Not enough work! → Remove workers (down to min)
```

See [worker_pool.h#L120-L165](src/worker/worker_pool.h#L120-L165) - `manager_loop()`:

```
Every 500ms (MANAGER_INTERVAL_MS):
  if (queue_size > current_live_workers) {
    → Add a worker (spawn_worker())
    → Log "Auto-scale UP"
  }
  if (queue_size == 0 && current_live > min) {
    → Decrease desired_threads
    → Workers exit idle
  }
```

#### Worker Thread Lifecycle

Each worker runs this infinite loop:

```
WORKER STARTS
       ↓
Loop: {
  TRY to get a task from queue
       ↓
  IF task exists:
    Mark as RUNNING
    Execute task.func()
    Record results
    Mark as COMPLETED/FAILED
       ↓
  IF no task & not shutdown:
    Sleep on condition variable
       ↓
  IF shutdown signal received:
    Exit loop and thread ends
}
```

#### Example: How Worker Threads Work

See [worker_pool.h#L175-210](src/worker/worker_pool.h#L175-210) - `worker_entry()`:

```cpp
static void* worker_entry(void* arg) {
    WorkerPool* pool = static_cast<WorkerPool*>(arg);
    pool->worker_loop();
    return nullptr;
}
```

And the actual loop picks up tasks in a loop.

### Key Worker Statistics:

The pool tracks:
- `get_live_workers()` - How many threads are running
- `get_active_workers()` - How many are executing tasks right now
- `get_idle_workers()` - How many are waiting for work

---

## 3. EXECUTION PIPELINE 🚀

### What Does Execution Pipeline Do?
The execution pipeline is the **ACTUAL WORK** - it takes a task, runs the user's code, captures the result, and records what happened.

### Files Involved:
- **Task Definition:** [src/task/task.h](src/task/task.h)
- **Task Implementation:** [src/task/task.cpp](src/task/task.cpp)
- **Watchdog (Timeout Detector):** [src/watchdog/running_tasks_monitor.h](src/watchdog/running_tasks_monitor.h)
- **Metrics (Performance Tracking):** [src/metrics/metrics_engine.h](src/metrics/metrics_engine.h)

### The Execution Flow:

```
┌─────────────────────────────────────────────────────────┐
│                    EXECUTION PIPELINE                   │
└─────────────────────────────────────────────────────────┘

1. DEQUEUE
   Worker gets task from priority queue
        ↓
2. MARK RUNNING
   Task status = TASK_RUNNING
   Start time recorded
   Metrics: tasks_started++
        ↓
3. EXECUTE USER CODE
   Call task.func(task.arg)  ← This is YOUR code running!
        ↓
4. WATCHDOG MONITORS
   Separate monitor thread checks:
   "Is this taking too long?"
   If timeout exceeded:
     → Set timeout flag
     → May kill task if needed
        ↓
5. CAPTURE RESULT
   Save exit status (success/failure)
   Store execution time
   Save any output (in task.result buffer)
        ↓
6. MARK COMPLETED/FAILED
   Update task status
   Record metrics (execution_time, success/failure)
        ↓
7. EMIT EVENT
   WebSocket notification to dashboard
   "Task X completed with status Y"
        ↓
8. CLEANUP
   Free resources if needed
   Worker loop continues (asks for next task)
```

### Detailed Breakdown:

#### Task Status Flow (See [task.h#L8-L12](src/task/task.h#L8-L12)):

```
PENDING  → (enqueued, waiting for worker)
  ↓
RUNNING  → (worker started executing)
  ↓
COMPLETED (task.func() returned successfully)
   OR
FAILED   (task.func() threw exception / was killed)
```

#### How a Task Gets Executed:

In worker_pool.h, the worker loop does:

```cpp
task_t task = queue.dequeue_task();  // Get task from queue

if (task.func == nullptr) {
    // Dummy task (shutdown signal)
    return;
}

// Record metrics
metrics_record_task_start(metrics);

// Actually run the user's code
task.func(task.arg);  // ← USER CODE HERE

// Record metrics
metrics_record_task_end(metrics, 
    successful_flag, 
    timed_out_flag, 
    execution_time_ms);
```

#### Watchdog Thread (Timeout Detection)

The watchdog is a **separate monitor thread** that watches running tasks.

See [src/watchdog/running_tasks_monitor.h](src/watchdog/running_tasks_monitor.h):

```
┌──────────────────────────────────────────┐
│     WATCHDOG MONITOR THREAD              │
│  (Runs independently every 100ms)        │
└──────────────────────────────────────────┘
         ↓
  For EACH running task:
    if (elapsed_time > task.timeout) {
      → Set proactive_timeout_flag
      → Log warning
      → metrics_record_watchdog_proactive()
      → May terminate if allowed
    }
```

This **prevents hung tasks** from blocking the system forever.

#### Metrics Recording (See [metrics_engine.h](src/metrics/metrics_engine.h#L10-L24)):

While executing, we track:

```cpp
typedef struct {
    uint64_t tasks_started;        // Total started
    uint64_t tasks_completed;      // Total succeeded
    uint64_t tasks_failed;         // Total failed
    uint64_t tasks_timed_out;      // Total timed out
    uint64_t watchdog_proactive_timeouts;  // Timeouts caught
    uint64_t queue_enqueued;       // Tasks added
    uint64_t queue_dequeued;       // Tasks removed from queue
    uint64_t total_execution_time_ms;  // Sum of all execution times
    uint64_t throughput_tasks_per_sec; // Tasks/sec
    double avg_execution_time_ms;  // Average time per task
} metrics_t;
```

### Execution Example:

```
User submits: POST /task {type: "sleep", runtimeMs: 3000, priority: 5}
       ↓
API creates task_t with id=10001
       ↓
Enqueued in priority queue
       ↓
Worker #2 dequeues it
       ↓
task.func(task.arg) → sleeps for 3000ms
       ↓
Watchdog every 100ms checks: "Still running, not timed out"
       ↓
After 3000ms: returns success
       ↓
Metrics updated: tasks_completed++
       ↓
Event emitted: "Task 10001 completed"
       ↓
Dashboard gets real-time notification
```

---

## 4. DASHBOARD (Real-time UI) 📊

### What Does Dashboard Do?
The dashboard is a **web interface** that shows you:
- Which tasks are running
- How many workers are busy/idle
- Performance graphs
- Real-time system events
- Task completion history

### Files Involved:
- **Main UI:** [dashboard-ui/src/app/App.tsx](dashboard-ui/src/app/App.tsx)
- **Components:** [dashboard-ui/src/app/components/](dashboard-ui/src/app/components/)
- **Event Stream Server:** [src/event_stream/event_stream.cpp](src/event_stream/event_stream.cpp)
- **Event Stream Header:** [src/event_stream/event_stream.h](src/event_stream/event_stream.h)

### Architecture:

```
┌────────────────────────────────────┐
│      BROWSER (Dashboard UI)        │
│  (React + TypeScript + Vite)       │
│                                    │
│ ┌──────────────────────────────┐  │
│ │ Top Bar (Stats Summary)      │  │
│ ├──────────────────────────────┤  │
│ │ Left Panel │ Task Graphs    │  │
│ │            │ Worker Grid    │  │
│ │ Controls   │ Scheduler Heat │  │
│ │            │ Metrics Charts │  │
│ │            │ Right Panel    │  │
│ └──────────────────────────────┘  │
└────────────────────────────────────┘
          ↑                 ↑
       HTTP API        WebSocket (9001)
       (8080)          (Real-time events)
          ↓                 ↓
┌────────────────────────────────────┐
│    C++ ORCHESTRATOR BACKEND        │
│                                    │
│ ┌──────────────────────────────┐  │
│ │ API Server (Mongoose)        │  │
│ ├──────────────────────────────┤  │
│ │ Priority Queue               │  │
│ │ Worker Pool                  │  │
│ │ Task Execution               │  │
│ │ Metrics Engine               │  │
│ │ Event Stream (WebSocket)     │  │
│ └──────────────────────────────┘  │
└────────────────────────────────────┘
```

### Real-Time Data Flow:

#### 1. HTTP APIs (One-time requests)

See [src/api/api_server.cpp](src/api/api_server.cpp) for endpoints:

```
GET /metrics
    ↓ Returns JSON with current stats
    {
        "tasks_started": 150,
        "tasks_completed": 145,
        "tasks_failed": 2,
        "throughput_per_sec": 5.2,
        "avg_execution_time_ms": 1230
    }

GET /tasks
    ↓ Returns list of recent tasks
    [
        { "taskId": 10001, "status": "completed", ... },
        { "taskId": 10002, "status": "running", ... }
    ]

POST /task
    ↓ Submit new task
    Body: { "taskType": "cpu", "runtimeMs": 5000, "priority": 7 }
    Returns: { "taskId": 10003 }
```

#### 2. WebSocket Event Stream (Real-time push)

See [src/event_stream/event_stream.h](src/event_stream/event_stream.h) and [src/event_stream/event_stream.cpp](src/event_stream/event_stream.cpp):

```
Backend → WebSocket Stream (port 9001)
     ↓
Broadcast events to ALL connected browsers
     ↓
Examples of events:
  - "Task enqueued: id=10001, priority=5"
  - "Worker #2 started task #10001"
  - "Task #10001 completed in 2345ms"
  - "Queue depth now: 12 tasks"
  - "Auto-scaling UP: spawning worker #5"
```

### Dashboard Components (See [dashboard-ui/src/app/components/](dashboard-ui/src/app/components/)):

#### 1. **TopBar** - Summary Statistics
- Total tasks submitted
- Tasks completed/failed
- Current throughput (tasks/sec)
- Average execution time

#### 2. **LeftPanel** - Controls & Info
- Start/Stop scheduler
- Pause/Resume workers
- Scale up/down workers manually
- Real-time event log

#### 3. **TaskGraph** - Visual Task Timeline
```
Shows: Which tasks are running and their progress
Timeline visualization with task boxes
Color coded: Green (running), Gray (queued), Blue (completed), Red (failed)
```

#### 4. **WorkerGrid** - Worker Status Board
```
Worker #1: [IDLE] 0% CPU
Worker #2: [BUSY] Task #10001 (67% complete)
Worker #3: [BUSY] Task #10002 (23% complete)
Worker #4: [IDLE] 0% CPU
Worker #5: [SCALING] (just spawned)
```

#### 5. **SchedulerHeatmap** - Priority Queue Visualization
```
Shows distribution of tasks by priority level
Heatmap grid: Higher heat = more tasks at that priority
Helps see if queue is balanced or skewed
```

#### 6. **MetricsCharts** - Performance Graphs
```
Multiple time-series charts:
- Throughput (tasks/sec) over time
- Queue depth (pending tasks) over time
- Worker utilization (busy vs idle)
- Task completion rate
```

#### 7. **RightPanel** - Detailed Info
- Recent events log
- System alerts
- Performance insights
- Task result history

### Data Update Process:

```
App.tsx (main component):

useEffect(() => {
    // 1. Connect WebSocket to event stream
    wsRef.current = new WebSocket('ws://localhost:9001');
    
    wsRef.current.onmessage = (event) => {
        const data = JSON.parse(event.data);
        // 2. Update state when event arrives
        setTasks([...tasks, newTask]);
        setMetrics(data.metrics);
    };
    
    // 3. Also poll HTTP API periodically for consistency
    fetchInterval = setInterval(() => {
        fetch('/api/metrics')
            .then(r => r.json())
            .then(updateMetrics);
    }, 1000);  // Every 1 second
}, []);
```

### Build and Serve:

See [dashboard-ui](dashboard-ui/) files:

```bash
# In dashboard-ui folder:
npm install        # Install React dependencies
npm run dev        # Start dev server (Vite)
               # Browser opens to http://localhost:5173

# Dashboard connects to backend at localhost:8080 (API) and :9001 (WebSocket)
```

---

## 5. HOW EVERYTHING WORKS TOGETHER 🔄

Here's the complete flow from start to finish:

```
STEP 1: System Startup
        └─→ See main.cpp (lines 8-28)
        └─→ init_logger()
        └─→ event_stream_start(9001)          ← WebSocket server
        └─→ TaskPriorityQueue queue;          ← Scheduler
        └─→ WorkerPool pool(&queue, 4);       ← 4 initial workers
        └─→ api_server_start(8080)            ← REST API server
        └─→ MonitoringThread monitor;         ← Watchdog

STEP 2: User Opens Dashboard
        └─→ Browser → http://localhost:5173
        └─→ React connects to:
            - REST API: http://localhost:8080
            - WebSocket: ws://localhost:9001

STEP 3: User Submits Task
        └─→ Dashboard sends: POST /api/task {taskType, priority, runtimeMs}
        └─→ API server creates task_t with auto-generated ID
        └─→ Calls queue.enqueue_task(task)

STEP 4: Scheduler (Priority Queue) Acts
        └─→ Task stored in priority queue
        └─→ Condition variable wakes up waiting workers

STEP 5: Worker Pool Picks Up Task
        └─→ Idle worker calls queue.dequeue_task()
        └─→ Gets highest-priority task (considering aging)
        └─→ Marks itself as EXECUTING
        └─→ Metrics: tasks_started++

STEP 6: Execution Pipeline Runs
        └─→ Worker calls task.func(task.arg)
        └─→ Watchdog monitor thread watches for timeout
        └─→ Metrics track execution time

STEP 7: Task Completes
        └─→ task.func() returns
        └─→ Status set to COMPLETED/FAILED
        └─→ Metrics: tasks_completed++, total_time_ms += X
        └─→ Event emitted: "Task X completed"

STEP 8: Event Stream Broadcasts
        └─→ event_stream_broadcast(event)
        └─→ All connected WebSocket clients receive event

STEP 9: Dashboard Updates in Real-Time
        └─→ WebSocket message received
        └─→ React state updated
        └─→ UI re-renders
        └─→ User sees task status change from "running" to "completed"

STEP 10: Auto-Scaling
        └─→ Manager thread monitors queue depth every 500ms
        └─→ If queue too big: spawn more workers (up to max)
        └─→ If queue empty: reduce workers (down to min)

STEP 11: Shutdown
        └─→ User presses Ctrl+C
        └─→ main.cpp's signal handler sets g_keep_running = false
        └─→ api_server_stop()
        └─→ event_stream_stop()
        └─→ pool.shutdown() - safely joins all workers
```

---

## 6. KEY CODE ENTRY POINTS 🎯

If you want to understand the code, start with these files in this order:

1. **[main.cpp](main.cpp)** - System initialization and main loop
2. **[src/task/task.h](src/task/task.h)** - Task structure definition
3. **[src/scheduler/priority_queue.h](src/scheduler/priority_queue.h)** - How tasks are queued
4. **[src/worker/worker_pool.h](src/worker/worker_pool.h)** - How workers execute tasks
5. **[src/api/api_server.cpp](src/api/api_server.cpp)** - REST API endpoints
6. **[src/event_stream/event_stream.cpp](src/event_stream/event_stream.cpp)** - WebSocket broadcasting
7. **[dashboard-ui/src/app/App.tsx](dashboard-ui/src/app/App.tsx)** - Dashboard UI logic

---

## 7. QUICK REFERENCE 📌

| Component | Purpose | File | Language |
|-----------|---------|------|----------|
| Scheduler | Decide task order (priority + aging) | `src/scheduler/priority_queue.h` | C++ |
| Worker Pool | Execute tasks in parallel threads | `src/worker/worker_pool.h` | C++ |
| Execution Pipeline | Run user code, capture results | `src/task/task.h`, `src/watchdog/` | C++ |
| Metrics | Track performance stats | `src/metrics/metrics_engine.h` | C++ |
| Watchdog | Detect timeouts | `src/watchdog/running_tasks_monitor.h` | C++ |
| API Server | REST endpoints for task submission | `src/api/api_server.cpp` | C++ |
| Event Stream | WebSocket for real-time updates | `src/event_stream/event_stream.cpp` | C++ |
| Dashboard | Web UI for visualization | `dashboard-ui/src/app/` | React + TypeScript |

---

## 8. COMMON QUESTIONS ❓

**Q: What if a task takes longer than timeout?**
A: The watchdog detects it and sets a flag. The task is marked FAILED, and the worker moves on.

**Q: What if all workers are busy?**
A: The manager thread spawns more workers (up to max_threads limit).

**Q: What if queue is empty?**
A: Workers sleep on condition variable. When new task arrives, they're woken up.

**Q: How does dashboard see real-time updates?**
A: WebSocket connection on port 9001 pushes events. Also, React polls HTTP API every second for consistency.

**Q: Can tasks run out of order?**
A: Yes! If Task A has priority 5 and Task B has priority 10, B runs first even if A arrived earlier. But aging prevents Task A from waiting forever.

---

