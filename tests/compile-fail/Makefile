# Negative-compile verification harness for KokoOS safety invariants.
# Strict cases (NULL identifiers, duplicate anchors, sleep overflow) run via 'make check-strict'.

ROOT        := $(abspath ../..)
CC          ?= gcc
CFLAGS      ?= -std=c2x -O2 -Wall -Wextra -Werror
CFG_DIR     := $(ROOT)/build/host/gcc/debug/config_include
KERN_FLAGS  := $(CFLAGS) -I$(CFG_DIR) -I$(ROOT)/kernel/include
OS_FLAGS    := $(KERN_FLAGS) -I$(ROOT)/os/include -I$(ROOT)/lib/libc/include

# Cases active immediately (config/link/boundary); P6 cases run via 'make check-strict'
IMMEDIATE_CASES := bad_config_counter_bits.c
P6_CASES        := bad_app_null.c bad_init_null.c bad_sleep_const_overflow.c

.PHONY: all check clean

all: check

ensure-config:
	@if [ ! -f "$(CFG_DIR)/config.h" ]; then \
		$(MAKE) --no-print-directory -C "$(ROOT)" BUILD=debug TARGET=host "$(CFG_DIR)/config.h"; \
	fi

check: ensure-config
	@for f in $(IMMEDIATE_CASES); do \
		if $(CC) $(OS_FLAGS) -fsyntax-only "$$f" 2>/dev/null; then \
			echo "FAIL: expected compile error for $$f" >&2; \
			exit 1; \
		fi; \
		echo "  XFAIL_OK $$f"; \
	done
	@if $(CC) $(KERN_FLAGS) -fsyntax-only bad_cross_module_include.c 2>/dev/null; then \
		echo "FAIL: expected kernel boundary error for bad_cross_module_include.c" >&2; \
		exit 1; \
	fi
	@echo "  XFAIL_OK bad_cross_module_include.c"

check-strict: check
	@for f in $(P6_CASES); do \
		if $(CC) $(OS_FLAGS) -Werror=nonnull -fsyntax-only "$$f" 2>/dev/null; then \
			echo "FAIL: expected compile error for $$f" >&2; \
			exit 1; \
		fi; \
		echo "  XFAIL_OK $$f"; \
	done
	@if $(CC) $(OS_FLAGS) bad_app_dup_a.c bad_app_dup_b.c -o /tmp/kokoos_dup_test 2>/dev/null; then \
		rm -f /tmp/kokoos_dup_test; \
		echo "FAIL: expected duplicate symbol link error for bad_app_dup_{a,b}.c" >&2; \
		exit 1; \
	fi
	@rm -f /tmp/kokoos_dup_test
	@echo "  XFAIL_OK bad_app_dup_{a,b}.c (duplicate symbol)"

clean:
	@rm -f /tmp/kokoos_dup_test
