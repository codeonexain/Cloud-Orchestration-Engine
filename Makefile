.DEFAULT_GOAL := all

TEST_CPP_TARGET = test_functionality
TEST_CPP_SRC = \
	tests/test_functionality.cpp \
	src/task/task.cpp \
	src/scheduler/priority_queue.cpp \
	src/metrics/metrics_engine.cpp \
	src/logging/logger.cpp \
	src/watchdog/running_tasks_monitor.cpp \
	src/event_stream/event_stream.cpp \
	external/mongoose.c

test-cpp: $(TEST_CPP_TARGET)

$(TEST_CPP_TARGET): $(TEST_CPP_SRC)
	$(CXX) $(CXXFLAGS) -o $@ $(TEST_CPP_SRC) $(LDFLAGS)

run-test-cpp: test-cpp
	./$(TEST_CPP_TARGET)
CXX = g++
CXXFLAGS = -Isrc -Iexternal -pthread -std=c++17 -Wall -Wextra -O2
ifeq ($(OS),Windows_NT)
LDFLAGS = -lws2_32
else
LDFLAGS =
endif

# Add Mongoose source for WebSocket server
SRC_CPP = \
	main.cpp \
	src/task/task.cpp \
	src/scheduler/priority_queue.cpp \
	src/logging/logger.cpp \
	src/event_stream/event_stream.cpp \
	src/metrics/metrics_engine.cpp \
	src/api/api_server.cpp \
	src/watchdog/running_tasks_monitor.cpp \
	external/mongoose.c

OBJ_CPP = $(patsubst %.cpp,%.o,$(filter %.cpp,$(SRC_CPP)))
C_SRC = $(filter %.c,$(SRC_CPP))
TARGET = orchestrator

all: $(TARGET)

$(TARGET): $(OBJ_CPP)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ_CPP) $(C_SRC) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ_CPP) $(TEST_CPP_TARGET) $(TARGET)

test: run-test-cpp

.PHONY: all clean test test-cpp run-test-cpp
