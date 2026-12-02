CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11
BIN = zertrth

all: $(BIN)

$(BIN): src/zertrth.c src/main.c
	$(CC) $(CFLAGS) -Iinclude -o $(BIN) src/zertrth.c src/main.c

test: $(BIN)
	./$(BIN) selftest

clean:
	rm -f $(BIN)

.PHONY: all test clean
