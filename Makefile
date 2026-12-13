# Toolchain
CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -g -O2 -pipe

# Project
TARGET  = dnd
SRC     = main.c

# Parallelism
# Ask the OS for the number of logical cores, then run that many compile
# jobs at once. An explicit `make -jN` on the command line still wins.
JOBS    := $(shell nproc)
MAKEFLAGS += -j$(JOBS)

# Build
$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

# Convenience
run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: run clean