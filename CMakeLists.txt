cmake_minimum_required(VERSION 3.16)
project(TaskOrchestrator LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(orchestrator
    main.cpp
    src/task.cpp
    src/scheduler/priority_queue.cpp
    src/logging/logger.cpp
    src/event_stream/event_stream.cpp
    src/metrics/metrics_engine.cpp
    src/watchdog/running_tasks_monitor.cpp
    src/api/api_server.cpp
    external/mongoose.c
)

target_include_directories(orchestrator PRIVATE include external)

if (WIN32)
    target_link_libraries(orchestrator PRIVATE ws2_32)
endif()
