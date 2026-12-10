# MRAJG.mp3 -- top-level build. `make help` lists targets.
CC      ?= gcc
NASM    ?= nasm
CARGO   ?= cargo
BUILD   := build
ARCH    := $(shell uname -m)

CSTD    := -std=c11 -pedantic
WARN    := -Wall -Wextra -Werror -Wconversion -Wshadow -Wstrict-prototypes -Wmissing-prototypes
CFLAGS  ?= -O2 -g
override CFLAGS += $(CSTD) $(WARN) -Icore/include -Istore/include

CORE_SRC := $(wildcard core/src/*.c)

ifeq ($(ARCH),x86_64)
HAVE_ASM := 1
else
HAVE_ASM := 0
endif

ifeq ($(HAVE_ASM),1)
ASM_OBJ  := $(BUILD)/kernels_asm.o
ASM_DEFS := -DMRAJG_USE_ASM
else
ASM_OBJ  :=
ASM_DEFS :=
endif

CORE_OBJ := $(patsubst core/src/%.c,$(BUILD)/core_%.o,$(CORE_SRC))
LIBCORE  := $(BUILD)/libmrajg_core.a
TESTS    := $(patsubst tests/c/test_%.c,$(BUILD)/test_%,$(wildcard tests/c/test_*.c))

.PHONY: all help test test-c test-san test-rust test-lean lint clean sim dist
all: $(LIBCORE)

help:
	@echo "all        build libmrajg_core.a (C core + ASM kernels when on x86-64)"
	@echo "test       run C, ASM-differential, Rust and (if available) Lean checks"
	@echo "test-c     C unit/property/integration tests"
	@echo "test-san   same, under AddressSanitizer + UBSan"
	@echo "test-rust  cargo test for the store, FFI and tool crates"
	@echo "test-lean  type-check all Lean 4 proofs and cross-check the traces"
	@echo "sim        build the terminal simulator (build/mrajg_sim)"
	@echo "clean      remove build outputs"

$(BUILD):
	mkdir -p $@

$(BUILD)/kernels_asm.o: asm/x86_64/kernels.asm | $(BUILD)
	$(NASM) -f elf64 -Werror $< -o $@

$(BUILD)/core_%.o: core/src/%.c | $(BUILD)
	$(CC) $(CFLAGS) $(ASM_DEFS) -c $< -o $@

$(LIBCORE): $(CORE_OBJ) $(ASM_OBJ)
	ar rcs $@ $^

$(BUILD)/test_%: tests/c/test_%.c $(LIBCORE) tests/c/mrajg_test.h
	$(CC) $(CFLAGS) $(ASM_DEFS) -Itests/c $< $(LIBCORE) -lpthread -o $@

test-c: $(TESTS)
	@set -e; for t in $(TESTS); do echo "== $$t"; $$t; done

test-san:
	$(MAKE) clean-c
	$(MAKE) CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all" test-c
	$(MAKE) clean-c

clean-c:
	rm -f $(BUILD)/*.o $(BUILD)/*.a $(BUILD)/test_*

test-rust:
	$(CARGO) test --workspace

test-lean:
	scripts/check_lean.sh

test: test-c test-rust test-lean

clean:
	rm -rf $(BUILD) target lean/.lake
