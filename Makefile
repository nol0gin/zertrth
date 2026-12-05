CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11
BIN = zertrth
LATTICE = tests/lattice_test

all: $(BIN)

$(BIN): src/zertrth.c src/main.c
	$(CC) $(CFLAGS) -Iinclude -o $(BIN) src/zertrth.c src/main.c

$(LATTICE): tests/lattice_test.c src/zertrth.c
	$(CC) $(CFLAGS) -Iinclude -o $(LATTICE) tests/lattice_test.c src/zertrth.c

test: $(BIN) $(LATTICE)
	./$(BIN) selftest
	./$(LATTICE)

clean:
	rm -f $(BIN) $(LATTICE)

.PHONY: all test clean
