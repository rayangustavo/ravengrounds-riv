# RAVENGROUNDS - RIV cartridge build
#
# Follows the RIV demo conventions (see rives-io/riv, demos/tutorial-snake).
# Building a cartridge requires the RIV SDK toolchain (Linux, or Docker).

NAME = ravengrounds

SRC_DIR = src
SOURCES = $(wildcard $(SRC_DIR)/core/*.c) \
          $(wildcard $(SRC_DIR)/gameplay/*.c) \
          $(wildcard $(SRC_DIR)/ui/*.c) \
          $(wildcard $(SRC_DIR)/riv/*.c)

# Files packed into the cartridge alongside the binary.
DATA_FILES = info.json $(wildcard assets/data/*) $(wildcard assets/art/*)

# Native RIV emulator, used to play / record / replay a built cartridge.
RIVEMU = rivemu

# Commands used to compile inside the SDK environment. When running natively
# from a RIV OS shell (riv-run present) they are used directly.
RIVEMU_EXEC = rivemu -quiet -no-window -sdk -workspace -exec
ifneq (,$(wildcard /usr/sbin/riv-run))
	RIVEMU_EXEC =
endif

CFLAGS = $(shell $(RIVEMU_EXEC) riv-opt-flags -Ospeed)

# Pinned libriv header, used only for host-side syntax/lint checks.
RIV_H_COMMIT = e1694e9cea3caaa771ecdc52a32e02f91a04ece0
RIV_INCLUDE ?= .riv/libriv

ELF = $(NAME).elf
CART = $(NAME).sqfs

# Development-only autopilot build (see `make devbuild`). It is deliberately a
# *separate* cartridge: overriding CFLAGS on a normal build once shipped a cart
# that played itself from the moment the dashboard hit play, because
# -DRG_UI_AUTOPLAY fabricates a key press every few frames.
DEV_NAME = $(NAME)-dev
DEV_ELF = $(DEV_NAME).elf
DEV_CART = $(DEV_NAME).sqfs
AUTOPLAY_CFLAGS = -DRG_UI_AUTOPLAY

.PHONY: all build devbuild run record replay test format lint text-fit fetch-riv-header dashboard clean

all: build

build: $(CART)

$(ELF): $(SOURCES)
	$(RIVEMU_EXEC) "gcc $(SOURCES) -I$(SRC_DIR) -o $@ $(CFLAGS) && riv-strip $@"

# `riv-run` launches the first executable file at the cartridge root as its
# entry point, and `riv-mksqfs` preserves host permissions. Only the binary may
# be executable: a data file carrying the exec bit (e.g. one copied from a
# Windows mount) would be executed as a shell script instead, and the cartridge
# would exit with status 127 before reaching the menu.
#
# Data files must also be *readable* by every user: the cartridge runs under an
# unprivileged sandbox user, so a mode-restricted file (e.g. 0600, which a host
# `umask 077` produces) stays unreadable inside the image and the game silently
# loads an empty database. Normalise both bits before packing.
$(CART): $(ELF) $(DATA_FILES)
	chmod a-x $(DATA_FILES)
	chmod a+rX $(DATA_FILES)
	$(RIVEMU_EXEC) "riv-mksqfs $(DATA_FILES) $< $@"

# Autopiloted cartridge for unattended screenshots: it walks the screen flow on
# its own, so it must never be the file a player or the dashboard picks up.
#     make devbuild
#     rivemu -no-window -cartridge=ravengrounds-dev.sqfs \
#            -stop-frame=N -save-screenshot=shot.png
$(DEV_ELF): $(SOURCES)
	$(RIVEMU_EXEC) "gcc $(SOURCES) -I$(SRC_DIR) -o $@ $(CFLAGS) $(AUTOPLAY_CFLAGS) && riv-strip $@"

$(DEV_CART): $(DEV_ELF) $(DATA_FILES)
	chmod a-x $(DATA_FILES)
	chmod a+rX $(DATA_FILES)
	$(RIVEMU_EXEC) "riv-mksqfs $(DATA_FILES) $< $@"

devbuild: $(DEV_CART)

run: $(CART)
	$(RIVEMU) -cartridge=$<

record: $(CART)
	$(RIVEMU) -cartridge=$< -record=$(NAME).rivlog -save-outcard=$(NAME).outcard

replay: $(CART)
	$(RIVEMU) -cartridge=$< -replay=$(NAME).rivlog

# Local balance dashboard: edits the data CSVs, rebuilds and runs headless seed
# simulations. Development tool only — it lives outside SRC_DIR/DATA_FILES, so
# it can never be packed into the cartridge.
dashboard:
	python3 tools/dashboard/server.py

# Pure layers are tested natively on the host (no RIV toolchain required).
test:
	$(MAKE) -C tests test

format:
	clang-format -i $(SOURCES) \
		$(wildcard $(SRC_DIR)/core/*.h) \
		$(wildcard $(SRC_DIR)/gameplay/*.h) \
		$(wildcard $(SRC_DIR)/ui/*.h) \
		$(wildcard $(SRC_DIR)/riv/*.h)

# Host-side syntax check of the cartridge sources against the pinned libriv.
lint: fetch-riv-header
	gcc -std=c99 -Wall -Wextra -fsyntax-only -I$(SRC_DIR) -I$(RIV_INCLUDE) $(SOURCES)

# Host-side audit of every drawn UI string against the 240px text budget. The
# cartridge's own fonts advance 5px/7px per character (libriv's built-ins do 4/6),
# so a label that used to fit can run off the screen edge; see tools/text_fit.py.
text-fit:
	python3 tools/text_fit.py --all

fetch-riv-header:
	mkdir -p $(RIV_INCLUDE)
	curl -fsSL -o $(RIV_INCLUDE)/riv.h \
		https://raw.githubusercontent.com/rives-io/riv/$(RIV_H_COMMIT)/libriv/riv.h

clean:
	rm -f $(ELF) $(CART) $(DEV_ELF) $(DEV_CART) *.rivlog *.outcard
	$(MAKE) -C tests clean
