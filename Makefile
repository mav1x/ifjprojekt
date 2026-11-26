# Projekt: Implementace prekladace imperativniho jazyka IFJ26
# Autor: Ondrej Lukes (xlogin00)

CC      = gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -pedantic -O2
LDFLAGS ?=
LDLIBS  ?= -lm

TARGET  := ifj26
SRC_DIR := src
OBJ_DIR := obj
UNIT_DIR := tests/unit

SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))
UNIT_SRCS := $(wildcard $(UNIT_DIR)/*.c)
UNIT_BINS := $(patsubst $(UNIT_DIR)/%.c,$(OBJ_DIR)/tests/%,$(UNIT_SRCS))

IC26INT ?= ic26int

.PHONY: all build test test-unit test-code clean

all: build

build: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

$(OBJ_DIR):
	mkdir -p $@

# Test test_<modul> se linkuje jen s <modul>.o a moduly z TEST_DEPS_<modul>
TEST_DEPS_emit :=
TEST_DEPS_builtins :=
TEST_DEPS_gen_builtins := emit builtins

.SECONDEXPANSION:
$(OBJ_DIR)/tests/test_%: $(UNIT_DIR)/test_%.c $(OBJ_DIR)/%.o \
    $$(addprefix $(OBJ_DIR)/,$$(addsuffix .o,$$(TEST_DEPS_$$*)))
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(SRC_DIR) $(LDFLAGS) -o $@ $^ $(LDLIBS)

test-unit: $(UNIT_BINS)
	@status=0; for t in $(UNIT_BINS); do \
	  echo "== $$t"; ./$$t || status=1; \
	done; exit $$status

# Rucne psane testy a programy vygenerovane testem vestavenych funkci
test-code: $(OBJ_DIR)/tests/test_gen_builtins
	@IC26INT="$(IC26INT)" sh tests/run_code_tests.sh tests/code
	@mkdir -p $(OBJ_DIR)/code/builtins
	@./$< --emit-dir $(OBJ_DIR)/code/builtins
	@IC26INT="$(IC26INT)" sh tests/run_code_tests.sh $(OBJ_DIR)/code/builtins

test: test-unit test-code

clean:
	rm -rf $(OBJ_DIR) $(TARGET)

-include $(OBJS:.o=.d)
