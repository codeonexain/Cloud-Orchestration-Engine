cmake_minimum_required(VERSION 3.10)
project(TaskOrchestrator)

set(CMAKE_CXX_STANDARD 17)

# Add cpp-httplib (assume as submodule or system install)
# add_subdirectory(external/cpp-httplib)
# include_directories(external/cpp-httplib)

include_directories(include)

file(GLOB SOURCES
    src/scheduler/*.c
    src/worker/*.c
    src/logging/*.c
    src/metrics/*.c
    src/event_stream/*.c
    src/dashboard/*.c
    src/api/*.cpp
    src/api/*.c
    main.c
)

add_executable(orchestrator ${SOURCES})
# target_link_libraries(orchestrator PRIVATE httplib)
