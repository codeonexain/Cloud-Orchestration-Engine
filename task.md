# Task System Implementation Documentation

## Overview
This module defines and implements a fundamental unit of work for a task scheduling or orchestration system. It provides a lightweight `task_t` struct, status management, and helper functions for safe initialization and status transitions.

---

## 1. Data Structures

### `task_status_t` (enum)
Represents the state of a task:
- `TASK_PENDING`: Task is created but not yet running.
- `TASK_RUNNING`: Task is currently executing.
- `TASK_COMPLETED`: Task finished successfully.
- `TASK_FAILED`: Task finished with an error.

### `task_func_t` (function pointer)
A pointer to a function that takes a `void*` argument and returns nothing. This allows passing any function as the task's work, with a user-defined argument.

### `task_t` (struct)
The core task structure. Fields:
- `uint64_t id`: Unique identifier for the task.
- `int priority`: Priority value for scheduling.
- `uint64_t timeout`: Timeout in milliseconds.
- `task_func_t func`: Function pointer to the task's work.
- `void *arg`: Argument to pass to the function.
- `task_status_t status`: Current status of the task.
- `uint64_t start_time`: Timestamp when the task started (user-managed).
- `uint64_t end_time`: Timestamp when the task ended (user-managed).
- `char result[TASK_RESULT_BUFFER_SIZE]`: Buffer for storing result or output (size 256 bytes).

---

## 2. Functions

### `void create_task(task_t *task, uint64_t id, int priority, uint64_t timeout, task_func_t func, void *arg);`
Initializes a `task_t` struct with the provided parameters. Sets status to `TASK_PENDING`, zeroes timing fields and result buffer. Ensures all fields are initialized safely.

### `void set_task_status(task_t *task, task_status_t status);`
Updates the status field of a task. Used to transition between PENDING, RUNNING, COMPLETED, and FAILED states.

---

## 3. Design Decisions
- **Timestamps**: Uses `uint64_t` for `start_time`, `end_time`, and `timeout` for portability and large range.
- **Status**: Uses a strongly-typed enum for clarity and type safety.
- **Function Pointer**: Allows flexible task logic with a single argument.
- **Result Buffer**: Fixed-size buffer avoids dynamic allocation.
- **C/C++ Compatibility**: `extern "C"` ensures functions can be used from both C and C++.

---

## 4. Usage Example
```c
void my_task(void *arg) {
    // ... task logic ...
}

int main() {
    task_t t;
    create_task(&t, 1, 10, 5000, my_task, NULL);
    set_task_status(&t, TASK_RUNNING);
    // ...
    set_task_status(&t, TASK_COMPLETED);
}
```

---

## 5. Testing
A test in `main.cpp` verifies:
- All fields are initialized correctly
- Status transitions work as expected
- No memory errors or uninitialized fields

---

## 6. Extensibility
- Timing fields are user-managed; can be set by a scheduler or worker.
- Result buffer can be used for status messages, output, or error info.
- The struct is lightweight and safe for stack allocation or arrays.

---

## 7. Safety Notes
- Always initialize with `create_task` to avoid uninitialized fields.
- Only use valid function pointers and arguments.
- Status transitions are explicit and type-safe.

---

## 8. File Locations
- Definition: `include/task.h`
- Implementation: `src/task.cpp`
- Example/Test: `main.cpp`
