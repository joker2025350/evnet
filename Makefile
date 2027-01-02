CC ?= gcc
AR ?= ar
CFLAGS ?= -O2 -g
CPPFLAGS := -Iinclude
BASE_CFLAGS := -std=c11 -Wall -Wextra
STRICT_CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Wcast-qual -Wundef -Wvla -Wformat=2 \
	-Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wsign-conversion -Wconversion
BUILD_DIR ?= build

LIB_SRCS := \
	src/network/io/net_io.c \
	src/network/io/echo_protocol.c

LIB_OBJS := $(patsubst src/%.c,$(BUILD_DIR)/obj/%.o,$(LIB_SRCS))
LIB := $(BUILD_DIR)/libevnet.a

EXAMPLE_BINS := \
	$(BUILD_DIR)/examples/network_io_echo

.PHONY: all strict clean

all: $(LIB) $(EXAMPLE_BINS)

strict:
	$(MAKE) BUILD_DIR=build/strict BASE_CFLAGS="$(STRICT_CFLAGS)"

$(BUILD_DIR)/obj/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(BASE_CFLAGS) $(CFLAGS) -c $< -o $@

$(LIB): $(LIB_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD_DIR)/examples/%: examples/%.c $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(BASE_CFLAGS) $(CFLAGS) $< $(LIB) -o $@

clean:
	rm -rf build
