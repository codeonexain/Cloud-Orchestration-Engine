CC=gcc
CFLAGS=-Iinclude -pthread -Wall -Wextra -O2
SRC=$(shell find src -name '*.c')
OBJ=$(SRC:.c=.o)
TARGET=orchestrator

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

clean:
	rm -f $(OBJ) $(TARGET)

# Test for task_t implementation
TEST_TARGET=test_task
TEST_SRC=test_task.c src/task.c

test: $(TEST_TARGET)

$(TEST_TARGET): $(TEST_SRC)
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC)

run-test: test
	./$(TEST_TARGET)

.PHONY: all clean
CXX = g++
CXXFLAGS = -Iinclude -pthread -std=c++17 -Wall -Wextra -O2
SRC_CPP = \
	main.cpp \
	src/task.cpp \
	src/scheduler/priority_queue.cpp \
	src/logging/logger.cpp \
	src/metrics/metrics_engine.cpp

OBJ = $(SRC_CPP:.cpp=.o)
TARGET = orchestrator

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)

.PHONY: all clean
