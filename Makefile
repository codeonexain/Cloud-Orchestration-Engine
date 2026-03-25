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

.PHONY: all clean
