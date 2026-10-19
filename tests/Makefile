# Native test suite for the pure layers (src/core, src/gameplay).
#
# Runs on any host with a C compiler; no RIV toolchain required.

CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror
INCLUDES = -I.. -I../src

# Pure UI modules (no <riv.h>); the libriv renderer is cartridge-only and is
# deliberately excluded so the tests stay host-buildable.
UI_PURE_SRC = \
	../src/ui/rg_ui_battle.c \
	../src/ui/rg_ui_class_draft.c \
	../src/ui/rg_ui_fx.c \
	../src/ui/rg_ui_menu.c \
	../src/ui/rg_ui_nav.c \
	../src/ui/rg_ui_race_select.c \
	../src/ui/rg_ui_shop.c \
	../src/ui/rg_ui_text.c

PURE_SRC = $(wildcard ../src/core/*.c) $(wildcard ../src/gameplay/*.c) $(UI_PURE_SRC)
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
