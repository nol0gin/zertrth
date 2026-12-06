CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11
BIN = ztrth
ZTWIRE = ztwire
LATTICE = tests/lattice_test

all: $(BIN) $(ZTWIRE)

$(BIN): src/ztrth.c src/main.c
	$(CC) $(CFLAGS) -Iinclude -o $(BIN) src/ztrth.c src/main.c

$(ZTWIRE): tools/ztwire.c
	$(CC) $(CFLAGS) -static -o $(ZTWIRE) tools/ztwire.c

$(LATTICE): tests/lattice_test.c src/ztrth.c
	$(CC) $(CFLAGS) -Iinclude -o $(LATTICE) tests/lattice_test.c src/ztrth.c

test: $(BIN) $(ZTWIRE) $(LATTICE)
	./$(BIN) selftest
	./$(LATTICE)
	./tests/ztwire_roundtrip.sh ./$(ZTWIRE)

clean:
	rm -f $(BIN) $(ZTWIRE) $(LATTICE)

.PHONY: all test clean
