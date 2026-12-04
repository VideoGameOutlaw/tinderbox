# Tinderbox build. `make` builds build/tinderbox; `make test` runs the suites.
CC ?= cc
BUILD ?= build
CFLAGS ?= -O2 -g
TB_CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -ffp-contract=off $(CFLAGS)
SRCS = $(wildcard src/*.c)
OBJS = $(SRCS:src/%.c=$(BUILD)/%.o)
HDRS = $(wildcard src/*.h)

all: $(BUILD)/tinderbox

$(BUILD)/tinderbox: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

$(BUILD)/%.o: src/%.c $(HDRS) | $(BUILD)
	$(CC) $(TB_CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $@

test: $(BUILD)/tinderbox
	python3 tests/difftest.py --shell $(BUILD)/tinderbox

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
