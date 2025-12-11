CC=gcc
CFLAGS=-std=c11 -O2 -Wall -Wextra -pthread
LDFLAGS=-pthread

SRC=main.c chef.c bakery.c queue.c
BIN=bakery

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

.PHONY: clean run

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(BIN)
