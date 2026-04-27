.DEFAULT_GOAL := all

TEST_CPP_TARGET = test_functionality
TEST_CPP_SRC = \
	tests/test_functionality.cpp \
	src/task.cpp \
	src/scheduler/priority_queue.cpp \
	src/metrics/metrics_engine.cpp \
	src/logging/logger.cpp \
	src/watchdog/running_tasks_monitor.cpp

test-cpp: $(TEST_CPP_TARGET)

$(TEST_CPP_TARGET): $(TEST_CPP_SRC)
	$(CXX) $(CXXFLAGS) -o $@ $(TEST_CPP_SRC)

run-test-cpp: test-cpp
	./$(TEST_CPP_TARGET)
CXX = g++
CXXFLAGS = -Iinclude -Iexternal -pthread -std=c++17 -Wall -Wextra -O2
LDFLAGS = -lws2_32

# Add Mongoose source for WebSocket server
SRC_CPP = \
	main.cpp \
	src/task.cpp \
	src/scheduler/priority_queue.cpp \
	src/logging/logger.cpp \
	src/event_stream/event_stream.cpp \
	src/metrics/metrics_engine.cpp \
	src/watchdog/running_tasks_monitor.cpp \
	external/mongoose.c

OBJ = $(SRC_CPP:.cpp=.o)
TARGET = orchestrator

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)

.PHONY: all clean
