# Native test suite for the pure layers (src/core, src/gameplay).
#
# Runs on any host with a C compiler; no RIV toolchain required.

CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror
INCLUDES = -I.. -I../src

PURE_SRC = $(wildcard ../src/core/*.c) $(wildcard ../src/gameplay/*.c)
TEST_SRC = $(wildcard *.c)
TEST_BINS = $(patsubst %.c,%,$(TEST_SRC))

.PHONY: all test clean

all: test

test: $(TEST_BINS)
	@fail=0; \
	for t in $(TEST_BINS); do \
		echo "== $$t"; \
		./$$t || fail=1; \
	done; \
	if [ $$fail -ne 0 ]; then echo "TESTS FAILED"; exit 1; fi; \
	echo "ALL TESTS PASSED"

$(TEST_BINS): %: %.c $(PURE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@

clean:
	rm -f $(TEST_BINS)
