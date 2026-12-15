# Makefile for the Krypton library
#
# Targets:
#   all     build libkrypton.a
#   test    build the krypton_test harness
#   check   build and run the unit checks
#   example build the example host
#   clean   remove the build products
#
# The archive is libkrypton.a (-lkrypton) and the public API prefix is
# krypton_; the internal implementation uses kr55_. See README.md.

CC      ?= cc
AR      ?= ar
RANLIB  ?= ranlib
OPT     ?= -Os
HOT_OPT ?= -O2
# Soft-knee output limiter. Remove this definition to build the plain hard
# clamp instead.

CSTD     := -std=c99
WARN     := -Wall -Wextra -Werror
INCLUDES := -Iinclude -Isrc
CFLAGS   ?=

# Size first: keep the per-sample audio path (-O2 via HOT_SRCS below) fast and
# build the rest of the library for size. Function/data sections are
# deliberately not used: they shrink the linked application but inflate the
# archive itself, which is the artefact measured here.

# The library must not use floating point anywhere. Ask the compiler to prove
# it where the warnings are available.
FLOAT_WARN := $(shell $(CC) -Wfloat-conversion -Wdouble-promotion -Werror \
	-E -x c /dev/null >/dev/null 2>&1 && echo "-Wfloat-conversion -Wdouble-promotion")

# The library is plain C with no exceptions or backtraces. Drop the unwind
# tables unless the compiler does not know the flags.
NO_UNWIND := $(shell $(CC) -fno-asynchronous-unwind-tables -fno-unwind-tables \
	-Werror -E -x c /dev/null >/dev/null 2>&1 && \
	echo "-fno-asynchronous-unwind-tables -fno-unwind-tables")

# Optional features are selected here. The soft-knee output limiter and the
# send reverb are both on by default. Remove KRYPTON_OUTPUT_LIMITER to build
# the plain hard clamp; remove KRYPTON_FX_REVERB to build the plain dry
# library (the reverb control API stays available but never renders).
# KRYPTON_RENDER_RING1_BUS and KRYPTON_RENDER_LTI can be used to reduce CPU
# usage on really limited systems like the FM-1's AC791N SoC by pre-computing
# some expensive DSP operations. KRYPTON_OPEN_HAT_PRIORITY works in the same
# direction: a same-frame open/closed hat pair renders the open hat only, so
# intro and fill figures that decode both hats spend one voice instead of
# two. It is off by default (the default keeps the hardware's both-hats
# accent).
FEATURE_DEFS     := -DKRYPTON_OUTPUT_LIMITER -DKRYPTON_FX_REVERB
BASE_CFLAGS      := $(CSTD) $(WARN) $(OPT) $(FLOAT_WARN) $(NO_UNWIND) $(INCLUDES) $(FEATURE_DEFS) $(CFLAGS) -MMD -MP
BASE_TEST_CFLAGS := $(CSTD) $(WARN) $(OPT) $(NO_UNWIND) $(INCLUDES) $(FEATURE_DEFS) $(CFLAGS) -MMD -MP

LIB_CFLAGS  := $(BASE_CFLAGS)
TEST_CFLAGS := $(BASE_TEST_CFLAGS)

BUILD := build

LIB_SRCS  := $(wildcard src/*.c)
TEST_SRCS := $(wildcard test/*.c)
LIB_OBJS  := $(patsubst src/%.c,$(BUILD)/src/%.o,$(LIB_SRCS))
TEST_OBJS := $(patsubst test/%.c,$(BUILD)/test/%.o,$(TEST_SRCS))

# Per-sample audio path: build these at -O2 regardless of the size-first
# default. kr55.c and kr55_voice.c are here too: the render loop and the
# per-voice dispatch run per sample, and the benchmark puts the -Os build of
# just those two about 1.5 % behind.
HOT_SRCS := src/kr55.c src/kr55_voice.c src/kr55_dsp.c src/kr55_buses.c \
            src/kr55_engines.c src/kr55_mixer.c src/kr55_fx.c
HOT_OBJS := $(patsubst src/%.c,$(BUILD)/src/%.o,$(HOT_SRCS))

$(HOT_OBJS): EXTRA_OPT := $(HOT_OPT)

LIB  := libkrypton.a
TEST := krypton_test
EXAMPLE := play_rhythm

# The reverb check only runs when the feature is compiled in.
ifneq ($(findstring -DKRYPTON_FX_REVERB,$(FEATURE_DEFS)),)
REVERB_CHECK := ./$(TEST) --reverb
endif

# The open-hat priority check only runs when the arbitration is compiled in.
ifneq ($(findstring -DKRYPTON_OPEN_HAT_PRIORITY,$(FEATURE_DEFS) $(CFLAGS)),)
HAT_PRIORITY_CHECK := ./$(TEST) --hats-priority
endif

.PHONY: all test example check clean

all: $(LIB)

test: $(TEST)

example: $(EXAMPLE)

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^
	$(RANLIB) $@

$(TEST): $(TEST_OBJS) $(LIB)
	$(CC) $(TEST_CFLAGS) -o $@ $(TEST_OBJS) -L. -lkrypton -lm

# The example host includes only include/krypton.h, which proves the public
# header is self-contained. The archive must be built first.
$(EXAMPLE): examples/play_rhythm.c $(LIB)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(OPT) $(NO_UNWIND) $(FLOAT_WARN) -Iinclude \
		-o $@ examples/play_rhythm.c -L. -lkrypton -lm

$(BUILD)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(LIB_CFLAGS) $(EXTRA_OPT) -c -o $@ $<

$(BUILD)/test/%.o: test/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TEST_CFLAGS) -c -o $@ $<

check: $(TEST) $(EXAMPLE)
	@mkdir -p $(BUILD)
	./$(TEST) --init
	./$(TEST) --sine
	./$(TEST) --gain
	./$(TEST) --ring
	./$(TEST) --cowbell-src
	./$(TEST) --noise
	./$(TEST) --shaper
	./$(TEST) --env
	./$(TEST) --voices
	./$(TEST) --gate
	./$(TEST) --body
	./$(TEST) --instruments $(BUILD)
	./$(TEST) --hats
	./$(TEST) --simultaneous
	$(HAT_PRIORITY_CHECK)
	./$(TEST) --mixer
	$(REVERB_CHECK)
	./$(TEST) --silence $(BUILD)/silence.wav
	./$(TEST) --rhythm $(BUILD)/rumba.wav
	./$(TEST) --intro-fill $(BUILD)/rumba-intro-fill.wav
	./$(TEST) --panel
	./$(TEST) --sync
	./$(TEST) --rhythms
	./$(TEST) --api
	./$(EXAMPLE) 4 b 120 2 $(BUILD)/play_rhythm.wav

clean:
	rm -rf $(BUILD) $(LIB) $(TEST) $(EXAMPLE)

-include $(LIB_OBJS:.o=.d) $(TEST_OBJS:.o=.d)
