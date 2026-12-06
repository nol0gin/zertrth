CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11
BIN = zertrth
LATTICE = tests/lattice_test

all: $(BIN)

$(BIN): src/ztrth.c src/main.c
	$(CC) $(CFLAGS) -Iinclude -o $(BIN) src/ztrth.c src/main.c

$(LATTICE): tests/lattice_test.c src/ztrth.c
	$(CC) $(CFLAGS) -Iinclude -o $(LATTICE) tests/lattice_test.c src/ztrth.c

test: $(BIN) $(LATTICE)
	./$(BIN) selftest
	./$(LATTICE)

clean:
	rm -f $(BIN) $(LATTICE)

.PHONY: all test clean
