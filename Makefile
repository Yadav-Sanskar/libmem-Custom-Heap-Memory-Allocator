# libmem — Custom Heap Memory Allocator
# ───────────────────────────────────────
# Commands:
#   make        → sirf build karo
#   make test   → build + run karo
#   make clean  → saaf karo

CC     = gcc
CFLAGS = -std=c99 -Wall -Wextra -g -I .

BIN = test_libmem

.PHONY: all test clean

all: $(BIN)

$(BIN): libmem.c test_libmem.c libmem.h
	$(CC) $(CFLAGS) libmem.c test_libmem.c -o $(BIN)

test: $(BIN)
	./$(BIN)

clean:
	rm -f $(BIN)
