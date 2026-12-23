# Verification, test, size, and run/QEMU targets.

check-config: $(CFG_INC_DIR)/config.h
	@printf '#include <kernel/config.h>\nint ok = 1;\n' | \
		$(CC) $(filter-out -fstack-usage,$(CFLAGS)) $(KERNEL_INC_FLAGS) -fsyntax-only -x c -
	@printf '#include <kernel/config.h>\n#undef COUNTER_BITS\n#define COUNTER_BITS 64\n#undef CONFIG_CHECK_H\n#include <kernel/config_check.h>\n' | \
		$(CC) $(filter-out -fstack-usage,$(CFLAGS)) $(KERNEL_INC_FLAGS) -fsyntax-only -x c -
	@! printf '#include <kernel/config.h>\n#undef COUNTER_BITS\n#define COUNTER_BITS 16\n#undef CONFIG_CHECK_H\n#include <kernel/config_check.h>\n' | \
		$(CC) $(filter-out -fstack-usage,$(CFLAGS)) $(KERNEL_INC_FLAGS) -fsyntax-only -x c - 2>/dev/null
	@! printf '#include <kernel/config.h>\n#undef MAX_TASKS\n#define MAX_TASKS 1\n#undef CONFIG_CHECK_H\n#include <kernel/config_check.h>\n' | \
		$(CC) $(filter-out -fstack-usage,$(CFLAGS)) $(KERNEL_INC_FLAGS) -fsyntax-only -x c - 2>/dev/null
	@printf '  CONFIG OK (TARGET=%s BUILD=%s TOOLCHAIN=%s)\n' '$(TARGET)' '$(BUILD)' '$(TOOLCHAIN)'

check-apps:
	@for a in $(APPS); do \
		[ -f "apps/$$a/app.mk" ] || [ -f "apps/$$a/Makefile" ] || { printf "Missing apps/%s/app.mk or Makefile\n" "$$a" >&2; exit 1; }; \
	done
	@printf '  APPS OK (%s)\n' '$(if $(strip $(APPS)),$(APPS),(none))'

comma := ,
MAP_MEM_FLAG := $(if $(filter gcc,$(TOOLCHAIN)),$(if $(filter-out host,$(CPU_ARCH)),-Wl$(comma)--print-memory-usage,),)

check-map: $(BUILD_DIR)/.build.sig $(LINK_COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(LIBC_ARCHIVE) $(LDS_FILES)
	@$(CC) $(LDFLAGS) $(LDS_SEARCH_FLAG) -Wl,-Map=$(BUILD_DIR)/os.map $(MAP_MEM_FLAG) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(LINK_COMP_OBJS) $(LINK_APP_OBJS) $(KERNEL_LIB) $(LIBC_ARCHIVE) $(LDLIBS) -o $(OUT_BIN)
	@for s in .text .data .bss; do \
		grep -q "^$$s[[:space:]]" $(BUILD_DIR)/os.map || { printf "Missing section %s in map\n" "$$s" >&2; exit 1; }; \
	done
	@for sym in __start_apps __start_init __start_devices; do \
		grep -q "$$sym" $(BUILD_DIR)/os.map || { printf "Missing section anchor %s in map\n" "$$sym" >&2; exit 1; }; \
	done
	@if find $(BUILD_DIR) -name '*.su' -print -quit | grep -q .; then \
		echo "  STACK_USAGE top functions:"; \
		find $(BUILD_DIR) -name '*.su' -exec awk -F'\t' '{print $$2 "\t" $$1}' {} + | sort -nr | head -n 8; \
	fi
	@echo "  MAP OK ($(BUILD_DIR)/os.map)"

check-elf: firmware
	python3 tools/check_elf.py $(OUT_BIN)

check-boundaries:
	@! grep -rnE '#include.*(usr/|os/|drivers/|fs/|lib/|boards/|pthread\.h|errno\.h)' kernel/src kernel/include kernel/arch
	@! grep -rnE '#include.*(drivers/|fs/|lib/)' os/
	@! grep -rnE '#include.*(sched\.h|arch\.h|board\.h)' drivers/ fs/ lib/
	@! grep -rnE '#include.*(sched\.h|arch\.h|board\.h)' apps/example/src apps/example/tests apps/example/benchmark/ports/kokoos tests/
	@! find kernel/include kernel/src kernel/tests os drivers fs lib apps/example/src apps/example/tests apps/example/benchmark/ports/kokoos tests \
		-type f \( -name '*.h' -o -name '*.hpp' -o -name '*.c' -o -name '*.cpp' -o -name '*.S' \) \
		! -path 'kernel/include/kernel/arch.h' ! -path 'kernel/include/kernel/board.h' \
		-exec grep -nE '^(extern[[:space:]]+|static[[:space:]]+inline[[:space:]]+|_Noreturn[[:space:]]+)*[A-Za-z_][A-Za-z0-9_[:space:]*]*\b(arch|board)_[A-Za-z0-9_]*[[:space:]]*\(|^[[:space:]]*\.(extern|global)[[:space:]]+(arch|board)_' {} + \
		| grep -vE '^[^:]+:[0-9]+:[[:space:]]*return\b'
	@test -z "$$(find . -not -path './.git*' -not -path '*/.git*' -not -path './build*' -not -path './kernel/build*' -not -path './apps/*/build*' -not -path './web*' -iname '*internal*')"
	@echo "  BOUNDARIES OK"

test:
	@+$(MAKE) --no-print-directory -C kernel test TARGET=host BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN)
	@+$(MAKE) --no-print-directory firmware TARGET=host BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) \
		APPS=example EXAMPLE_TESTS=1 \
		KERNEL_MODULES="sync dyn_task join task_errno stack_guard" \
		OS_SERVICES="hooks app_spawn" \
		DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc"
	@./build/host/$(TOOLCHAIN)/$(BUILD)/os > $(BUILD_DIR)/sdk_test.log && cat $(BUILD_DIR)/sdk_test.log && \
		grep -q '\[test_sdk_c\] ALL TESTS PASSED' $(BUILD_DIR)/sdk_test.log && \
		grep -q '\[test_sdk_cpp\] ALL TESTS PASSED' $(BUILD_DIR)/sdk_test.log
	@$(CC) $(CFLAGS) -Ilib/libc/include -Ikernel/include -Ios/include -I$(CFG_INC_DIR) -c lib/libc/src/stdio.c -o $(BUILD_DIR)/test_stdio.o
	@$(CC) $(CFLAGS) $(LIBC_STR_CFLAGS) -Ilib/libc/include -Ikernel/include -Ios/include -I$(CFG_INC_DIR) -c lib/libc/src/string.c -o $(BUILD_DIR)/test_string.o
	@$(CC) $(CFLAGS) lib/libc/tests/test_printf.c $(BUILD_DIR)/test_stdio.o $(BUILD_DIR)/test_string.o -o $(BUILD_DIR)/test_printf && ./$(BUILD_DIR)/test_printf
	@+$(MAKE) --no-print-directory build/host/$(TOOLCHAIN)/$(BUILD)/libos.a build/host/$(TOOLCHAIN)/$(BUILD)/kernel/libkernel.a \
		TARGET=host BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) \
		KERNEL_MODULES="sync dyn_task join task_errno" DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc posix"
	@$(CC) $(CFLAGS) -c tests/posix_interpose_glibc.c -o $(BUILD_DIR)/posix_interpose_glibc.o
	@$(CC) $(CFLAGS) -Ibuild/host/$(TOOLCHAIN)/$(BUILD)/config_include -Ikernel/include -Ios/include -isystem lib/posix/include \
		-c tests/posix_interpose_test.c -o $(BUILD_DIR)/posix_interpose_test.o
	@$(CC) $(LDFLAGS) $(LDS_SEARCH_FLAG) $(BUILD_DIR)/posix_interpose_test.o $(BUILD_DIR)/posix_interpose_glibc.o \
		-Wl,--whole-archive build/host/$(TOOLCHAIN)/$(BUILD)/libos.a -Wl,--no-whole-archive \
		build/host/$(TOOLCHAIN)/$(BUILD)/kernel/libkernel.a -Tboards/host/sections.ld -o $(BUILD_DIR)/test_posix
	@! $(NM) -g --defined-only build/host/$(TOOLCHAIN)/$(BUILD)/libos.a build/host/$(TOOLCHAIN)/$(BUILD)/kernel/libkernel.a | grep -qE ' [TW] (open|read|write|close|sleep|usleep|pthread_.*|os_pthread_.*|os_posix_.*)$$'
	@./$(BUILD_DIR)/test_posix | grep -q '\[posix_interpose_test\] ALL TESTS PASSED'

test-bench:
	@python3 -m unittest tools/test_example_benchmark.py

QEMU_TEST_TIMEOUT := $(if $(shell command -v timeout 2>/dev/null),timeout 15,)
QEMU_TEST_FLAGS   := -M mps2-an386 -cpu cortex-m4 -display none -monitor none -serial stdio -semihosting-config enable=on,target=native
QEMU_TEST_COMMON  := TARGET=armv7em_qemu TOOLCHAIN=$(TOOLCHAIN) APPS=example EXAMPLE_QEMU_TESTS=1 \
	KERNEL_MODULES="sync dyn_task join task_errno" DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc"
QEMU_TEST_CHECK   := for marker in 'B1 PASS' 'B2 PASS' 'B3 PASS' 'B4 PASS' 'M1_COPY200 PASS' 'M2_IDLE_MSP PASS' 'ALL TESTS PASSED'; do grep -q "\[test_qemu_arm\] $$marker" "$$log" || { printf 'Missing marker: [test_qemu_arm] %s\n' "$$marker" >&2; exit 1; }; done

test-qemu:
	@printf '  TEST-QEMU (BUILD=debug HAS_FPU=0)\n'
	@+$(MAKE) --no-print-directory firmware $(QEMU_TEST_COMMON) BUILD=debug HAS_FPU=0
	@python3 tools/check_elf.py --expect-no-fpu build/armv7em_qemu/$(TOOLCHAIN)/debug/os.elf
	@log=build/armv7em_qemu/$(TOOLCHAIN)/debug/test_qemu_arm.log; $(QEMU_TEST_TIMEOUT) qemu-system-arm $(QEMU_TEST_FLAGS) -kernel build/armv7em_qemu/$(TOOLCHAIN)/debug/os.elf </dev/null > "$$log" 2>&1 || { cat "$$log"; exit 1; }; cat "$$log"; $(QEMU_TEST_CHECK)
	@printf '  TEST-QEMU (BUILD=release HAS_FPU=0)\n'
	@+$(MAKE) --no-print-directory firmware $(QEMU_TEST_COMMON) BUILD=release HAS_FPU=0
	@python3 tools/check_elf.py --expect-no-fpu build/armv7em_qemu/$(TOOLCHAIN)/release/os.elf
	@log=build/armv7em_qemu/$(TOOLCHAIN)/release/test_qemu_arm.log; $(QEMU_TEST_TIMEOUT) qemu-system-arm $(QEMU_TEST_FLAGS) -kernel build/armv7em_qemu/$(TOOLCHAIN)/release/os.elf </dev/null > "$$log" 2>&1 || { cat "$$log"; exit 1; }; cat "$$log"; $(QEMU_TEST_CHECK)
	@printf '  TEST-QEMU (BUILD=release HAS_FPU=1)\n'
	@+$(MAKE) --no-print-directory firmware $(QEMU_TEST_COMMON) BUILD=release HAS_FPU=1
	@python3 tools/check_elf.py build/armv7em_qemu/$(TOOLCHAIN)/release/os.elf
	@log=build/armv7em_qemu/$(TOOLCHAIN)/release/test_qemu_arm.log; $(QEMU_TEST_TIMEOUT) qemu-system-arm $(QEMU_TEST_FLAGS) -kernel build/armv7em_qemu/$(TOOLCHAIN)/release/os.elf </dev/null > "$$log" 2>&1 || { cat "$$log"; exit 1; }; cat "$$log"; $(QEMU_TEST_CHECK)

# QEMU restricts mps2-an386 to cortex-m4; run the strictly Thumb-1 ARMv6-M ELF there for CMSDK UART/DualTimer emulation.
QEMU_M0_TEST_FLAGS  := -M mps2-an386 -cpu cortex-m4 -display none -monitor none -serial stdio -semihosting-config enable=on,target=native
QEMU_M0_TEST_COMMON := TARGET=armv6m_qemu TOOLCHAIN=$(TOOLCHAIN) APPS=example EXAMPLE_QEMU_TESTS=1 \
	KERNEL_MODULES="sync dyn_task join task_errno" DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc"

test-qemu-m0:
	@printf '  TEST-QEMU-M0 (BUILD=debug ARM_CPU=cortex-m0)\n'
	@+$(MAKE) --no-print-directory firmware $(QEMU_M0_TEST_COMMON) BUILD=debug ARM_CPU=cortex-m0
	@python3 tools/check_elf.py --expect-no-fpu build/armv6m_qemu/$(TOOLCHAIN)/debug/os.elf
	@log=build/armv6m_qemu/$(TOOLCHAIN)/debug/test_qemu_m0.log; $(QEMU_TEST_TIMEOUT) qemu-system-arm $(QEMU_M0_TEST_FLAGS) -kernel build/armv6m_qemu/$(TOOLCHAIN)/debug/os.elf </dev/null > "$$log" 2>&1 || { cat "$$log"; exit 1; }; cat "$$log"; $(QEMU_TEST_CHECK)
	@printf '  TEST-QEMU-M0 (BUILD=release ARM_CPU=cortex-m0)\n'
	@+$(MAKE) --no-print-directory firmware $(QEMU_M0_TEST_COMMON) BUILD=release ARM_CPU=cortex-m0
	@python3 tools/check_elf.py --expect-no-fpu build/armv6m_qemu/$(TOOLCHAIN)/release/os.elf
	@log=build/armv6m_qemu/$(TOOLCHAIN)/release/test_qemu_m0.log; $(QEMU_TEST_TIMEOUT) qemu-system-arm $(QEMU_M0_TEST_FLAGS) -kernel build/armv6m_qemu/$(TOOLCHAIN)/release/os.elf </dev/null > "$$log" 2>&1 || { cat "$$log"; exit 1; }; cat "$$log"; $(QEMU_TEST_CHECK)
	@printf '  TEST-QEMU-M0 (BUILD=release ARM_CPU=cortex-m0plus build check)\n'
	@+$(MAKE) --no-print-directory firmware $(QEMU_M0_TEST_COMMON) BUILD=release ARM_CPU=cortex-m0plus
	@python3 tools/check_elf.py --expect-no-fpu build/armv6m_qemu/$(TOOLCHAIN)/release/os.elf

run: firmware
ifneq ($(CPU_ARCH),host)
	$(error "make run is only supported on host target")
endif
	@$(call RUN_CMD,$(OUT_BIN))

QEMU_FLAGS := -M mps2-an386 -cpu cortex-m4 -nographic -semihosting-config enable=on,target=native -kernel $(BUILD_DIR)/os.elf

ifeq ($(CPU_ARCH),host)
qemu qemu-debug:
	$(error "make $@ is only supported on ARM target (use TARGET=armv7em_qemu or TARGET=armv6m_qemu)")
else
qemu: firmware
	qemu-system-arm $(QEMU_FLAGS)

qemu-debug: firmware
	qemu-system-arm $(QEMU_FLAGS) -S -gdb tcp::1234
endif

size: firmware
ifeq ($(TOOLCHAIN)$(ENABLE_LTO)$(findstring llvm-size,$(SIZE)),clang1)
	@$(SIZE) $(OUT_BIN)
else
	@$(SIZE) $(COMP_OBJS) $(KERNEL_LIB) $(APP_OBJECTS) $(OUT_BIN)
endif
