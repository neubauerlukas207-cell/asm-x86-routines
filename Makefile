# Makefile - Linux x86-64, potřebuje nasm a gcc (nebo clang).
#
#   make                 knihovna build/libasmx.a
#   make test            testy proti referenci v C
#   make bench           benchmark asm vs. C vs. glibc (Markdown tabulka)
#   make SANITIZE=1 test AddressSanitizer + UBSan pro C část
#   make WERROR=1 ...    varování (C i NASM) jako chyby

CC      ?= cc
NASM    ?= nasm
BUILD   ?= build
CFLAGS  ?= -O2 -g

WARN := -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes
NASMFLAGS := -f elf64 -g -F dwarf -w+all -Isrc/
ifeq ($(WERROR),1)
WARN += -Werror
NASMFLAGS += -w+error
endif
ifeq ($(SANITIZE),1)
SAN := -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

# Referenční C nesmí překladač nahradit voláním memcpy/memset z libc.
NO_LIBC_IDIOMS := -fno-builtin
ifeq ($(findstring clang,$(shell $(CC) --version 2>/dev/null)),)
NO_LIBC_IDIOMS += -fno-tree-loop-distribute-patterns
endif

ALL_CFLAGS = $(WARN) $(CFLAGS) $(SAN) -Iinclude -Iref -MMD -MP

ASM_OBJ  := $(patsubst %.asm,$(BUILD)/%.o,$(wildcard src/*.asm))
REF_OBJ  := $(BUILD)/ref/ref.o
TEST_OBJ := $(patsubst %.c,$(BUILD)/%.o,$(wildcard tests/*.c)) $(BUILD)/tests/abi.o

.PHONY: all test bench format format-check clean

all: $(BUILD)/libasmx.a

$(BUILD)/libasmx.a: $(ASM_OBJ)
	$(AR) rcs $@ $^

$(BUILD)/%.o: %.asm src/macros.inc
	@mkdir -p $(@D)
	$(NASM) $(NASMFLAGS) -o $@ $<

$(REF_OBJ): ref/ref.c
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) $(NO_LIBC_IDIOMS) -c -o $@ $<

$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -c -o $@ $<

$(BUILD)/test_runner: $(TEST_OBJ) $(REF_OBJ) $(BUILD)/libasmx.a
	$(CC) $(SAN) $(LDFLAGS) -o $@ $^

test: $(BUILD)/test_runner
	./$(BUILD)/test_runner

# Benchmark vždy s optimalizací a bez sanitizerů.
$(BUILD)/bench/bench.o: bench/bench.c
	@mkdir -p $(@D)
	$(CC) $(WARN) -O2 -fno-builtin -Iinclude -Iref -c -o $@ $<

$(BUILD)/bench_runner: $(BUILD)/bench/bench.o $(REF_OBJ) $(BUILD)/libasmx.a
	$(CC) $(LDFLAGS) -o $@ $^

bench: $(BUILD)/bench_runner
	./$(BUILD)/bench_runner

FORMAT_FILES := $(wildcard include/*.h ref/*.[ch] tests/*.[ch] bench/*.c)

format:
	clang-format -i $(FORMAT_FILES)

format-check:
	clang-format --dry-run --Werror $(FORMAT_FILES)

clean:
	rm -rf $(BUILD)

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)
