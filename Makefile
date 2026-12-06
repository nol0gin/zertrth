CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11
BIN = ztrth
ZTWIRE = ztwire
FRAME_TEST = tests/frame_test
LATTICE = tests/lattice_test
BITS_OF = tests/bits_of

all: $(BIN) $(ZTWIRE)

$(BIN): src/ztrth.c src/ztframe.c src/main.c include/ztrth.h include/ztframe.h
	$(CC) $(CFLAGS) -Iinclude -o $(BIN) src/ztrth.c src/ztframe.c src/main.c

$(ZTWIRE): tools/ztwire.c src/ztrth.c src/ztframe.c include/ztrth.h include/ztframe.h
	$(CC) $(CFLAGS) -static -Iinclude -o $(ZTWIRE) tools/ztwire.c src/ztrth.c src/ztframe.c

$(FRAME_TEST): tests/frame_test.c src/ztrth.c src/ztframe.c
	$(CC) $(CFLAGS) -Iinclude -o $(FRAME_TEST) tests/frame_test.c src/ztrth.c src/ztframe.c

$(LATTICE): tests/lattice_test.c src/ztrth.c
	$(CC) $(CFLAGS) -Iinclude -o $(LATTICE) tests/lattice_test.c src/ztrth.c

$(BITS_OF): tests/bits_of.c
	$(CC) $(CFLAGS) -o $(BITS_OF) tests/bits_of.c

test: $(BIN) $(ZTWIRE) $(FRAME_TEST) $(LATTICE) $(BITS_OF)
	./$(BIN) selftest
	./$(LATTICE)
	./$(FRAME_TEST)
	./tests/ztwire_roundtrip.sh ./$(ZTWIRE)
	./tests/ztwire_conformance.sh ./$(ZTWIRE)

clean:
	rm -f $(BIN) $(ZTWIRE) $(FRAME_TEST) $(LATTICE) $(BITS_OF)

.PHONY: all test clean
